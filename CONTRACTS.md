# `nrf_zbm_cpp` Contracts and Assumptions

Intended caller-visible contracts and verified ZBOSS runtime ground truth for `nrf_zbm_cpp` at `HEAD 3aa2444` (cross-checked against `ncs-zigbee.git/lib/zboss`, `libzboss.ed.a`, and the four baseline reviews under `app/watering/ai/reviews/`).

> **Note:** This document defines **intended** contracts and verified ZBOSS behavior, plus how each invariant is currently enforced (**compile-time**, **runtime check/assert**, **documented only**, or **unverified dependency**). Where the current implementation deviates from an intended contract, the defect is tracked separately in `app/watering/ai/reviews/overall-correctness-review.md` and `overall-correctness-tracker.md`.

---

## 1. Threading, Execution Context & Initialization Lifecycle

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| T-1 | Zigbee APIs (`ep.set<>`, `ep.set_checked<>`, `ep.read<>`, `ep.send_cmd<>`, `send_cmd_raw`, `save_persisted`, `save_persisted_all`) **must be called from the ZBOSS thread** (scheduler callbacks or signal handlers). Arbitrary non-ZBOSS threads/ISRs are outside the supported calling contract. | Documented only | `USAGE.md` §5, §16; `PERSISTENCE.md` §5, §10; `attribute-read-review.md` |
| T-2 | Under T-1, `zigbee_schedule_alarm_cancel()` takes the **direct in-thread path** (`zb_nrf_platform.c:498-502` → `zb_schedule_alarm_cancel()`), removing a pending exact-match alarm (`0x00`–`0xFD`) with `RET_OK` or returning `RET_NOT_FOUND` without queuing a cancellation request. It does **not** return `RET_OVERFLOW` on this path. | Verified in `libzboss.ed.a` (`zb_scheduler.ed_delto.o`) | `attribute-read-review-second-opinion.md` §2 |
| T-3 | ZCL send-status and abort callbacks are always **deferred** via `ZB_SCHEDULE_CALLBACK` (`zcl_common.c:778,2272,2757`), never synchronous. Under T-1, callers may register tracking state immediately after `send_cmd_raw()` returns `RET_OK`. | ZBOSS source-verified | `command-send-review.md` §4.1 |
| T-4 | Calls from application threads or ISRs must be marshalled onto the ZBOSS thread via `zigbee_schedule_callback` / `zigbee_schedule_callback2` / `zb_schedule_app_callback`. | Documented only | `USAGE.md` §5, §16; `PERSISTENCE.md` §5 |
| T-5 | **Initialization split:** Cluster command/validator/hook registration (`generic_cluster_init` → `zb_zcl_add_cluster_handlers`) runs during **`ZB_AF_REGISTER_DEVICE_CTX`** (`zb_af_register_device_ctx` → `zb_zcl_init_endpoint`), **not** during the first-signal `zb_ctx.init()`. `tpl_signal_handler` lazily runs `zb_ctx.init()` once on the first Zigbee signal to pre-allocate `g_PreAllocBufs` and call zero-arg `handler::init()`. | Verified in ZBOSS + `impl/zbm_ep.hpp`, `impl/zbm_signals.hpp` | `zb_af_register_device_ctx` call graph |
| T-6 | **Persistence debounce exception:** Under `Debounced` policy, `mark_persisted_data_dirty()` uses a spinlock-protected dirty mask and OSIF-marshalled `zigbee_schedule_alarm` / `zigbee_schedule_alarm_cancel`, intended for non-ZBOSS threads/ISRs; the actual `zb_nvram_write_dataset()` runs in the ZBOSS thread alarm callback. | Documented + partial locking | `PERSISTENCE.md` §7; `impl/zbm_persist.hpp:66,198-206` |
| T-7 | `alarm_t` holds its spinlock only around freelist `Allocate()` / `Free()`, not around `Cancel()`, handle transitions, or callback execution; callers must not assume full cross-thread safety on `alarm_t` instances. | Code inspection | `impl/zbm_alarm.hpp:48-64,104-156` |

---

## 2. ZBOSS Buffer & Callback Ownership

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| B-1 | **Two distinct buffer allocators** must never be mixed: tracked/pooled sends and reads return buffers via `g_PreAllocBufs.deallocate(buf)` (calling `zb_buf_reuse()`), while raw ZBOSS-buffer callers (`send_cmd_raw` with `cb == NULL`, `send_cmd_mem`) free buffers via `zb_buf_free(buf)`. | Documented + `ZB_ASSERT` on pool overflow | `zboss-buffer-ownership.md`; `impl/zbm_buf.hpp:73-85` |
| B-2 | `zb_buf_reuse()` **zeroes** buffer contents (`zboss_api_buf.h:415-421`). Send-status metadata (`ZB_BUF_GET_PARAM(buf, zb_zcl_command_send_status_t)`) **must be copied to a local** before calling `g_PreAllocBufs.deallocate(buf)`. | Code inspection (fixed at `17276ba` / `8c767e4`) | `command-send-review.md` §6; `impl/zbm_ep.hpp:305-309,973-975` |
| B-3 | **`zb_zcl_finish_and_send_packet_common()` return ambiguity:** For `cb == NULL`, `RET_CANCELLED` means *freed by ZBOSS* on device-disabled (`zcl_common.c:2452-2461`), but *caller-owned* on SubGHz suspension (`zcl_common.c:2580-2585`). `send_cmd_raw` forbids `ZB_ZCL_SUPPORT_CLUSTER_SUBGHZ` at compile time and frees on `(!cb && res != RET_OK && res != RET_CANCELLED)`. | `static_assert(false)` under SubGHz | `zboss-buffer-ownership.md`; `impl/zbm_cmd.hpp:78-80,108-111` |
| B-4 | For `cb != NULL`, `zb_zcl_finish_and_send_packet_common()` routes submission errors via `zb_zcl_schedule_status_abort()` and returns `RET_OK` (`zcl_common.c:2452-2456,2755-2759`). A non-`RET_OK` return occurs only on **serialization failure** before handoff; deallocate `b` on non-`RET_OK`, and do **not** deallocate `b` if alarm scheduling fails after `RET_OK`. | ZBOSS source-verified | `command-send-review.md` §4.1; `impl/zbm_ep.hpp:407-412,662-677` |
| B-5 | On send/read timeout, timeout callbacks must **not** free or deallocate the outgoing buffer because ZBOSS still owns it; the buffer is returned exclusively by the late send-status callback (`on_send_cmd_cb` / `on_send_read_attr_cb`). | Code inspection | `impl/zbm_ep.hpp:287-316,989-1003` |
| B-6 | **Critical unverified dependency (`G-01`):** Pool conservation requires ZBOSS to eventually invoke the send-status callback for every accepted frame, including **unacknowledged** sends (group/broadcast destinations and `cfg.response = false`). Lives in precompiled `libzboss.a` (`af_rx_delto.o`). | **Unverified** (needs runtime test) | `command-send-review.md` §3 G1 |
| B-7 | Pre-allocated buffer slots must use `ZB_BUF_INVALID` (not `0`) to distinguish uninitialized slots from valid ZBOSS buffer ID `0`, and `g_PreAllocBufs.init()` must succeed for all slots during `zb_ctx.init()`. | `ZB_ASSERT(bufsAllocationFailures == 0)` | `impl/zbm_buf.hpp:50-95`; `impl/zbm_ep.hpp:590-591` |
| B-8 | Incoming ZCL send-status callbacks are always invoked by ZBOSS with a non-zero buffer ID (`zb_zcl_register_cb` asserts `param != 0`, `zcl_common.c:700-741`). `tpl_device_cb` receives a non-owning `buf_view_ptr_t`; `tpl_signal_handler` and `read_attributes_response_handler_helper` own and free via `buf_ptr_t`. | ZBOSS source-verified + code inspection | `impl/zbm_buf.hpp:24-45`; `impl/zbm_handlers.hpp:324`; `impl/zbm_signals.hpp:122` |
| B-9 | All generated ZBOSS descriptors (`cluster_list_t`, `ep_front_t`, `handlers_t`) are `constinit static inline` storage referencing the user's static `dev_ctx` object directly. `dev_ctx` and any registered handler/cluster instances must have static storage duration; no dynamic allocation occurs. | Language / `constinit` | `IMPLEMENTATION.md` §15; `impl/zbm_ep.hpp:1036-1044` |
| B-10 | `zbm::const_init_device<value, Key>` with the default `Key = void` may be used **at most once per program**. | Link/compile error | `USAGE.md` §3, §16; `impl/zbm_device_const_init.hpp:12-20` |

---

## 3. ZCL Cluster Registration, Handlers & Write Validators

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| C-1 | **ZBOSS write-attribute validator return mapping (`zcl_common.c:938-961`):** `on_cluster_check_value` (`check_value` callback) return codes are mapped by ZBOSS as follows: **`RET_ERROR`** → `ZB_ZCL_STATUS_INVALID_VALUE` (**blocks write**); **`RET_BLOCKED`** → `ZB_ZCL_STATUS_READ_ONLY` (**blocks write**); **`RET_UNAUTHORIZED`** → `ZB_ZCL_STATUS_NOT_AUTHORIZED` (**blocks write**); **`RET_OUT_OF_RANGE`** → explicitly mapped to **`ZB_ZCL_STATUS_SUCCESS`** (ZCL8 limit-reached semantics); **every other code** (including `RET_INVALID_PARAMETER` and `RET_BUSY`) falls through to **`ZB_ZCL_STATUS_SUCCESS`**. On `SUCCESS`, ZBOSS executes an unbounded `ZB_MEMCPY(attr_desc->data_p, value, zb_zcl_get_attribute_size(attr_desc->type, value))` (`zcl_common.c:1063-1064`) using the wire length with no destination bounds check. Validators that intend to reject a write **must return `RET_ERROR`** (or `RET_BLOCKED`/`RET_UNAUTHORIZED` when appropriate). | ZBOSS source-verified (library validators currently deviate — see `C-05`) | `ncs-zigbee.git/lib/zboss/src/zcl/zcl_common.c:938-961,1063-1064`; `zcl_general_commands.c:697-727` |
| C-2 | **`pre_init` vs. library handler collision:** ZBOSS `*_ROLE_INIT` functions (e.g., `zb_zcl_poll_control_init_server`, `zb_zcl_time_init_server`) call `zb_zcl_add_cluster_handlers` internally for the same `(cluster_id, role)`. A cluster **cannot** combine such a `pre_init` with library-managed handlers (`cmd_in`, validators, write hooks, or autosave) without colliding on `RET_ALREADY_EXISTS` and dropping library handlers. | Enforced by compile-time `static_assert` (M-04) | `zcl_poll_control_commands.c:82-88`; `zcl_time.c:266-274`; `impl/zbm_cluster.hpp:535-597` |
| C-3 | **Write-hook timing:** ZBOSS invokes `zb_zcl_write_attr_hook` **before** copying the new value into `attr_desc->data_p`. Any hook that persists or inspects the attribute value synchronously must deserialize from the incoming `new_value` pointer (or call `apply_attr_write()` first); reading the struct member directly sees the *previous* value. | ZBOSS source-verified | `PERSISTENCE.md` §6; `impl/zbm_cluster.hpp:455-478` |
| C-4 | Within one endpoint, no two clusters may share `(id, role)`. Within one cluster, no attribute, `cmd_in`, or `cmd_out` ID may repeat (including inherited members). Clusters with `cluster_a::unique = true` may appear at most once across all endpoints. | `static_assert` (incomplete for derived clusters / non-init clusters — see `M-05`) | `impl/zbm_annotations.hpp:409-453`; `impl/zbm_cluster.hpp:254-256,524-531` |
| C-5 | `cluster_a::handler` must be constructible from a reference to the cluster data struct. Convention methods must be **static**: `hook_<attr>` as `void(uint8_t ep, T)`; `validate_<attr>` as `zb_ret_t(zb_uint8_t*)`. Intended initialization supports zero-arg `init()`, and (for endpoint-aware handlers like Poll Control) `init(uint8_t ep)`. | Partial concept/`static_assert` (see `C-03`, `L-17`) | `USAGE.md` §9; `impl/zbm_ep.hpp:185-188,594-597` |
| C-6 | **Handler-discovery consistency:** Cluster registration (`cluster_needs_init()`), global duplicate-depth calculation (`analyze_global_cluster_info()`), and runtime dispatch slot arrays must agree on the full set of handler needs (`pre_init`, `cmd_in`, validators, `hook_*`, autosave) and key duplicate arrays cleanly by `(cluster_id, role)` with null-safe fallback. | Intended contract (see `M-02`, `M-03`) | `impl/zbm_cluster.hpp:15-20,75-79`; `impl/zbm_device.hpp:23-53` |
| C-7 | Per-member `[[=cluster_overide_a]]` overrides on endpoint cluster members are intended to take precedence over the type's base `[[=cluster_a]]`. | Intended contract (currently broken — see `H-08`) | `USAGE.md` §9; `impl/zbm_annotations.hpp:229-236,296` |
| C-8 | Incoming command handlers must return `cmd_handling_result_t` (`{status, processed}`), optionally taking `cmd_raw_t` first. `RET_NOT_IMPLEMENTED` → `UNSUP_CMD`; `RET_BUSY` transfers buffer ownership to the handler (sends nothing); `RET_OK` with `disable_default_response` frees the buffer. | `static_assert` | `USAGE.md` §6, §16; `impl/zbm_cluster.hpp:273-295,371-385` |
| C-9 | `zb_zcl_add_cluster_handlers` errors (including `RET_ALREADY_EXISTS` and `RET_EMPTY` when exceeding ZBOSS's handler table limit) must be surfaced, not silently discarded. | Intended contract (see `L-05`) | `impl/zbm_cluster.hpp:562-597` |

---

## 4. Attribute Read, Command Send & Command Dispatch

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| R-1 | Outgoing commands support at most **10 arguments**, total serialized payload **≤ `kMaxAllowedArgumentSize` (100 bytes)** excluding the ≤5-byte ZCL header (100 + 5 + ~28 B APS tail = 133 B ≤ 152/164 B `ZB_IO_BUF_SIZE`; exact default tail offset is gap `G-02`). | `static_assert` (uses `sizeof`, see `L-03`) | `USAGE.md` §16; `impl/zbm_cmd.hpp:10,27,168` |
| R-2 | Tracked send timeout (`kTimeout`) must be `< 60 * 1000` ms; `0` (default of `cmd_out_a::timeout_ms`) arms **no** alarm. Fire-and-forget sends (`cfg.cb == nullptr`) consume a pooled buffer without an `issued_cmd_t` slot or alarm and return **`std::unexpected(RET_OK)`** on success (intentional). | Runtime assert + documented design | `impl/zbm_ep.hpp:654-659,673,681-682` |
| R-3 | `send_cmd_raw()` gives **cluster `manuf_code` precedence** over command `manuf_code`, hard-codes profile `ZB_AF_HA_PROFILE_ID`, and disables APS-level security (`ZB_FALSE`; NWK security still applies). Tracked `send_cmd()` couples `cfg.response` to both `default_response` and `aps_ack`; `read_impl()` sets `default_response = false`, `cluster_specific = false`, `aps_ack = true`. | Code inspection | `impl/zbm_cmd.hpp:67-73,81,105`; `impl/zbm_ep.hpp:406,661` |
| R-4 | Address mode tags (`short_addr_t`, `long_addr_t`, `group_addr_t`, `bind_id_addr_t`) are accepted **only as the first argument** of `send_cmd()`. `cmd_out_a::cmd_queue_depth == 0` reserves one slot per cluster with any `cmd_out_a`; `kPreAllocatedOutBuffersCount = kCmdQueueSize + read_attribute_support`. | Concept / `consteval` | `impl/zbm_ep.hpp:228-242,256,505` |
| R-5 | **Incoming command decoding:** Wire arguments must be decoded strictly in **left-to-right declaration order** before calling the handler, with bounds checking before any reference formation. Unknown incoming commands should return `UNSUP_CLUSTER_COMMAND` (not `RET_OK`). | Intended contract (see `C-01`, `M-01`, `L-01`) | `impl/zbm_cmd.hpp:181-256`; `impl/zbm_cluster.hpp:336` |
| R-6 | Correlation IDs (`g_cmd_num` / read timeout IDs) must not alias an active outstanding request. Read request slots are capped at **0..16** (`ep_a::read_attribute_support`), keeping alarm timeout IDs in `0..15` disjoint from `ZB_ALARM_ALL_CB` (`0xFE`) and `ZB_ALARM_ANY_PARAM` (`0xFF`). | `static_assert(<= 16)`; `g_cmd_num` wraps (see `L-04`) | `impl/zbm_ep.hpp:251-261,434-441,670-678` |
| R-7 | All attributes passed to one `ep.read<cfg, Attrs...>()` call must belong to the **same logical cluster** (including inherited base-struct attributes), and the endpoint must host the **counterpart role**. Only `Dst16EP`/`Dst64EP` and **fixed-size** ZCL types are supported. Undecoded/truncated/status≠SUCCESS records intentionally yield `std::nullopt`. | `static_assert` (raw `parent_of` bug — see `M-09`) + design decision | `impl/zbm_ep.hpp:364-380,603-608,760-798` |
| R-8 | User read-callback functor size must fit `2 * sizeof(void*)`, internal wrapper `4 * sizeof(void*)` (`alignof(F) <= alignof(void*)`). Read responses match only active slots with matching `cluster_id`, direction, wire TSN, `dst_ep`, and `response_address_matches()`. | `static_assert` + code inspection | `impl/zbm_ep.hpp:258-259,917-969` |

---

## 5. Serialization, Wire Values & ZCL Declarations

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| S-1 | Length-prefixed string/binary types (`str_t<N>`, `bin_t<N>`, `bin_typed_t<T>`, `bin_typed_array_t<T, N>`) store encoded payload length as an **unsigned byte** (`uint8_t`, not signed `char`), report encoded length (not capacity) from `size()`/`sv()`/`serialize_to()`, and compute wire size as `size_t(size()) + 1` (never wrapping `uint8_t` at length 255). | Intended contract (see `H-07`, `H-09`, `M-12`) | `impl/zbm_str.hpp` |
| S-2 | Default-constructed buffer wrappers (`str_buf_t<N>`, `octet_buf_t<N>`) must have deterministic empty length (`0`) and must expose `type_id()` / `validate_value` if used as writable attributes. | Intended contract (see `H-09`) | `impl/zbm_str.hpp:76-87,112-123` |
| S-3 | Packed wire representations (`bin_typed_t`, `bin_typed_array_t`, `bin_view_t<T>`) must **not** expose misaligned `T&`/`T*` references into offset-1 packed wire bytes; multi-byte access must use `memcpy` or aligned storage. | Intended contract (see `H-09`) | `impl/zbm_str.hpp:289-433` |
| S-4 | **Global `ClusterRevision` (`0xFFFD`):** Must be declared as `ZB_ZCL_ATTR_TYPE_U16` (`0x21`) — never `type_t::Invalid` (`0xFF`, which makes `zb_zcl_get_attribute_size()` return 255) — with each cluster's ZBOSS `*_CLUSTER_REVISION_DEFAULT` (or `1` for custom clusters). | Intended contract (see `H-01`) | `zb_zcl_common.h:804-810`; `impl/zbm_cluster.hpp:198-205` |
| S-5 | Bundled ZCL attribute wire types must match ZBOSS/ZCL specs (e.g., Relative Humidity = `U16`, CO2 = `SINGLE` (`float`), Temp `Tolerance` = `U16`, `ph_env` = `8BIT_ENUM`, `location_id`/`ph_env` access, `batt_manufacture` capacity, `batt_alarm_state` access vs. reporting, Level Control `CurrentLevel` default `0xFF`, revision-aware command payloads). | Intended contract (see `M-14`, `M-19`, `L-15`) | `ncs-zigbee.git/lib/zboss/include/zcl/` |
| S-6 | Manufacturer-specific attribute descriptors require propagating `manuf_code` instead of hard-coding `ZB_ZCL_NON_MANUFACTURER_SPECIFIC` (and matching `zb_zcl_set_attr_val()` usage). | Intended contract (see `M-06`) | `impl/zbm_cluster.hpp:203,220`; `impl/zbm_ep.hpp:349` |
| S-7 | Device callback dispatch (`tpl_device_cb`) must preserve ZBOSS's `RET_NOT_IMPLEMENTED` when no handler matches and subtract `rng.min` when indexing `cb_id_lookup`. `ZB_NLME_STATUS_INDICATION` maps to the 4-byte params struct (`zb_zdo_signal_nlme_status_indication_params_t`). | Intended contract (see `M-07`, `M-08`, `L-07`) | `impl/zbm_handlers.hpp:332,343`; `impl/zbm_signals.hpp:45` |

---

## 6. NVRAM Persistence

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| P-1 | `register_persisted_data<^^dev_ctx>()` **must run before `zigbee_enable()`** (datasets are loaded during stack init). Only **one device context** per application is supported (`g_DatasetSaveFn` / `g_SaveRequestFn` are single global pointers). | Documented only | `PERSISTENCE.md` §5, §6, §10; `impl/zbm_persist.hpp:104-110,615-649` |
| P-2 | Persisted members must be **trivially copyable**; inside a cluster, `persist_a` requires `attribute_a`. All members of a dataset share one `version` byte; mismatch or truncation restores defaults. | `static_assert` | `PERSISTENCE.md` §2, §4, §8; `impl/zbm_persist.hpp:208-227,269-307,369-388` |
| P-3 | Dataset image layout is `[version byte][members in declaration order][0..3 zero-pad bytes]`, rounded up to a 4-byte multiple (≥ 4 B) for `zb_osif_nvram_write` and ≤ `UINT16_MAX`. | `consteval` `aligned_image_size()` (cap check missing — see `L-16`) | `PERSISTENCE.md` §4; `impl/zbm_persist.hpp:478-493` |
| P-4 | Auto-save supports fixed-width ZCL types in `zcl_attr_wire_size()` (calls `apply_attr_write()` before requesting save because of C-3). `persist_a::autosave` is ignored on plain (non-ZCL) members; apps call `save_persisted` / `mark_persisted_data_dirty` explicitly. | `static_assert` / documented | `PERSISTENCE.md` §2, §6, §10; `impl/zbm_persist.hpp:407-454` |
| P-5 | Under `Debounced` policy, writes within `window_ms` are coalesced (power-loss window). Dirty-bit restoration on failure must apply **only** to used datasets whose NVRAM write actually failed, and debounce alarm scheduling failures must be handled. | Intended contract (see `M-13`) | `impl/zbm_persist.hpp:198-206,552-591` |

---

## 7. Poll Control, Alarms & Utility Helpers

| ID | Contract | Enforcement | Source |
|---|---|---|---|
| U-1 | **Poll Control units & lifecycle:** Wire/attribute intervals (`check_in_interval`, `fast_poll_timeout`, `long_poll_interval`) are in **quarter-seconds** (250 ms); ZBOSS PIM APIs (`zb_zdo_pim_set_fast_poll_timeout`, `zb_zdo_pim_set_long_poll_interval`) take **milliseconds** (`ZB_QUARTERECONDS_TO_MSEC` / `uint64_t * 1000 / 4`). `handler::init(ep)` must bind `g_pHandler` before callbacks run; `stop()` must never pass endpoint ID `ep` to `zb_buf_free()`; incoming `check_bind` must use destination `ep`. | Intended contract (see `C-03`, `C-04`, `H-02`, `H-03`, `M-15..M-18`, `L-14`) | `zboss_api_zdo.h:3568-3573`; `zbm_zcl_poll_ctrl_impl.cpp` |
| U-2 | **RAII & callable invariants:** Ownership wrappers (`buf_ptr_t`, `scope_exit_t`, `lock_guard_t`, `alarm_t` / `timer_ext_t`) must be **non-copyable** (and non-movable when holding self-pointers). A moved-from or `nullptr`-constructed `fixed_function_t` must evaluate falsy (`!fn`). | Intended contract (see `M-21`, `M-22`, `L-09`) | `impl/zbm_buf.hpp`; `impl/zbm_alarm.hpp`; `tools/zbm_misc_helpers.hpp`; `tools/zbm_thread_lock.hpp`; `tools/zbm_function.hpp` |
| U-3 | **Containers & formatters:** `ring_buffer_t<T, N>` must size `kBufSize` without integer overflow for all valid `N` and handle destruction cleanly. `zbm_formatter.hpp` must never read past `string_view::end()`, underflow stack digit buffers on 64-bit ints/`INT_MIN`, or underflow `BufferFormatter(pDst, 0, true)`. | Intended contract (see `H-04`, `H-05`, `H-06`, `L-08`, `L-11`) | `tools/zbm_ring_buffer.hpp`; `tools/zbm_formatter.hpp` |
| U-4 | **Battery helper (`zbm_zcl_power_config_tools.hpp`):** Percentage must clamp to `[0, 200]` with `max > min`; cross-thread scheduling must pass sampled voltage by value; `g_Battery` must be published only after ADC readiness and channel setup succeed. | Intended contract (see `M-20`) | `zcl/zbm_zcl_power_config_tools.hpp:78-145` |

---

## 8. Toolchain & ZBOSS Upgrade Watchlist

| ID | Requirement | Source |
|---|---|---|
| W-1 | Requires **GCC 16** (`arm-zephyr-eabi-g++` 16.2) with **`-std=c++26 -freflection`** (compatible with `-fno-exceptions -fno-rtti`). `std::meta::info` is consteval-only and must be materialized before runtime calls. | `README.md`; `CMakeLists.txt` |
| W-2 | On any **ZBOSS upgrade**, re-verify both readable source and the **actually linked archive** (`libzboss.a` / `libzboss.ed.a`): (1) `zb_zcl_finish_and_send_packet_common()` return paths for `cb == NULL` and `cb != NULL`; (2) all `RET_CANCELLED` paths; (3) `zb_zcl_register_cb()` and APS confirm handling; (4) `zcl_common.c:938-961` validator return-code mapping; (5) `zb_schedule_alarm_cancel()` `*p_param` zeroing behavior; (6) `ZB_AF_REGISTER_DEVICE_CTX` init order; (7) unverified runtime gaps `G-01..G-05` in `overall-correctness-review.md`. | `zboss-buffer-ownership.md` + review findings |

---

## 9. Documented Limitations & Intentional Non-Defects (Do Not Re-Report)

- **`level_ctrl_t` incoming command pointers:** declared `void(...)` instead of `cmd_handling_result_t(...)`, making handler instantiation fail to compile; effectively attribute-only (`USAGE.md` §16).
- **`groups_t` / `scenes_t`:** attribute shells with ZBOSS pre-init only (`USAGE.md` §16).
- **`ep_a::profile_id`:** unused; HA profile (`ZB_AF_HA_PROFILE_ID`) is hard-wired (`USAGE.md` §3, §16).
- **Fire-and-forget return value:** `send_cmd()` returns `std::unexpected(RET_OK)` on success (`command-send-review.md` §5 O3).
- **`nullopt` propagation on attribute reads:** undecoded/truncated/status≠SUCCESS records yield `std::nullopt` (`attribute-read-review.md` finding 16 withdrawn).
- **Example `watering/src/zigbee.cpp` `setup()` ordering:** calls `send_cmd`/`read` before `zigbee_enable()` as illustration only (`attribute-read-review.md` finding 2).
- **Unchecked `buf` ternary in `on_send_read_attr_cb`:** unreachable because ZBOSS asserts `param != 0` (`attribute-read-review-second-opinion.md` §3).
- **In-thread `zigbee_schedule_alarm_cancel()` direct path:** cannot return `RET_OVERFLOW` (`attribute-read-review.md` finding 18 withdrawn; `command-send-review.md` §5 O5).
- **Degenerate `pre_alloc_zb_bufs_out<0>`:** GCC zero-length array extension only when `kCmdQueueSize == 0 && read_attribute_support == 0` (`command-send-review.md` §5 O2).
- **Fire-and-forget pool contention:** shares `g_PreAllocBufs` with tracked sends; fails gracefully with `RET_NO_RESOURCES` (`command-send-review.md` §5 O1).
- **Prior review closures verified at `3aa2444`:** Attribute-read findings 1, 3–15, 17, 20–23 (`d7968f1`) and command-send brief items (`timeout_ms == 0`, `init()` assert, auto queue depth, fire-and-forget entry skip, alarm-fail double-free, status copy-before-`deallocate`, `RET_CANCELLED` + SubGHz guard) are already fixed.
