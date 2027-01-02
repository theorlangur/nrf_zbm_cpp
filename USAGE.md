# nrf_zbm_cpp usage guide

Detailed guide for the `zbm` library — a C++26 static reflection wrapper around the
ZBOSS Zigbee stack for Zephyr (Nordic nRF + `ncs-zigbee`).

Contents:

1. [How it works](#1-how-it-works)
2. [Integration into a Zephyr project](#2-integration-into-a-zephyr-project)
3. [Defining a device](#3-defining-a-device)
4. [The device object](#4-the-device-object)
5. [Attributes](#5-attributes)
6. [Commands](#6-commands)
7. [Reacting to remote attribute writes](#7-reacting-to-remote-attribute-writes)
8. [Persisting state to NVRAM](#8-persisting-state-to-nvram)
9. [Cluster handler types: hooks and validators](#9-cluster-handler-types-hooks-and-validators)
10. [Zigbee signals](#10-zigbee-signals)
11. [Multiple endpoints and duplicate clusters](#11-multiple-endpoints-and-duplicate-clusters)
12. [Writing your own cluster](#12-writing-your-own-cluster)
13. [Provided helpers](#13-provided-helpers)
14. [Utilities](#14-utilities)
15. [Reference applications](#15-reference-applications)
16. [Limitations and gotchas](#16-limitations-and-gotchas)

---

## 1. How it works

ZBOSS normally requires a large amount of macro-driven boilerplate: endpoint
descriptors, cluster descriptor arrays, attribute tables, per-cluster command
handlers, value checkers and write hooks — all wired together with registration
macros and static initializer lists.

In `zbm` you instead declare the device as **plain C++ data**:

- a **cluster** is a `struct` whose annotated members describe its ZCL
  attributes (`[[=zbm::attribute_a{...}]]`), incoming commands (`[[=zbm::cmd_in_a{...}]]`)
  and outgoing commands (`[[=zbm::cmd_out_a{...}]]`); the struct itself is tagged
  with `[[=zbm::cluster_a{.id = ...}]]`;
- an **endpoint** is a `struct` whose members are cluster structs;
- the **device** is a `struct` whose endpoint members are tagged with
  `[[=zbm::ep_a{...}]]` (non-cluster members are allowed and simply ignored by
  the Zigbee part — handy for app data).

The library then reflects over these types at compile time (`std::meta::info` is
a consteval-only type; all analysis runs in `consteval` functions), generates
storage types with `std::meta::define_aggregate`, and fills the ZBOSS structures
(`zb_af_endpoint_desc_t`, `zb_zcl_cluster_desc_t`, `zb_zcl_attr_t`, command
lists, etc.) in `consteval` constructors. Handler dispatch (commands, attribute
writes, signals) is unrolled with `template for` into generated functions, so
there is no string matching or runtime registration beyond what ZBOSS itself
needs.

The actual attribute/command data lives in your device context struct; the
generated ZBOSS descriptors point into it, so reading/writing an attribute
through the stack directly mutates your struct.

## 2. Integration into a Zephyr project

### Toolchain

GCC 16 with static reflection is required (the Nordic `gcc16` toolchain provides
`arm-zephyr-eabi-g++` 16.2). Zephyr options:

```conf
# prj.conf
CONFIG_CPP=y
CONFIG_STD_CPP26=y
```

### CMake

```cmake
add_subdirectory(submodules/nrf_zbm_cpp)

target_link_libraries(app PUBLIC NrfZBMCpp)
# let the library see app include dirs (e.g. sibling libs)
target_include_directories(NrfZBMCpp PRIVATE $<TARGET_PROPERTY:app,INCLUDE_DIRECTORIES>)

# the app itself reflects over the device context, so it needs -freflection too
target_compile_options(app PRIVATE -freflection)
```

`NrfZBMCpp` adds `-freflection` to its own PUBLIC compile options, inherits
Zephyr flags via `zephyr_interface`, and links `zboss` PUBLIC. The `zboss` link
propagates the selected ZBOSS role/configuration defines and include paths to
both the library sources and applications using the library.

### ZBOSS memory configuration

Like any ZBOSS app, provide a memory configuration header (all sample apps use
one named `zb/zb_mem_cfg.hpp`):

```cpp
#define ZB_CONFIG_ROLE_ZED
#define ZB_CONFIG_OVERALL_NETWORK_SIZE 100
#define ZB_CONFIG_HIGH_TRAFFIC
#define ZB_CONFIG_APPLICATION_COMPLEX
#include <zb_mem_config_common.h>
#include <zb_mem_config_context.h>
```

### Build

Sample apps build with `west build --board <board> -- -DCONF_FILE="prj.conf ..."
-DCMAKE_TOOLCHAIN_FILE=<gcc16.cmake>`; see the `build-no-log.sh` scripts in the
reference applications ([§15](#15-reference-applications)).

## 3. Defining a device

### Endpoint and device structs

```cpp
constexpr uint8_t  kEP     = 1;
constexpr uint16_t kDEV_ID = 0xDAAD;

struct ep1_t
{
    zbm::zcl::basic_names_t       basic_attr;
    zbm::zcl::soil_moisture_basic_t soil_moisture;
    zbm::zcl::power_cfg_battery_info_t battery_info;
    zbm::zcl::poll_ctrl_auto_t    poll_ctrl;
    zbm::misc_zc::sensor_ctrl_t   sensor_ctrl;//custom cluster, see §12
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = kEP, .dev_id = kDEV_ID, .dev_ver = 1}]]
    ep1_t ep1;

    soil::calibration_data_t cfg;//plain app data, ignored by the framework
};
```

`zbm::ep_a` fields:

| field | default | meaning |
|---|---|---|
| `ep` | — | endpoint number |
| `dev_id` | — | device ID for the simple descriptor |
| `dev_ver` | — | device version |
| `cmd_queue_depth` | `2` | how many commands with completion callbacks may be in flight simultaneously (also the pre-allocated buffer pool size) |
| `profile_id` | `ZB_AF_HA_PROFILE_ID` | profile ID (currently unused — generated descriptors are hard-wired to the HA profile) |

Members **without** `[[=zbm::ep_a]]` are not endpoints. Clusters inside an
endpoint are automatically sorted (servers first, then clients) — ZBOSS expects
that order in the simple descriptor.

### Compile-time initializer: `zbm::const_init_device`

```cpp
static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{
    .ep1 = {
        .basic_attr = {
            {
                .zcl_version  = ZB_ZCL_VERSION,
                .power_source = zbm::zcl::basic_min_t::PowerSource::Battery,
            },
            /*.manufacturer =*/ "SFINAE",
            /*.model =*/ "SoilMoisture",
        },
        .sensor_ctrl = {
            .internal_measurements_interval = 100,
            .calibrate = calibrate_soil_sensor,//handler set -> dispatcher generated
        },
    },
} >{};
```

The designated initializer is passed as a non-type template parameter, so the
framework can reflect over it at compile time. Practical effect: for every
cluster the library checks whether any of its incoming-command handlers were
actually initialized (non-null). Clusters with **no** initialized handlers get
**no command dispatcher generated at all** — a noticeable code size saving on
MCUs. Leave out handlers you don't need.

Notes:

- `const_init_device` with the default key may be used **at most once** per
  program (it exposes a `friend` getter `get_const_device_initializer`).
  A custom `Key` template argument allows multiple devices.
- The wrapper converts back to the struct value, so `dev_ctx` is a normal
  `constinit` object with the captured contents.

## 4. The device object

```cpp
using zbm_dev_t = zbm::device_full_t<^^dev_ctx>;//reflect the dev_ctx object
constinit static zbm_dev_t zb_ctx{};

//convenient reference to the endpoint front-end object
constinit static auto &zb_ep = zb_ctx.ep<kEP>();
```

`zbm::device_full_t<^^dev_ctx>` provides:

- `device_context()` — `zb_af_device_ctx_t*` for `ZB_AF_REGISTER_DEVICE_CTX`;
- `init()` — registers all cluster handlers with ZBOSS and initializes command
  buffer pools. **Called automatically once** on the first signal by
  `tpl_signal_handler` (you normally don't call it yourself);
- `ep<EP>()` — reference to the endpoint object (attribute `set`, `send_cmd`,
  `handler<Cluster>()` — see below);
- `clusters<EP>()` — the generated cluster storage (mostly for debugging /
  `static_assert`s on the generated layout).

`main()` wiring:

```cpp
int main(void)
{
    /* attribute-write callbacks, see §7 */
    auto dev_cb = zbm::tpl_device_cb<
        zbm::dev_cb_handlers_desc_t{ .error_handler = on_dev_cb_error }
    >;
    ZB_ZCL_REGISTER_DEVICE_CB(dev_cb);

    ZB_AF_REGISTER_DEVICE_CTX(zb_ctx.device_context());

    zigbee_configure_sleepy_behavior(true);
    zigbee_enable();
    while (1) { k_sleep(K_FOREVER); }
}
```

## 5. Attributes

### Setting values

Attributes are addressed by reflecting the member:

```cpp
constexpr auto kAttrMeasuredValue = ^^zbm::zcl::soil_moisture_basic_t::measured_value;

zb_ep.set<kAttrMeasuredValue>(soil_moisture);//zb_zcl_set_attr_val, unchecked
zb_ep.set_checked<kAttrMeasuredValue>(value);//runs cluster value checkers first
```

`set` calls `zb_zcl_set_attr_val(ep, cluster_id, role, attr_id, &value, checked)`
with everything resolved from the reflection; the value is stored **directly
into your cluster struct member** (the ZBOSS attribute table points at it).

Call setters from the ZBOSS thread context. From other threads/ISRs, marshal:

```cpp
zigbee_schedule_callback2([](zb_uint8_t param, zb_uint16_t soilMoisture){
    zb_ep.template set<kAttrMeasuredValue>(soilMoisture);
}, 0, soilMoisture);
//or: zb_schedule_app_callback(&func, param); zigbee_schedule_callback(&func, param);
```

### Attribute annotations

```cpp
[[=attribute_a{.id = 0, .a = access_t::RP}]]
zb_int16_t measured_value{};
```

- `id` — ZCL attribute ID (mandatory);
- `a` — access flags: `Read`, `Write`, `Report`, `Singleton`, `Scene`,
  `ManuSpec`, `Internal`, with combos `RW`, `RWP`, `RP`, `RPS`;
- `type` — ZCL data type; **inferred from the C++ type** when omitted:
  `zb_uint8_t..zb_uint64_t` → `U8..U64`, signed counterparts → `S8..S64`,
  1/2-byte enums → `E8`/`E16`, `float`/`double`, `bool`, and any type providing
  `static constexpr type_t type_id()`;
- `validator` — `zb_ret_t(*)(zb_uint8_t*)`, see below.

`access_t::Report` attributes and reportable types are accounted for when the
endpoint reserves reporting (`rep_ctx`) and CVC alarm (`cvc_alarm_ctx`) slots;
actual reporting configuration stays a ZBOSS-level concern.

### Automatic value validators

When a writable attribute has no explicit validator, the library wires one
automatically:

- enum-typed attributes get a generated check that the incoming value is one of
  the defined enumerators (`RET_OUT_OF_RANGE` otherwise);
- types providing `static zb_ret_t validate_value(uint8_t*)` get that function
  (this is how `str_t`, `bin_t`, `bin_typed_t`, ... validate length prefixes).

### Strings and binary data

| type | wire format | notes |
|---|---|---|
| `str_t<N>` | `[len][chars]` | `CharStr`; constructible from literal: `"text"_zstr`; `str_t<33> model` |
| `bin_t<N>` | `[len][bytes]` | `OctetStr`, fixed capacity `N-1` |
| `octet_buf_t<N>` | `[len][bytes]` | raw octet string storage |
| `bin_typed_t<T>` | `[len][T bytes]` | wraps any trivially-copyable `T` (`sizeof(T) <= 255`); implicit conversion to `T&` |
| `bin_typed_array_t<T,N>` | `[len_bytes][T[N]]` | typed array; length is in bytes |
| `str_view_t`, `octet_view_t`, `bin_view_t<T>` | — | non-owning views (used in write callbacks) |

Any type implementing the `serializable_c` concept can be an attribute or a
command argument:

```cpp
template<class T>
concept serializable_c = /* T::serialize_to(uint8_t*, size_t) -> optional<uint8_t*>
                        && T::serialize_from(const uint8_t*, size_t) -> optional<const uint8_t*> */;
```

plus optionally `static size_t serialize_limit()`, `static constexpr type_t
type_id()` and `static zb_ret_t validate_value(uint8_t*)` — all picked up
automatically.

## 6. Commands

### Declaring outgoing commands

Inside a cluster struct:

```cpp
struct [[=cluster_a{.id = ZB_ZCL_CLUSTER_ID_ON_OFF, .role = role_t::Client}]]
    on_off_client_t
{
    [[=cmd_out_a{{.id = ZB_ZCL_CMD_ON_OFF_TOGGLE_ID}}]]
    [[no_unique_address]]cmd_out_t<void()> toggle;

    [[=cmd_out_a{{.id = ZB_ZCL_CMD_ON_OFF_ON_WITH_TIMED_OFF_ID}}]]
    [[no_unique_address]]cmd_out_t<void(uint8_t, uint16_t, uint16_t)> on_with_timed_off;
};
```

`cmd_out_t<Sig>` carries no data (`[[no_unique_address]]`); the signature
determines the serialized argument list. `cmd_out_a` optionally takes
`manuf_code` and `timeout_ms`.

### Sending

```cpp
constexpr auto kCmdToggle = ^^zbm::zcl::on_off_client_t::toggle;
constexpr auto kCmdOn     = ^^zbm::zcl::on_off_client_t::on;

//broadcast (no destination address/EP)
zb_ep.send_cmd<kCmdToggle, {.response = false}>();

//to a short address + endpoint
zb_ep.send_cmd<kCmdOn>(zbm::to_short(0x1234, 1));

//to an IEEE address + endpoint
zb_ep.send_cmd<kCmdOn>(zbm::to_long(ieee_addr, 1));

//to a group
zb_ep.send_cmd<kCmdOn>(zbm::to_group(0x0002));

//via the local bind table entry
zb_ep.send_cmd<kCmdOn>(zbm::to_bind_id(3));
```

- Returns `std::optional<cmd_id_t>` — `std::nullopt` if no command buffer/queue
  slot was available.
- `send_cmd_config_t` options: `cb` (completion callback), `timeout_ms`
  (default `kCmdTimeoutDefault`, meaning: use the command annotation's
  `timeout_ms`, which itself defaults to `0`), `response` (default `true`;
  `false` sets the disable-default-response frame bit).
- The completion callback has signature
  `void(cmd_id_t, zb_zcl_command_send_status_t*)` — `nullptr` status means
  timeout. Providing `cb` engages the per-endpoint tracking:
  `ep_a::cmd_queue_depth` ZBOSS buffers are pre-allocated at init and tracked
  with a timeout alarm; without `cb` the send is fire-and-forget.

### Declaring incoming commands

```cpp
struct [[=cluster_a{.id = kZB_ZCL_CLUSTER_ID_SENSOR_CTRL}]] sensor_ctrl_t
{
    static constexpr uint8_t kCMD_CALIBRATE = 1;

    [[=cmd_in_a{kCMD_CALIBRATE}]]
    cmd_handling_result_t(*calibrate)(uint32_t param) = {};//handler pointer, default null
};
```

Assign the handler in the initializer (`zbm::const_init_device<...>`) or leave
it null. A null handler on a handler type convertible to `bool` (function
pointer) makes the framework answer "not processed" and let ZBOSS default
handling proceed.

### Handling incoming commands

The handler is called with the wire payload unpacked into the declared
argument types (arithmetic/enum via raw copy, custom types via
`serialize_from`; malformed payloads yield `RET_ILLEGAL_REQUEST`). Return a
`zbm::cmd_handling_result_t`:

```cpp
zbm::cmd_handling_result_t calibrate_soil_sensor(uint32_t param)
{
    soil::calibrate(soil::calibration_type_t(param));
    return {};//{RET_OK, processed = true}
}
```

- `processed = true` (default): the framework finishes the command —
  success/failure ZCL status is derived from `status`; `RET_OK` +
  `disable_default_response` just frees the buffer; `RET_NOT_IMPLEMENTED` →
  `UNSUP_CMD`; `RET_BUSY` sends nothing.
- `processed = false`: default handling continues.
- Advanced handlers may take `zbm::cmd_raw_t{cmd_info, param}` as their first
  argument to get the `zb_zcl_parsed_hdr_t*` and raw ZBOSS `param` (used by the
  poll-control implementation, which re-uses the buffer for bind checks).

There is also a low-level send path outside an endpoint object:
`zbm::send_cmd_mem<^^Cluster::cmd>::to/to_short/to_long/to_group/to_bind_id(...)`
— static per-command senders built by template substitution.

## 7. Reacting to remote attribute writes

`zbm::tpl_device_cb<...>` generates the function registered via
`ZB_ZCL_REGISTER_DEVICE_CB`. Handlers are compile-time template arguments:

```cpp
constexpr auto kAttrInterval = ^^zbm::misc_zc::sensor_ctrl_t::internal_measurements_interval;

void on_measurement_interval(uint16_t interval) { /* value already set */ }

auto dev_cb = zbm::tpl_device_cb<
    zbm::dev_cb_handlers_desc_t{ .error_handler = on_dev_cb_error }
    ,zbm::on_set_attribute_value<&on_measurement_interval>(^^device_ctx_t::ep1, kAttrInterval)
>;
ZB_ZCL_REGISTER_DEVICE_CB(dev_cb);
```

`on_set_attribute_value` variants:

```cpp
//free function handler
zbm::on_set_attribute_value<&handler_fn>(^^device_ctx_t::ep1, kAttr);

//member function of a specific instance
zbm::on_set_attribute_value<instance, &Class::method>(^^device_ctx_t::ep1, kAttr);
```

- 1st arg: reflection of the **endpoint member** (filters by endpoint).
- 2nd arg: reflection of the **attribute member** (a cluster member reflects
  the whole cluster; empty `{}` matches anything).

Accepted handler signatures (the attribute value is already written when the
handler runs):

```cpp
void h();                                                                   //notification only
void h(const T&);                                                            //typed value
void h(zb_zcl_device_callback_param_t*);                                     //raw device-callback param
void h(zb_zcl_device_callback_param_t*, const T&);                           //+ typed value
void h(zb_zcl_device_callback_param_t*, zb_zcl_set_attr_value_param_t*);     //+ raw set-attribute param
void h(zb_zcl_device_callback_param_t*, zb_zcl_set_attr_value_param_t*, const T&);//everything
```

For `CharStr`/`OctetStr` attributes `T` may be `str_view_t`, `octet_view_t` or
`bin_view_t<T>` instead of the stored type.

The generated function builds a compile-time lookup table over
`device_cb_id`s, filters handlers by endpoint/cluster/attribute, and finally
calls `dev_cb_handlers_desc_t::default_handler` / `error_handler` if set.

## 8. Persisting state to NVRAM

Device state can be persisted to one of the four ZBOSS application NVRAM
datasets (`ZB_NVRAM_APP_DATA1..4`) with the `[[=zbm::persist_a]]`
annotation. The framework generates the dataset image layout (members in
declaration order, one version byte), the ZBOSS read/write/size callbacks and
the save triggers at compile time:

```cpp
struct device_ctx_t
{
    [[=zbm::ep_a{.ep = kEP, .dev_id = kDEV_ID, .dev_ver = 1}]]
    ep1_t ep1;

    [[=zbm::persist_a{}]]              //plain data member
    my_calibration_t cfg;              //stored on explicit request
};

//inside a cluster definition:
struct [[=cluster_a{.id = 0xFC85}]] sensor_ctrl_t
{
    [[=attribute_a{.id = 0, .a = access_t::RW}]] [[=zbm::persist_a{}]]
    uint16_t internal_measurements_interval = 0; //stored on attribute writes
};
```

Register before `zigbee_enable()` (the datasets are read during stack init):

```cpp
zbm::register_persisted_data<^^dev_ctx>();
```

API:

```cpp
zbm::save_persisted<^^dev_ctx>(zbm::nvram_dataset_t::App1); //store now (ZBOSS thread!)
zbm::save_persisted_all<^^dev_ctx>();                       //store all datasets in use
zbm::mark_persisted_data_dirty<^^dev_ctx>(zbm::nvram_dataset_t::App1); //defer per policy
```

- Annotated **cluster attributes** are persisted automatically on every write
  — local (`set<>`) and remote ZCL writes alike: the framework applies the
  write inside ZBOSS's write hook (which runs before ZBOSS copies the value)
  and then requests persistence.
- Annotated **plain members** (device context / endpoint / nested containers)
  have no write hook — store them with `save_persisted`, or mark them dirty
  with `mark_persisted_data_dirty` after modifying them.
- `persist_a` fields: `dataset` (App1..App4), `version` (image format
  version — bump it when the member set/layout changes; on a version mismatch
  the compiled-in defaults are kept), `autosave` (cluster attributes only,
  default `true`).

**Save policy** — when deferred stores happen is configurable device-wide
with `[[=zbm::persist_policy_a]]` on the device context struct:

```cpp
struct [[=zbm::persist_policy_a{.mode = zbm::persist_save_mode_t::Debounced,
                                .window_ms = 2000}]]
device_ctx_t { /*...*/ };
```

- `Immediate` (default): the dataset is stored synchronously at the attribute
  write.
- `Debounced`: writes only mark the dataset dirty; a one-shot ZBOSS alarm
  stores it `window_ms` after the **last** write of a burst (each write
  restarts the window).

Saving must run in ZBOSS thread context — marshal it from application threads
with `zigbee_schedule_callback`. See [PERSISTENCE.md](PERSISTENCE.md) for the
image format, versioning and implementation details.

## 9. Cluster handler types: hooks and validators

A cluster annotation may reference a **handler type**:

```cpp
struct [[=cluster_a{.id = 0xFC80, .handler = ^^my_handler_t}]] my_cluster_t { ... };
```

The framework constructs one instance of `my_handler_t` per cluster instance,
**constructed with a reference to the cluster data struct**
(`my_handler_t(my_cluster_t&)`), and stores it in the endpoint's generated
`handlers` aggregate — accessible via `zb_ep.handler<my_cluster_t>()`. If the
handler type has a no-argument `init()`, it is called during device init.

Two naming conventions are picked up automatically by reflection:

```cpp
struct my_handler_t
{
    my_cluster_t &cluster;//constructed with the cluster instance

    //called after a remote write to 'threshold' (value already deserialized)
    static void hook_threshold(uint8_t ep, uint16_t new_val) { /*...*/ }

    //called before a remote write to 'threshold' is accepted
    static zb_ret_t validate_threshold(zb_uint8_t *value) { /*...*/ }
};
```

- `hook_<attr>`: `void(uint8_t ep, <attr type>)` — attribute write hook;
- `validate_<attr>`: `zb_ret_t(zb_uint8_t*)` — value checker;
- malformed shapes produce readable compile-time error messages.

`cluster_a` also supports:

- `pre_init` — a ZBOSS cluster-init function (e.g.
  `ZB_ZCL_CLUSTER_ID_POLL_CONTROL_SERVER_ROLE_INIT`). It is mutually exclusive
  with library-managed commands, validators, write hooks, and autosave; mixing
  them is a compile-time error;
- `handler` override for member clusters via `[[=cluster_overide_a{.handler = ...}]]`;
- `unique = true` — the cluster must not appear more than once across all
  endpoints (compile error otherwise).

## 10. Zigbee signals

```cpp
extern "C" void zboss_signal_handler(zb_bufid_t bufid)
{
    auto ret = zbm::tpl_signal_handler<zb_ctx,
        zbm::sig_handlers_t{ZB_BDB_SIGNAL_DEVICE_REBOOT,   ^^on_zigbee_start},
        zbm::sig_handlers_t{ZB_BDB_SIGNAL_STEERING,        ^^on_zigbee_start},
        zbm::sig_handlers_t{ZB_COMMON_SIGNAL_CAN_SLEEP,    ^^zb_sleep_now},
        zbm::sig_handlers_t{ZB_ZDO_SIGNAL_LEAVE,           ^^soil::stop},
        zbm::sig_handlers_t{ZB_ZDO_SIGNAL_ERROR,           ^^zb_on_error}
    >(bufid);

    if (-ret != RET_OK)
        zb_osif_abort();
}
```

- The **first template argument** is the device object (`zb_ctx`). Its `init()`
  is invoked once on the first signal — that's when cluster handlers get
  registered with ZBOSS and command buffers get pre-allocated.
- Each `zbm::sig_handlers_t{signal_id, ^^function}` maps a signal to a handler.
  Unmatched signals fall through to `zigbee_default_signal_handler`.
- Handler signature: `R(args...)` where
  - `R` is `void` or `std::optional<zb_ret_t>` (returning a value overrides the
    default handling chain),
  - 0..1 args: optional `zb_ret_t status` first,
  - 2 args: `zb_ret_t status` + typed parameter pointer for signals that carry
    one (`ZB_ZDO_SIGNAL_DEVICE_ANNCE`, `ZB_ZDO_SIGNAL_LEAVE`,
    `ZB_NWK_SIGNAL_DEVICE_ASSOCIATED`, `ZB_ZDO_SIGNAL_DEVICE_AUTHORIZED`,
    `ZB_ZDO_SIGNAL_DEVICE_UPDATE`, `ZB_NLME_STATUS_INDICATION`,
    `ZB_NWK_SIGNAL_PERMIT_JOIN_STATUS`,
    `ZB_ZDO_SIGNAL_DEVICE_INTERVIEW_FINISHED`, `ZB_ZDO_DEVICE_UNAVAILABLE`, ...).

## 11. Multiple endpoints and duplicate clusters

The same cluster (same ID **and** role) may be instantiated on several
endpoints — e.g. `on_off_client_t` on EP1 and EP2 in [smart_button](https://github.com/theorlangur/smart_button),
or a custom `ld2412_t` on both endpoints in
[nrf_presence](https://github.com/theorlangur/nrf_presence/tree/zb_ref_1_4_0).
ZBOSS registers cluster handlers globally per cluster ID+role, so the library:

- computes a per-cluster "additional handling depth" at compile time (how many
  extra endpoints register the same cluster),
- registers handlers for the first endpoint via `zb_zcl_add_cluster_handlers`,
  and stores handlers of subsequent endpoints in generated fixed-size slot
  arrays (`g_AdditionalClusterHandlers`),
- generated dispatchers check the destination endpoint of the incoming frame
  and route to the right slot.

Practical notes:

- the slot arrays are sized by the computed depth — no runtime allocation;
- if slots run out, `g_GlobalErrorHandler(RET_NO_MEMORY)` is called if set;
- mark a cluster `unique = true` to turn "same cluster twice" into a compile
  error instead (used by `poll_ctrl_basic_auto_t`).

## 12. Writing your own cluster

Complete recipe (simplified from the `ld2412_t` cluster of
[nrf_presence](https://github.com/theorlangur/nrf_presence/tree/zb_ref_1_4_0),
`presence_multi_v2` app):

```cpp
namespace zbm::misc_zc
{
    static constexpr uint16_t kMyCluster = 0xFC82;

    struct [[gnu::packed]] my_cfg_t
    {
        float range_min = 0.2f;
        float range_max = 10.f;

        //optional: chained automatically by bin_typed_t<my_cfg_t> validation
        //after the length-prefix check (takes a pointer to the raw bytes)
        static zb_ret_t validate_value(zb_uint8_t *value)
        {
            const my_cfg_t *pCfg = (const my_cfg_t*)value;
            return pCfg->range_min < pCfg->range_max ? RET_OK : RET_ERROR;
        }
    };

    struct [[=cluster_a{.id = kMyCluster}]] my_cluster_t
    {
        static zb_ret_t validate_window(zb_uint8_t *value)
        {
            return *value <= 255 ? RET_OK : RET_ERROR;
        }

        /************************ attributes ************************/
        [[=attribute_a{.id = 0, .a = access_t::RW}]]
        bin_typed_t<my_cfg_t> config;//octet string of my_cfg_t bytes

        [[=attribute_a{.id = 1, .a = access_t::RWP, .validator = &validate_window}]]
        uint8_t sample_window = 0;//explicit validator; enums/known types get one automatically

        [[=attribute_a{.id = 2}]]
        str_t<32> sw_ver;//CharStr

        /************************ commands **************************/
        [[=cmd_in_a{1}]]
        cmd_handling_result_t(*cmd_restart)() = {};//incoming

        [[=cmd_out_a{{.id = 2}}]]
        [[no_unique_address]]cmd_out_t<void(uint8_t)> do_thing;//outgoing
    };
}
```

Rules of thumb:

- cluster ID in `cluster_a` is mandatory; role defaults to `Server`;
- attribute IDs must be unique within a cluster (checked at compile time,
  including inherited members);
- bitfield "map" attributes: set `.type = type_t::Map8` (or `Map16`...) or give
  the type `static constexpr type_t type_id()`;
- incoming command handlers: function pointers returning `cmd_handling_result_t`
  (arguments = wire payload); outgoing: `cmd_out_t<Sig>`;
- use packed structs (`[[gnu::packed]]`) for anything transported as
  `bin_typed_t` (wire layout must match the in-memory layout);

## 13. Provided helpers

### Poll control (sleepy devices)

```cpp
using namespace zbm::zcl::literals;//_sec_to_qs, _min_to_qs, _h_to_qs

zbm::zcl::configure_poll_control<{
    .ep = kEP,
    .callback_on_check_in = on_check_in,//optional
    .sleepy_end_device = true,
}>(dev_ctx.ep1.poll_ctrl);//call from a ZB signal handler (e.g. DEVICE_REBOOT/STEERING)
```

`poll_ctrl_auto_t` additionally ships built-in handlers (check-in with bind
verification, fast-poll control, interval validation, NVRAM persistence of poll
settings); `poll_ctrl_manual_t` exposes raw handler slots instead.

### Battery measurements

```cpp
constinit static auto g_Battery = zbm::zcl::make_battery_measurements_block<{
    .maxBatteryVoltage = 3600,//mV
    .minBatteryVoltage = 1700,//mV
    .with_regulators = false,
    .disconnect_adc = false,
    .different_thread = true, //marshal attribute sets via an alarm
}>(zb_ep, adc_channels, /*regulator=*/nullptr);

g_Battery.setup();   //once
g_Battery.update();  //reads ADC, updates batt_voltage/batt_percentage attributes
```

### Button wake-up / factory reset

```cpp
static void zb_button_input_cb(struct input_event *evt, void *user_data)
{
    return zbm::tools::wake_factory_reset_hander_t<zbm::tools::wake_factory_reset_hander_cfg_t{
        .pPollCtrl = &dev_ctx.ep1.poll_ctrl
    }>::input_cb(evt, user_data);
}
INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_NODELABEL(long_presses_zb)), zb_button_input_cb, NULL);
```

Short press → temporary turbo-poll window; long press → `zb_bdb_reset_via_local_action`.

## 14. Utilities

All in `zbm::tools` unless noted:

- **Alarms/timers** (`zbm_alarm.hpp`, namespace `zbm`): `alarm_t` (one-shot),
  `timer_t` (repeating; callback returns `bool` to continue), and
  `alarm_ext_t<N>` / `timer_ext_t<N>` with inline lambdas via a small-buffer
  `fixed_function_t`:

  ```cpp
  zbm::alarm_ext_t<> g_FloodGate;
  g_FloodGate.Setup([]{ /*...*/ }, 1000/*ms*/);
  if (g_FloodGate.IsRunning()) { /*...*/ }
  g_FloodGate.Cancel();
  ```

  Backed by a fixed handle list with a spinlock; warns and self-reboots when
  ZBOSS alarm handles run low.
- **Formatter** (`zbm_formatter.hpp`): `std::format`-like formatting without
  `<format>` — `tools::format_to_silent(dest, "{}", v)`,
  `tools::BufferFormatter(buf, size)`, and `FMT_PRINT` / `FMT_PRINTLN` macros
  (compiled out under `NDEBUG` unless `FORCE_FMT` is defined; output goes
  through `PRINTF_FUNC`, default `printf`). Customizable via `formatter_t<T>` /
  `FormatDestination` concepts.
- **Ring buffer** (`zbm_ring_buffer.hpp`): power-of-two `ring_buffer_t<T, N>`.
- **Locking** (`zbm_thread_lock.hpp`): `thread::spin_lock_t`, `lock_guard_t`,
  `sync_var_t<V, L>` (spinlock-protected value).
- **Scope guard**: `zbm::tools::scope_exit_t` (RAII lambda on scope exit).
- **Reflection helpers** (`zbm_refl_helpers.hpp`, namespace `zbm::refl`):
  member walking with base classes, member lookup by name/pointer, callable
  introspection, hex-name generation.
- **Compile-time strings**: `zbm::comp_str_t<N>` / `static_assert_str_t` for
  building readable `static_assert` messages at compile time.

## 15. Reference applications

Three working Zephyr apps using this library:

| app | what it demonstrates |
|---|---|
| [nrf_soil_sensor](https://github.com/theorlangur/nrf_soil_sensor) (`soil_moisture`) | sleepy ZED sensor: custom control cluster with calibrate command, `poll_ctrl_auto_t`, attribute set marshalled from a workqueue (`zigbee_schedule_callback2`), annotation-driven NVRAM persistence (`persist_a` + debounced save policy, see §8), battery block in a separate thread, button wake/factory reset helper, measurement-interval write callback |
| [smart_button](https://github.com/theorlangur/smart_button) | pure On/Off **client** across two endpoints, fire-and-forget `send_cmd<..., {.response = false}>()`, manual turbo-poll window on button press, sleepy behavior |
| [nrf_presence](https://github.com/theorlangur/nrf_presence/tree/zb_ref_1_4_0), branch `zb_ref_1_4_0` (`presence_multi_v2`) | the same custom cluster on **two endpoints** (`addHandlerDepth` routing), rich binary attributes (`bin_typed_t`, `bin_typed_array_t`, `str_t`), custom validators, `on_set_attribute_value` with function and member-method handlers, global error handler, custom ZCL status cluster with commands |

## 16. Limitations and gotchas

- **GCC 16 + `-freflection` only.** No clang/earlier GCC support; `std::meta::info`
  is consteval-only, so all framework analysis must stay inside `consteval`
  contexts.
- `zbm::const_init_device` (default key) may be used only once per program.
- Command payload limits: max 10 arguments, total serialized size ≤ 100 bytes
  (`kMaxAllowedArgumentSize`).
- `level_ctrl_t`'s incoming command handlers are currently declared as
  `void(...)` function pointers, which is incompatible with the command
  dispatcher (handlers must return `cmd_handling_result_t`) — initializing any
  of them fails to compile, so until fixed that cluster is effectively
  attribute-only. `groups_t`/`scenes_t` are attribute shells with ZBOSS
  pre-init only (no commands).
- Attribute setters must run in ZBOSS thread context (marshal with
  `zigbee_schedule_callback`/`zb_schedule_app_callback`).
- Endpoint profiles are hard-wired to `ZB_AF_HA_PROFILE_ID` in generated
  simple descriptors.
- Generated storage member names (`cluster_server_<hex>`, `handler_<hex>`) are
  derived from cluster IDs, not from your struct member names — renaming a
  cluster member does not affect them.
