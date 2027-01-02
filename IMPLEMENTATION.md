# nrf_zbm_cpp implementation notes

Overview of the main implementation blocks of the `zbm` library (C++26 static
reflection wrapper for ZBOSS). For user-facing documentation see [README.md](README.md)
and [USAGE.md](USAGE.md).

## 1. Big picture

The library works in three stages:

1. **Compile-time analysis** — `consteval` functions reflect over the user's
   device context struct, extract annotations (`ep_a`, `cluster_a`,
   `attribute_a`, `cmd_in_a`, `cmd_out_a`, `persist_a`, `persist_policy_a`),
   verify uniqueness, and compute all configuration counters (cluster counts,
   reporting/CVC attribute counts, duplicate-cluster depths).
2. **Compile-time code generation** — `std::meta::define_aggregate` synthesizes
   the storage types (per-endpoint struct, per-endpoint cluster list, handler
   bundle); `template for` unrolls dispatcher functions; ZBOSS descriptor
   structs (`zb_af_simple_desc_1_1_t`, `zb_zcl_cluster_desc_t[]`,
   `zb_zcl_attr_t[]`, command lists) are filled in `consteval` constructors.
3. **Runtime** — statically instantiated (`constinit static inline`) storage
   is registered with ZBOSS (`ZB_AF_REGISTER_DEVICE_CTX`,
   `zb_zcl_add_cluster_handlers` via generated `cluster_init` pointers);
   incoming frames/signals/attribute-writes are routed through the generated
   dispatchers to user handlers with typed, deserialized arguments.

Key GCC 16 constraints shaping the design: `std::meta::info` is consteval-only
(everything is materialized into `constexpr` values or `std::define_static_array`
spans before use), and `define_aggregate` must be called directly from
`consteval { ... }` blocks.

## 2. Source layout

```
include/nrfzbmcpp/
  zbm.hpp                        umbrella include (refl helpers, annotations,
                                 device, signals, handlers)
  impl/
    zbm_annotations.hpp          annotation structs + consteval extractors
    zbm_types.hpp                access_t/type_t/role_t/addr_mode_t, type inference
    zbm_serialize.hpp            serializable_c concept + (de)serialization helpers
    zbm_str.hpp                  str_t/bin_t/bin_typed_t/... attribute value types
    zbm_comp_string.hpp          comp_str_t compile-time string builder
    zbm_device_const_init.hpp    const_init_device initializer capture
    zbm_device.hpp               device_full_t, global cluster analysis
    zbm_ep.hpp                   endpoint factories + ep_front_t (set/send API)
    zbm_cluster.hpp              cluster_t, cluster init + runtime dispatchers
    zbm_cluster_impl.hpp         hook_/validate_ naming convention discovery
    zbm_persist.hpp              NVRAM persistence layer (see PERSISTENCE.md)
    zbm_cmd.hpp                  cmd_out_t, raw send/receive plumbing
    zbm_handlers.hpp             tpl_device_cb device-callback dispatch
    zbm_signals.hpp              tpl_signal_handler signal dispatch
    zbm_buf.hpp                  buf pointer wrappers + preallocated buf pool
    zbm_alarm.hpp                alarm/timer wrappers over ZBOSS alarms
  zcl/                           ready-made ZCL cluster definitions + helpers
  misc_zc/                       example manufacturer-specific clusters
  tools/                         reflection helpers, formatter, ring buffer,
                                 locks, fixed function, button helper, ...
src/zcl/
  zbm_zcl_poll_ctrl_impl.cpp     only compiled TU: poll-control auto handler
CMakeLists.txt                   NrfZBMCpp static lib, -freflection propagation
```

## 3. Annotations and analysis — `impl/zbm_annotations.hpp`

- `attribute_a`, `cmd_a`/`cmd_in_a`/`cmd_out_a`, `cluster_a` (+ runtime-friendly
  `cluster_rt_a`), `cluster_overide_a`, `ep_a` — the annotation payloads
  (plain constexpr structs used as `[[=...]]` values).
- `derive_member_annotation` — fills in the ZCL `type` via `type_to_type_id`
  substitution when omitted, and wires a default validator
  (`get_attribute_validator_for_type`: `T::validate_value` or generated enum
  range check).
- Extractors used by the rest of the library:
  `extract_ep_from_device`, `extract_clusters_from_ep` (sorted servers-first via
  `cluster_a::operator<`), `extract_attributes_from_cluster`,
  `extract_incoming_commands_from_cluster`, `extract_sending_commands_from_cluster`
  (all walk members **including base classes** through `refl::nsdms_with_parents`).
- `analyze_cluster(s)` → `ep_base_cfg_t` — counts server/client clusters,
  reporting attributes, CVC attributes for one endpoint.
- Compile-time verification: `verify_clusters_in_ep` (no duplicate cluster
  ID+role in one endpoint), `verify_member_in_cluster` (no duplicate attribute /
  command IDs in a cluster).

## 4. Types and serialization

- `impl/zbm_types.hpp` — `access_t` (bitmask + combos), `type_t` (mirrors
  `ZB_ZCL_ATTR_TYPE_*`), `role_t`, `addr_mode_t`, `frame_direction_t`,
  `frame_ctl_t`; `type_to_type_id<T>()` maps C++ types to ZCL types, with a
  `T::type_id()` escape hatch (used by `str_t`, `bin_t`, `bin_typed_t`,
  bitfield "map" structs).
- `impl/zbm_serialize.hpp` — `serializable_c`, `serializable_with_limit_c`,
  `validatable_c`, `cmd_arg_c` concepts; `serialize_to`/`serialize_from`/
  `serialize_limit` free functions (custom hook or raw memcpy).
- `impl/zbm_str.hpp` — attribute value types: `str_t<N>` (CharStr, `"..."_zstr`
  literal), `bin_t<N>`, `octet_buf_t<N>`, `bin_typed_t<T>`,
  `bin_typed_array_t<T,N>`, plus non-owning `str_view_t`/`octet_view_t`/
  `bin_view_t<T>`. All implement the serialization concepts, `type_id()` and
  length-prefix `validate_value`.
- `impl/zbm_comp_string.hpp` — `comp_str_t<N>` constexpr string used to build
  readable `static_assert` messages at compile time.

## 5. Device assembly

### Initializer capture — `impl/zbm_device_const_init.hpp`

`const_init_device<value>` stores the whole device initializer as an NTTP and
exposes it through a `friend` `get_const_device_initializer()` (keyed, default
key usable once). `has_const_device_initializer` detects its presence. The
framework uses it to check whether incoming-command handlers were actually
initialized (`cluster_t::has_any_cmd_in_initialized`) — if none were, the
cluster's command dispatcher is not generated at all (code size optimization).

### Global analysis — `impl/zbm_device.hpp`

- `analyze_global_cluster_info` — collects `(cluster id, role)` pairs across all
  endpoints; `addHandlerDepth` counts how many *additional* endpoints register
  the same pair (0 = single registration). The list is partitioned to keep only
  entries with depth > 0.
- `device_full_t<^^dev_ctx>` — the device object:
  - `ep_info_list` / `global_info_list` / `ep_list` (reflection of each EP
    member object via `std::meta::reflect_object`),
  - `ep_storage_t<I>` aliases the per-endpoint `ep_create_t` storage,
  - constructor builds `zb_af_device_ctx_t` from the `zb_af_endpoint_desc_t`s
    embedded in the endpoint storage,
  - `init()` → per-EP `value.init()` (cluster handler registration + buf pools),
  - `ep<EP>()` / `clusters<EP>()` accessors resolved at compile time by
    matching the `ep_a` annotation.

### Endpoint factories — `impl/zbm_ep.hpp`

- `simple_desc_t<ServerCount, ClientCount>` — `zb_af_simple_desc_1_1_t` plus
  the extended cluster list array (IDs beyond the first two).
- `ep_factory_t` — `consteval`: validates the EP, computes `ep_base_cfg_t` via
  `analyze_clusters`, substitutes `ep_base_t<cfg, ep_id, ep_mem_decl>` and
  `define_aggregate`s `struct ep_t { ep_base_t ep_data; }`.
- `ep_base_t` — `consteval` constructor fills the ZBOSS structures:
  simple descriptor (profile/device IDs, cluster count, first two cluster IDs
  inline + extended list), `zb_zcl_cluster_desc_t[]` (per cluster: ID, attribute
  array pointer/count, role mask, manufacturer code, and a `cluster_init`
  function pointer or `nullptr`), endpoint descriptor, reporting/CVC arrays
  sized from the config.
- `cluster_list_factory_t` (in `zbm_cluster.hpp`) — `define_aggregate`s the
  `cluster_list_t` storage struct with members named `cluster_server_<hex>` /
  `cluster_client_<hex>`; each member is a `cluster_t` bound to the concrete
  cluster object inside the user's device context (`reflect_object` of the
  member), so ZBOSS attribute tables point directly at user data.
- `cluster_handler_factory_t` — `define_aggregate`s `handlers_t` with members
  `handler_<hex>` for clusters that declare a `handler` type; the instances are
  constructed from the corresponding cluster data members.
- `ep_create_t` — ties it together as static storage:
  `constinit static inline` instances of `cluster_list_t`, `ep_front_t value`
  and `handlers_t`.
- `ep_front_t` (the object returned by `zb_ctx.ep<EP>()`) — user API:
  - `set<attr>()` / `set_checked<attr>()` — resolves the owning cluster and
    calls `zb_zcl_set_attr_val` (template substitution of `set_raw`),
  - `send_cmd<cmd>()` overloads (no-addr / short / long / group / bind-id) —
    substitute `send_cmd_impl` with the command's parameter types,
  - command tracking: `g_PreAllocBufs` (`pre_alloc_zb_bufs_out`, depth =
    `ep_a::cmd_queue_depth`), `g_IssuedCmds` table, per-command timeout alarms
    and completion callbacks,
  - `handler<ClusterType>()` — looks up the handler instance by generated
    member name,
  - `init()` — preallocates buffers and calls no-arg `init()` on handler types
    satisfying `cluster_handler_can_init`.

## 6. Cluster runtime layer — `impl/zbm_cluster.hpp`, `impl/zbm_cluster_impl.hpp`

- `cluster_t<cluster_ref, cluster_mem>` — builds `zb_zcl_attr_t[]` from the
  annotated members (mandatory `GLOBAL_CLUSTER_REVISION` first, `NULL`
  terminator last; `data_p` points into the user's cluster struct), stores the
  revision, exposes command lists (`cluster_cmd_info_t`) and "handling needs"
  bitflags (`kNeedsValueChecker`/`kNeedsCmdHandler`/`kNeedsWriteHook`).
- `generic_cluster_init<cluster, ep_mem, addDepth>` — the generated
  `cluster_init` callback: optional `pre_init`, then
  `zb_zcl_add_cluster_handlers(id, role, check_value, write_hook, cmd_handler)`
  with the generated dispatchers (only those actually needed). On
  `RET_ALREADY_EXISTS` (same cluster registered by another endpoint) the
  handlers are stored into a `g_AdditionalClusterHandlers<id, needs, depth>`
  slot instead; `unique` clusters assert against duplicates.
- Runtime dispatchers (per cluster/EP/depth):
  - `on_cluster_cmd_handling` — answers `GET_CMD_LISTS_PARAM`, routes frames
    arriving for other endpoints through the additional-handler slots, then
    matches the command ID and calls `call_cmd` (argument unpacking + handler
    invocation), and finishes the ZCL transaction per `cmd_handling_result_t`
    (`disable_default_response`, `RET_NOT_IMPLEMENTED` → `UNSUP_CMD`, ...).
  - `on_cluster_check_value` — runs the attribute's `validator` or the
    handler type's `validate_<attr>`; EP-routing for duplicates.
  - `on_cluster_write_hook` — deserializes the new value and calls the
    handler type's `hook_<attr>`; for clusters with auto-saved attributes it
    additionally applies the write itself and requests NVRAM persistence
    (section 7).
- `impl/zbm_cluster_impl.hpp` — reflection-based discovery and shape checking
  of the `hook_*` / `validate_*` naming conventions, producing detailed
  compile-time diagnostics via `comp_str_t`.

## 7. NVRAM persistence — `impl/zbm_persist.hpp`

Design document: [PERSISTENCE.md](PERSISTENCE.md).

- Annotations: `persist_a` (on cluster attributes — together with
  `attribute_a` — and on plain members), `persist_policy_a` +
  `persist_save_mode_t` (device-wide `Immediate`/`Debounced` save policy);
  `get_persist_policy` reads the policy annotation from the device context
  struct/object at compile time.
- `extract_persisted_members<^^dev_ctx>` — recursive consteval walk
  (depth-limited) collecting image leaves: `persist_a` members as whole
  images; clusters contribute only their `attribute_a`+`persist_a` members;
  other complete class-type members are walked as plain containers. All
  branching is `if constexpr` with consteval predicates — GCC 16 quirk:
  mixing runtime `if` with `else if constexpr` inside `template for` selects
  wrong branches.
- `nvram_persistence_t<dev_ref>` — per-device image layout
  (`[version byte][member images in declaration order]`; trivially-copyable
  members only; all members of a dataset must agree on `version`),
  serialize/deserialize with version-mismatch fallback to compiled-in
  defaults, `zb_nvram_register_appN_read/write_cb` registration
  (`register_all`, which also installs the policy's save-request function
  pointer), `save`/`save_all`.
- Auto-save: `cluster_t` gains `persisted_attrs_info` +
  `has_auto_saved_attributes()`; `get_handling_needs`, `cluster_needs_init`
  and `analyze_global_cluster_info` count such clusters as write-hook users,
  and `generic_cluster_init` registers the hook even without a handler type.
  `on_cluster_write_hook` applies the write itself via
  `apply_attr_write<cluster_data_ref_refl, attr, type>` (ZBOSS calls the hook
  before its own memcpy; wire sizes mirror `zb_zcl_get_attribute_size`), then
  requests persistence through `persist_impl::request_dataset_save`.
- Debounced policy: dirty mask (one bit per dataset, spinlock-protected) +
  one-shot `zigbee_schedule_alarm` (thread/ISR-safe) restarted by every
  request; the alarm handler stores the dirty datasets. Explicit `save()`
  clears the pending dirty bit of the dataset it stores (restoring it on
  failure), so explicit and deferred stores never duplicate.
- Free API: `register_persisted_data`, `save_persisted`, `save_persisted_all`,
  `mark_persisted_data_dirty`.

## 8. Commands — `impl/zbm_cmd.hpp` (+ endpoint part of `zbm_ep.hpp`)

- `cmd_out_t<Func>` — reflects the signature: parameter list (`g_Params`) and
  total size (max 10 args, ≤ `kMaxAllowedArgumentSize` = 100 bytes).
- Address tag types `short_addr_t`/`long_addr_t`/`group_addr_t`/`bind_id_addr_t`
  (+ `to_short`/`to_long`/`to_group`/`to_bind_id` factories) — overload
  selectors for `send_cmd`.
- `send_cmd_raw<Args...>` — builds the ZCL frame control (cluster-specific,
  manufacturer-specific, direction from cluster role, disable-default-response),
  serializes arguments via `serialize_to`, sends via
  `zb_zcl_finish_and_send_packet_new`.
- `send_cmd_mem<cmd_mem>` — static per-command senders (`to`, `to_short`, ...)
  produced by substituting the command/cluster annotations; used outside an
  endpoint object (e.g. by the poll-control implementation).
- Receive side: `cmd_to_arg_t` unpacks the raw payload into typed arguments
  (with bounds/alignment handling and error flag), `call_handler_method`
  invokes the handler (free function, function pointer, or `operator()`),
  optionally passing `cmd_raw_t` first; `cmd_handling_result_t{status, processed}`
  controls the ZCL response behavior.

## 9. Device-callback dispatch — `impl/zbm_handlers.hpp`

- `on_set_attribute_value<...>(ep_refl, target_refl)` — builds `cb_handler_t`
  records (free-function or instance+member-method form; the latter is wrapped
  into `refl::call_method_1arg`).
- `tpl_device_cb<generic_desc, handlers...>` — generates the registered
  callback. `details::organize_cb_into_lookup` computes the min/max
  `device_cb_id` range and, per ID, unrolls `generic_cb_handler<id, filtered...>`
  into a static function-pointer table.
- `generic_cb_handler` filters handlers by endpoint (from `ep_a`) and by
  cluster/attribute (from the target reflection), infers the handler shape
  (`infer_handler_type`: 0..3 args, raw vs typed), passes `zb_zcl_device_callback_param_t*`
  and/or the typed value — with `str_view_t`/`octet_view_t`/`bin_view_t<T>`
  views for string attributes — then falls through to
  `dev_cb_handlers_desc_t::default_handler`/`error_handler`.

## 10. Signal dispatch — `impl/zbm_signals.hpp`

- `tpl_signal_handler<zb_ctx, sig_handlers_t...>` — the generated
  `zboss_signal_handler` body: lazily calls `zb_ctx.init()` on the first
  signal, extracts signal ID/status, matches against the compile-time handler
  list, invokes via `details::invoke_signal` (checks handler shape: 0..2
  params, `zb_ret_t` first, typed second param per the built-in
  `g_SignalToParams` table, `void` or `std::optional<zb_ret_t>` return), and
  falls back to `zigbee_default_signal_handler`.

## 11. Buffers and alarms

- `impl/zbm_buf.hpp` — `buf_ptr_t`/`buf_view_ptr_t` RAII-ish wrappers around
  `zb_bufid_t`; `pre_alloc_zb_bufs_out<N>` fixed pool used for command sends.
- `impl/zbm_alarm.hpp` — `alarm_t`/`timer_t` over a fixed, spinlock-protected
  handle list mapped to `zb_schedule_alarm`; `alarm_ext_t`/`timer_ext_t` add
  inline-lambda support via `tools::fixed_function_t`; includes low-on-handles
  monitoring ("counter of death" → warm reboot).

## 12. Tools — `include/nrfzbmcpp/tools/`

- `zbm_refl_helpers.hpp` (`zbm::refl`) — `nsdms_with_parents` (member walking
  with bases), `name_with_hex` (generated member names), `find_member_by_name`,
  callable introspection (`get_callable_type`, `operator()` lookup),
  `mem_ptr_traits`, `call_method_1arg`.
- `zbm_formatter.hpp` — dependency-free `std::format`-like formatting
  (`format_value_to`, `formatter_t<T>` customization points,
  `BufferFormatter`, `format_to_silent`).
- `zbm_misc_helpers.hpp` — `scope_exit_t`, `overloaded`, `FMT_PRINT`/
  `FMT_PRINTLN` macros (compile out under `NDEBUG` unless `FORCE_FMT`).
- `zbm_ring_buffer.hpp`, `zbm_thread_lock.hpp` (`spin_lock_t`, `lock_guard_t`,
  `sync_var_t`), `zbm_type_traits.hpp`, `zbm_function.hpp`
  (`fixed_function_t` small-buffer callback).
- `zbm_button_wake_factory_reset.hpp` — ready input-callback handler for
  sleepy devices (short press → turbo-poll window, long press → factory reset).

## 13. Cluster definitions — `zcl/`, `misc_zc/`, `src/`

- `zcl/*.hpp` — declarative cluster structs (see README table). Notable
  building blocks: `measure_tpl_*_t<ClusterID>` templates behind all measuring
  clusters; `poll_ctrl_*` variants + `configure_poll_control` + quarter-second
  literals; `make_battery_measurements_block` ADC helper.
- `misc_zc/*.hpp` — example manufacturer-specific clusters (`sensor_ctrl_t`,
  `status_t`, `air_q_t`).
- `src/zcl/zbm_zcl_poll_ctrl_impl.cpp` — the only out-of-line TU: the
  `poll_ctrl_impl::handler` implementing automatic check-in (bind verification
  before sending, no-response timer, fast-poll control), interval
  validation, write hooks persisting to NVRAM. Demonstrates the
  `cmd_raw_t` + `send_cmd_mem` low-level paths.

## 14. Build — `CMakeLists.txt`

`NrfZBMCpp` is a static library with `INTERFACE` include directory and PUBLIC
`-freflection`. It inherits Zephyr/Kconfig flags through `zephyr_interface` and,
when available, links `zboss` PUBLIC so the library and its consumers use the
same ZBOSS role, configuration, and ABI definitions.

## 15. Storage and lifetime model

- All per-endpoint ZBOSS structures live in `constinit static inline` members
  of `ep_create_t` instantiations (one per annotated EP member), referenced by
  `device_full_t`; there is no dynamic allocation anywhere.
- Attribute data lives in the user's `dev_ctx` struct (cluster members);
  generated attribute tables hold pointers into it.
- ZBOSS-facing structs use `ZB_PACKED_STRUCT`/`alignas(4)` to match stack
  expectations on ARM.
- Handlers, buffers and command tracking are per-endpoint statics
  (`g_PreAllocBufs`, `g_IssuedCmds`); duplicate-cluster handlers live in
  `g_AdditionalClusterHandlers` slot arrays.
