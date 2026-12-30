# nrf_zbm_cpp

A C++26 static-reflection based C++ wrapper for the **ZBOSS** Zigbee stack (Nordic nRF,
Zephyr + `ncs-zigbee`). It replaces the classic ZBOSS macro boilerplate
(`ZB_AF_*` / `ZB_ZCL_*` registration macros and hand-built descriptor structs) with
plain annotated C++ structs: you declare a device as data, and the library — using
GCC 16 static reflection (`-freflection`, `#include <meta>`) — generates at compile
time all the ZBOSS endpoint/cluster/attribute/command descriptors, dispatchers and
handler wiring the stack expects.

Goal: replace macro madness with a C++ template/static reflection madness ))

Everything lives in namespace `zbm`, headers are under `nrfzbmcpp/`,
the CMake target is `NrfZBMCpp`.

## Features

- **Declarative device model** — endpoints, clusters, attributes and commands are
  ordinary struct members tagged with `[[=zbm::ep_a]]`, `[[=zbm::cluster_a]]`,
  `[[=zbm::attribute_a]]`, `[[=zbm::cmd_in_a]]`, `[[=zbm::cmd_out_a]]` annotations.
- **Compile-time code generation** — `std::meta::define_aggregate` builds the
  per-endpoint storage types; ZBOSS descriptors are initialized in `consteval`
  constructors; dispatch tables for signals and device callbacks are generated
  with `template for` unrolling. Zero runtime registration cost.
- **Code size reduction** — `zbm::const_init_device` captures the device initializer
  at compile time so that clusters whose incoming-command handlers were never
  initialized skip their dispatcher code entirely.
- **Type-safe access** — `zb_ep.set<^^Cluster::attr>(value)` and
  `zb_ep.send_cmd<^^Cluster::cmd>(args...)` resolve IDs and argument packing from
  the reflected member; incoming command arguments are unpacked into typed
  parameters automatically.
- **Ready-made ZCL clusters** — Basic, On/Off, Time, Temperature, Relative Humidity, CO2,
  Soil Moisture, Occupancy Sensing, Identify, Power Configuration, Poll Control,
  Groups, Scenes, plus custom (manufacturer-specific) example clusters.
- **NVRAM persistence** — annotate attributes and plain data members with
  `[[=zbm::persist_a]]`; the framework generates the dataset image, versioning
  and ZBOSS read/write callbacks, persists automatically on attribute writes
  (synchronously or debounced via a device-wide `[[=zbm::persist_policy_a]]`),
  and offers explicit save/dirty-mark APIs — see [PERSISTENCE.md](PERSISTENCE.md).
- **Handy utilities** — ZBOSS alarm/timer wrappers with lambda support, compile-time
  `std::format`-like formatter, ring buffer, spinlocks, scope guards, button-based
  wake-up/factory-reset helper, battery measurement block.

## Requirements

- **GCC 16** with static reflection support (e.g. the Nordic `gcc16` toolchain,
  `arm-zephyr-eabi-g++` 16.2). Compiled with `-std=c++26 -freflection`
  (works with `-fno-exceptions -fno-rtti`).
- **Zephyr** with `CONFIG_CPP=y`, `CONFIG_STD_CPP26=y`, and **ncs-zigbee** (ZBOSS).
- The library compiles itself with `-freflection` (added as a PUBLIC compile
  option); the application needs it too for its own reflection code — see
  [USAGE.md](USAGE.md) for the full wiring.

## A short example

Declare the device as annotated structs; the framework derives everything else:

```cpp
#include <nrfzbmcpp/zbm.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_basic.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_soil_moisture.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_power_config.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

using namespace zbm::zcl::literals;//_sec_to_qs, _min_to_qs, ...

constexpr uint8_t  kEP     = 1;
constexpr uint16_t kDEV_ID = 0xDAAD;

/* 1. Endpoint: a struct whose members are cluster definitions */
struct ep1_t
{
    zbm::zcl::basic_names_t         basic_attr;
    zbm::zcl::soil_moisture_basic_t soil_moisture;
    zbm::zcl::power_cfg_battery_info_t battery_info;
    zbm::zcl::poll_ctrl_auto_t      poll_ctrl;
};

/* 2. Device: annotate each endpoint member; plain app data is allowed too */
struct device_ctx_t
{
    [[=zbm::ep_a{.ep = kEP, .dev_id = kDEV_ID, .dev_ver = 1}]]
    ep1_t ep1;
};

/* 3. The static context holding actual attribute data.
   const_init_device captures the initializer at compile time (see below). */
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
        .poll_ctrl = {
            {//poll_ctrl_tpl_t<poll_ctrl_basic_auto_t>
                {//poll_ctrl_basic_auto_t
                    .check_in_interval  = 60_min_to_qs,
                    .long_poll_interval = 70_min_to_qs,
                }
            }
        },
    },
} >{};

/* 4. The Zigbee device itself — all ZBOSS structures are derived by reflection */
using zbm_dev_t = zbm::device_full_t<^^dev_ctx>;
constinit static zbm_dev_t zb_ctx{};
constinit static auto &zb_ep = zb_ctx.ep<kEP>();

/* 5. Push a new measurement (runs zb_zcl_set_attr_val with all proper IDs) */
constexpr auto kAttrMeasuredValue = ^^zbm::zcl::soil_moisture_basic_t::measured_value;

void on_soil_moisture_measured(uint16_t soil_moisture)
{
    zb_ep.set<kAttrMeasuredValue>(soil_moisture);
}

/* 6. Signal handling: the first template argument is the device; its init()
   (cluster registration, cmd buffers) happens once on the first signal. */
extern "C" void zboss_signal_handler(zb_bufid_t bufid)
{
    auto ret = zbm::tpl_signal_handler<zb_ctx,
        zbm::sig_handlers_t{ZB_BDB_SIGNAL_DEVICE_REBOOT, ^^on_zigbee_start},
        zbm::sig_handlers_t{ZB_COMMON_SIGNAL_CAN_SLEEP,   ^^zb_sleep_now}
    >(bufid);
    if (-ret != RET_OK)
        zb_osif_abort();
}

int main(void)
{
    ZB_ZCL_REGISTER_DEVICE_CB(zbm::tpl_device_cb<>);//attribute-write callbacks go here
    ZB_AF_REGISTER_DEVICE_CTX(zb_ctx.device_context());
    zigbee_enable();
    while (1) { k_sleep(K_FOREVER); }
}
```

## Bundled ZCL clusters (`zbm::zcl`)

| Header | Types |
|---|---|
| `zbm_zcl_basic.hpp` | `basic_min_t`, `basic_names_t`, `basic_ext_t`, `basic_client_t` |
| `zbm_zcl_on_off.hpp` | `on_off_server_t`, `on_off_server_ext_t`, `on_off_client_t` |
| `zbm_zcl_time.hpp` | `time_server_min_t`, `time_server_zone_dst_t`, `time_server_local_t`, `time_server_full_t`, `time_client_t` |
| `zbm_zcl_temperature.hpp` | `temp_basic_t`, `temp_t`, `temp_ext_t`, `FromC`/`ToC` |
| `zbm_zcl_rel_humidity.hpp` | `rel_humid_basic_t`, `rel_humid_t`, `rel_humid_ext_t`, `FromRelH`/`ToRelH` |
| `zbm_zcl_co2.hpp` | `co2_basic_t`, `co2_t`, `co2_ext_t` |
| `zbm_zcl_soil_moisture.hpp` | `soil_moisture_basic_t`, `soil_moisture_t`, `soil_moisture_ext_t`, `FromSoilM`/`ToSoilM` |
| `zbm_zcl_measuring_cluster_template.hpp` | `measure_tpl_*_t<ClusterID>` templates for any measuring cluster |
| `zbm_zcl_occupancy.hpp` | `occupancy_t` + `occupancy_pir_t`, `occupancy_ultrasonic_t`, `occupancy_physical_contact_t`, `occupancy_pir_and_ultrasonic_t` |
| `zbm_zcl_identify.hpp` | `identify_t`, `identify_client_t` |
| `zbm_zcl_power_config.hpp` | `power_cfg_mains_info_t`, `power_cfg_mains_settings_t`, `power_cfg_battery_info_t`, `power_cfg_battery_settings_t` |
| `zbm_zcl_power_config_tools.hpp` | `make_battery_measurements_block<...>()` ADC battery helper |
| `zbm_zcl_poll_ctrl.hpp` | `poll_ctrl_basic_t`, `poll_ctrl_auto_t`, `poll_ctrl_manual_t`, `poll_ctrl_client_t`, `configure_poll_control<...>()`, quarter-second literals |
| `zbm_zcl_groups.hpp` / `zbm_zcl_scenes.hpp` | `groups_t`, `scenes_t` (attribute support + ZBOSS pre-init) |
| `zbm_zcl_level_ctrl.hpp` | `level_ctrl_t`, `level_ctrl_client_t` (see limitations in USAGE.md) |

Custom (manufacturer-specific) examples live in `zbm::misc_zc`
(`sensor_ctrl_t`, `status_t`, `air_q_t`).

## Documentation

- [USAGE.md](USAGE.md) — full guide: integration, device definition, attributes,
  commands, callbacks, signals, NVRAM persistence, custom clusters, utilities,
  reference applications.
- [IMPLEMENTATION.md](IMPLEMENTATION.md) — implementation blocks, key locations,
  compile-time pipeline and runtime dispatch overview.
- [PERSISTENCE.md](PERSISTENCE.md) — NVRAM persistence layer: annotations,
  dataset image format, save policies and implementation details.
- [POLL_CONTROL_ZCL_DESIGN.md](POLL_CONTROL_ZCL_DESIGN.md) — intentional Poll
  Control deviations from ZCL and library design policies.
- [tests/README.md](tests/README.md) — local host and cross-compile test harness,
  including symbol and linker-map checks (no device required).

## Reference applications

Working Zephyr apps using this library:

- [nrf_soil_sensor](https://github.com/theorlangur/nrf_soil_sensor) (`soil_moisture` app) —
  sleepy soil moisture sensor: custom control cluster, poll control,
  NVRAM persistence, button wake/factory reset.
- [smart_button](https://github.com/theorlangur/smart_button) — battery button:
  On/Off client, fire-and-forget commands, two endpoints.
- [nrf_presence](https://github.com/theorlangur/nrf_presence/tree/zb_ref_1_4_0),
  branch `zb_ref_1_4_0` (`presence_multi_v2` app) — mmWave presence sensor:
  same custom cluster on two endpoints, binary typed attributes,
  attribute-write callbacks.

## License

MIT — see [LICENSE](LICENSE).
