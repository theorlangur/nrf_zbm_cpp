# nrf_zbm_cpp persistence (`[[=persist_a]]`)

Design and implementation notes for the NVRAM persistence layer
(`impl/zbm_persist.hpp`).

Contents:

1. [Idea](#1-idea)
2. [The annotation](#2-the-annotation)
3. [What the framework collects](#3-what-the-framework-collects)
4. [Dataset image format and versioning](#4-dataset-image-format-and-versioning)
5. [Public API](#5-public-api)
6. [Auto-save mechanics](#6-auto-save-mechanics)
7. [Compile-time checks and diagnostics](#7-compile-time-checks-and-diagnostics)
8. [Implementation notes (GCC 16 reflection quirks)](#8-implementation-notes-gcc-16-reflection-quirks)
9. [Limitations and gotchas](#9-limitations-and-gotchas)
10. [Example](#10-example)

---

## 1. Idea

ZBOSS offers four application-specific NVRAM datasets (`ZB_NVRAM_APP_DATA1..4`).
Persisting application state means, by hand: a stored-image struct, a version
byte, `zb_nvram_register_appN_read_cb/write_cb` callbacks, serialization code
and save triggers scattered through the application — repeated per device and
easy to get wrong (wrong dataset size after a refactor, forgotten save after a
remote write, ...).

`zbm` generates all of this from annotations. The application marks data with
`[[=zbm::persist_a{...}]]`; the framework (C++26 static reflection) then:

- computes the dataset image layout at compile time (members in declaration
  order, one version byte per dataset);
- generates the ZBOSS read/write/size callbacks and registers them;
- stores the dataset automatically whenever a persisted ZCL attribute is
  written (locally or remotely);
- exposes explicit save requests for plain (non-attribute) data.

The whole layer is header-only and lives in `impl/zbm_persist.hpp`, pulled in
by the `zbm.hpp` umbrella header.

## 2. The annotation

```cpp
struct persist_a
{
    nvram_dataset_t dataset = nvram_dataset_t::App1; // App1..App4 (ZB_NVRAM_APP_DATA1..4)
    uint8_t version = 0;                             // image format version, see below
    bool autosave = true;                            // save on every attribute write
};
```

It can be placed on:

- a **cluster attribute member** — together with `[[=zbm::attribute_a{...}]]`
  (required inside clusters; `persist_a` without `attribute_a` in a cluster is
  a compile error);
- any **plain data member** of the device context struct, an endpoint struct
  or any nested container struct (e.g. a calibration block). `autosave` is
  ignored there — such members can only be stored through the explicit API.

All members of one dataset must carry the same `version` (checked at compile
time).

## 3. What the framework collects

`extract_persisted_members<^^dev_ctx>()` walks the device context object
recursively (depth-limited, default 16):

- `[[=persist_a]]` members become **image leaves** (the whole member is
  stored as one image);
- **cluster members** (types tagged with `[[=cluster_a]]`) contribute only
  their `attribute_a`+`persist_a` members — the framework does not recurse
  into other cluster internals (command pointers, handler state, etc. are
  never stored);
- any other complete class-type member is a **plain container** and is walked
  (endpoints are just such containers);
- everything else (scalars without `persist_a`) is skipped.

Collected leaves are described by `persisted_member_desc_t`: a reflection of
the full member expression rooted at the device context object, the target
dataset, the version byte and the image size. Leaves are stored in
declaration order.

## 4. Dataset image format and versioning

One dataset image (what `zb_nvram_write_dataset` hands to the registered
write callback):

```
[version byte][member images in declaration order]
```

- `version` is the single byte stored before the image; it must agree on all
  members of the dataset (`verify_persisted_members`, compile-time).
- **Read path**: if the stored data is truncated/empty or the version byte
  does not match the compiled-in version, the read callback keeps the
  compiled-in defaults (the device-context initializers). There is no
  migration machinery — bump `version` whenever the set/layout of the
  dataset's members changes and decide in the read callback's absence of data
  whether defaults are acceptable.
- **Write path**: `serialize` lays out the current member values after the
  version byte; `write_cb` passes the image to `zb_nvram_write_data`.

## 5. Public API

```cpp
// registers NVRAM read/write/size callbacks for all datasets in use and
// installs the auto-save trigger. MUST run before zigbee_enable()
// (datasets are read during stack init).
template<std::meta::info dev_ref>
void register_persisted_data();              // e.g. zbm::register_persisted_data<^^dev_ctx>()

// explicit store of one dataset; ZBOSS thread context!
template<std::meta::info dev_ref>
zb_ret_t save_persisted(nvram_dataset_t ds);

// explicit store of all datasets in use; ZBOSS thread context!
template<std::meta::info dev_ref>
zb_ret_t save_persisted_all();
```

`dev_ref` is the reflection of the device context object (`^^dev_ctx`).
Saving from application (non-ZBOSS) threads must be marshalled into the ZBOSS
thread, e.g. with `zigbee_schedule_callback`/`zb_schedule_app_callback`.

## 6. Auto-save mechanics

ZBOSS calls the cluster write hook (`zb_zcl_write_attr_hook`) **before** it
`memcpy`s the new value into the attribute storage — on both write paths:
`zb_zcl_set_attr_val` (local `ep.set<>/set_checked<>`) and
`zb_zcl_set_attr_val_manuf_internal` (remote ZCL write), and only after its
writability checks passed.

For every cluster with auto-saved attributes, `cluster_t` now declares a
write hook (`on_cluster_write_hook` gains an extra block; the hook is
registered even when no handler type is declared — see `get_handling_needs`,
`cluster_needs_init` and `analyze_global_cluster_info` in
`impl/zbm_device.hpp`). On a matching attribute id the hook:

1. applies the write itself — `apply_attr_write<cluster_data_ref, attr, type>`
   mirrors `zb_zcl_get_attribute_size` and copies the incoming value into the
   member (`impl/zbm_persist.hpp::zcl_attr_wire_size` mirrors the wire sizes
   of all fixed-length ZCL types); ZBOSS repeats the same copy right after the
   hook returns, which is harmless;
2. requests a dataset save — `persist_impl::request_dataset_save(dataset)`.

The save trigger is a function pointer (`persist_impl::g_DatasetSaveFn`)
installed by `nvram_persistence_t<dev_ref>::register_all()`. It is a no-op if
`register_persisted_data` was never called. (An explicit registry was chosen
because `zb_nvram_write_dataset` behavior for unregistered datasets lives
inside the binary ZBOSS library and is unknown.)

Note: the hook's `cluster_ref` template parameter points to the `cluster_t`
bookkeeping object; the attribute members live in the cluster data object,
exposed as `cluster_t::cluster_data_ref_refl` — the hook applies writes
through that reflection.

## 7. Compile-time checks and diagnostics

- `persist_a` on a cluster member without `attribute_a` → compile error
  (`check_persisted_attributes`).
- Persisted members must be trivially copyable (`check_persisted_member_type`)
  — no `std::string`, no user-defined copy/destructors.
- All members of one dataset must agree on `version`
  (`verify_persisted_members`).
- Attribute ZCL types with variable-length encoding (strings, arrays) are not
  supported for auto-save: `zcl_attr_wire_size` returns 0 → `static_assert`
  at the hook instantiation.
- The incoming wire size must fit the member (`apply_attr_write`
  `static_assert`).
- Diagnostics are accumulated into `static_assert_str_t` messages.

## 8. Implementation notes (GCC 16 reflection quirks)

The layer relies on, and worked around, several GCC 16 `-freflection`
behaviors (all verified empirically):

- `template for` ranges must be `static constexpr` locals; consteval results
  that allocate (`std::vector`) must be bound via
  `std::define_static_array(consteval_call())`.
- **Branch selection inside `template for`**: mixing runtime `if`/`else if`
  over reflection queries with a trailing `else if constexpr` makes GCC 16
  take/evaluate the wrong branches. `extract_persisted_members` therefore
  computes every branch condition with consteval helpers
  (`has_persist_annotation`, `is_cluster_member`) into `constexpr bool`s and
  uses pure `if constexpr` chains.
- **Reading `template for` loop variable members in runtime code**: passing
  e.g. `pa.persist.dataset` directly as a function argument is rejected as
  "consteval-only expressions are only allowed in a constant-evaluated
  context"; copying to a local first works. The write hook does this.
- `nonstatic_data_members_of` throws for scalar (non-class) types — guard
  with `is_class_type` before walking.
- `has_identifier` returns false for chained-selection reflections
  (`[:root:].[:m:].[:attr:]` results); never use identity introspection on
  collected `expr` reflections — they are only used as memcpy splices.
- `static_assert` messages of type `comp_str_t` need `operator+=` overloads
  for `const char*`, `std::string_view`, `size_t` and (added here)
  `comp_str_t` itself.

## 9. Limitations and gotchas

- Persisted members must be trivially copyable; padding bytes of aggregates
  are stored as-is (do not rely on them across versions — bump `version`).
- The NVRAM callbacks use stack buffers sized by the (compile-time) image;
  keep images small.
- Saves happen in ZBOSS thread context (write hook / scheduled callback);
  `zb_nvram_write_dataset` from other contexts is not supported.
- Single device-context assumption: one `register_persisted_data<^^dev_ctx>()`
  per application; the save-trigger registry holds one function pointer.
- `autosave` on plain (non-ZCL) members is ignored — there is no write hook
  for them; use the explicit API.
- Dataset images are written synchronously from the hook on every attribute
  write; applications with very frequent attribute writes may prefer
  `autosave = false` plus batched explicit saves.

## 10. Example

See the `soil_moisture` reference application (`app/soil_moisture/src/main.cpp`):

```cpp
struct device_ctx_t
{
    [[=zbm::ep_a{.ep = kEP, .dev_id = kDEV_ID, .dev_ver = 1}]]
    ep1_t ep1;
    [[=zbm::persist_a{}]]                 // plain member: explicit save only
    soil::calibration_data_t cfg;
};

// in the sensor_ctrl cluster definition:
[[=attribute_a{.id = 0, .a = access_t::RW}]] [[=zbm::persist_a{}]]
uint16_t internal_measurements_interval = 0; // autosaved on every write
```

- `main()` calls `zbm::register_persisted_data<^^dev_ctx>()` before
  `zigbee_enable()`;
- a remote/local write of `internal_measurements_interval` is stored
  automatically by the generated write hook (no application code needed);
- calibration changes are stored through
  `zigbee_schedule_callback(app_cfg_save_cb, 0)` →
  `zbm::save_persisted<^^dev_ctx>(zbm::nvram_dataset_t::App1)`.