# Poll Control: deliberate ZCL deviations and library design choices

## Scope

This document records the intentional differences and design policies of the
automatic Poll Control server in `nrf_zbm_cpp`. It applies to
`poll_ctrl_auto_t` together with `configure_poll_control()` and its
`poll_ctrl_impl::handler`. The declarative `poll_ctrl_basic_t` and
`poll_ctrl_manual_t` variants do not, by themselves, provide that automatic
state machine.

This is **not** a claim of complete ZCL conformance. The reference is ZCL
Poll Control revision 3 (ZCL document 07-5123, revision 8), with ZBOSS
v1.4.1 used as an implementation reference rather than as a substitute for
the ZCL text. The detailed findings and current verification results are in
the watering application's `ai/reports/zbm_poll_cluster_review.md`.

The categories used below are:

- **Intentional deviation:** an accepted difference from strict ZCL behavior.
- **Library policy:** an implementation choice that is not necessarily a ZCL
  deviation.
- **Aligned choice:** behavior intended to follow ZCL or the ZCL attribute
  table rather than reproduce a ZBOSS quirk.
- **Open issue:** a known defect or unresolved interpretation; it is not
  approved by this document.

## 1. Ownership and architecture

### Custom owner instead of the ZBOSS legacy owner

The application disables ZBOSS's legacy Poll Control owner with
`zb_zcl_poll_control_set_legacy_enabled(ZB_FALSE)` before device-context
registration. The custom handler then owns Check-in scheduling and uses the
existing `ZB_NVRAM_HA_POLL_CONTROL_DATA` persistence path. This prevents two
implementations from starting or owning Poll Control at the same time. It is
an integration/design choice, not a ZCL wire-format deviation. See
`ZBOSS_PATCHES.md`, patch `0003-disable-legacy-poll-control.patch`.

ZBOSS's private `ADDR_DATA` and `STATUS_DATA` state is not exposed as standard
ZCL attributes. The library does not reproduce those private attributes just
to imitate ZBOSS internals. Re-enabling legacy ZBOSS behavior after
legacy-disabled HA writes requires restoring its invalid endpoint/address
sentinels; that is a ZBOSS integration concern, not a ZCL requirement.

### Single endpoint and device-global polling state

`poll_ctrl_basic_auto_t` is declared with `.unique = true`. The library's
`cluster_a::unique` contract and `check_unique_cluster()` enforce that the
automatic cluster appears at most once across the device's endpoints.

There is one global `g_pHandler`, one response window, and one longest
fast-poll deadline. PIM fast polling and long polling are device-global
mechanisms. The library therefore deliberately does **not** provide multiple
Poll Control server endpoints or per-endpoint Poll Control state machines.
Full ZCL any-endpoint behavior is outside the selected scope.

Binding checks use `g_pHandler->ep` for both outgoing and incoming commands.
That is consistent with the single-endpoint restriction; ZBOSS's
`ZB_ZCL_BROADCAST_ENDPOINT` any-endpoint binding check is not implemented.
The outgoing Check-in also uses that handler endpoint as its source endpoint.

### Binding-based Check-in transmission

`send_check_in_validated()` uses `send_cmd_mem<...>::to()`. That selects
`NoAddr_NoEP`, mapped to `ZB_APS_ADDR_MODE_DST_ADDR_ENDP_NOT_PRESENT` (`0x00`),
which ZBOSS calls binding mode. ZBOSS/APS resolves the bound destination(s);
there is no per-client loop in `send_cmd_mem`. ZBOSS's own Poll Control
implementation uses the same addressing mode for Check-in.

Consequently, one C++ send call must not be interpreted as a one-client
unicast. The library's intentional multi-client state is the shared response
window described below, not a manual enumeration of binding entries.

The raw command sender also has these library-level policies:

- It uses a caller-supplied ZBOSS buffer and requests APS acknowledgment by
  default (`aps_ack = true`), with immediate submission.
- It lets ZBOSS generate the TSN and does not capture it for echo correlation.
  This is suitable for the send-status/APS-ack path, but it is not a
  per-client response-generation tracker.
- It hard-wires the HA profile and disables APS-level security for raw sends;
  NWK-layer security still applies. This is an intentional HA-only framework
  choice with the caveat that a cluster requiring APS security is not
  supported by this raw-send policy.
- The raw command sender rejects SubGHz at compile time. That is a platform
  limitation of the command sender, not a Poll Control ZCL deviation.

Relevant implementation locations are `include/nrfzbmcpp/impl/zbm_cmd.hpp`,
`include/nrfzbmcpp/impl/zbm_types.hpp`, and
`include/nrfzbmcpp/impl/zbm_ep.hpp`; the HA-profile restriction is also
recorded in `CONTRACTS.md` §9.

## 2. Check-in lifecycle choices

### Initial start timing — documented functional difference

The default `handler::start()` path sends a Check-in immediately. ZBOSS's
`start_internal()` schedules its first Check-in callback after one Check-in
Interval instead. ZCL §3.16.4.4 does not unambiguously mandate the first
delay, so this is documented as a functional difference, not asserted here as
a definite ZCL **SHALL** violation.

### Zero Check-in Interval

A zero Check-in Interval disables Check-in production: no Check-in buffer is
allocated or sent, no later Check-in is scheduled, and fast polling is not
entered. This implements the ZCL disable semantics in §3.16.4.1.1 and is an
**aligned choice**, not a deviation.

### Interval changes and restart draining

For a nonzero Check-in Interval write, the hook stops the old lifecycle,
assigns the new value, and starts with `start(true)`, which schedules the next
Check-in using the new interval. A zero value does not restart Check-ins.
`end_operation()` preserves the delayed-start flag while old in-flight work
drains.

Restarting waits for outstanding buffer/binding/send operations rather than
starting a second overlapping lifecycle. This is a library lifecycle policy;
it is not per-client generation tracking and does not make the implementation
a full ZCL multi-client state machine.

### Check-in notification callback

`callback_on_check_in` is an optional notification invoked when an outgoing
Check-in is actually accepted for sending, not a callback that must run at
`handler::start()`. When the helper runs, it assigns the callback before its
delayed start, so the earlier assignment-ordering window is not present. For
annotation-driven configuration (`auto_config=true`), callback assignment and
the delayed start are both deferred until a successful `STEERING` or
`DEVICE_REBOOT` signal. The direct/manual `auto_config=false` path remains
immediate.

## 3. Response-window and multi-client policy

### Bounded response window

A response window and temporary fast-poll period start only after successful
send confirmation. A failed send does not enter fast polling. The initial
window is the shorter of 7680 ms and the converted Check-in Interval when that
Interval is nonzero and shorter. Conversion through ZBOSS beacon intervals can
introduce beacon rounding.

This is a bounded post-confirmation policy, **not an end-to-end latency
bound**: APS confirmation, retries, and response delivery are outside it.
Starting the window after confirmation, rather than at the initial send
call, is an intentional library robustness choice and differs from ZBOSS's
visible startup sequence.

Responses arriving after the window has closed are rejected. Admission is
decided when the response arrives; completion of the asynchronous binding
check does not reopen a window that has already expired.

### Intentional limited multi-client behavior

The complete intentional multi-client behavior is:

1. Responses from multiple bound clients arriving while the shared response
   window is open are accepted.
2. The handler maintains one monotonic absolute `fast_poll_deadline_ms`.
   Each accepted response requests
   `max(existing_deadline, now + requested_timeout)`.
3. A shorter request does not shorten an existing window, and a later
   `Start Fast Polling = false` does not erase another response's longer
   request.
4. The first `Start Fast Polling = false` response stops the current fast
   poll but leaves the response watchdog open for later responses. A later
   false response does not shorten an already extended window.
5. A scheduled Check-in that arrives during the response window, fast-poll
   period, or pending response processing is deferred until the longest
   requested window closes.

Allowing a long fast-poll request to extend beyond a short Check-in Interval
is an **intentional deviation**. It is not strict ZCL interval compliance.

The policy deliberately permits stale responses while the current window is
open. It does **not** implement TSN/address correlation, per-generation
state, storage of every bound address, independent per-client response
windows, or independent per-client longest-`t2` handling. No full ZCL
multi-client state machine is claimed.

### Fast Poll Timeout response value

A Check-in Response timeout of zero uses the stored `Fast Poll Timeout`
attribute and does not write the command value back to that attribute. This
is an aligned ZCL choice. Nonzero response timeouts are validated before the
requested fast-poll window is changed.

## 4. Fast Poll Stop and PIM ownership

The handler owns one fast-poll reference. It stops only that reference; a
reference owned by another client may keep the device-global PIM fast-poll
state active.

Fast Poll Stop uses the observed PIM state as its arbiter:

| Situation | Selected result |
| --- | --- |
| Fast polling was not active before the command | non-success (`ZB_ZCL_STATUS_FAIL`) |
| Fast polling remains active after the stop because another reference keeps it alive | non-success (`ZB_ZCL_STATUS_FAIL`) |
| Fast polling was active before and is inactive after the stop | success |
| The client is unbound | non-success through the binding-failure path |

The implementation does not promise to forcibly stop another client's fast
poll and does not use
`zb_zdo_pim_stop_fast_poll_extended_req()`. Strict ZCL/ZBOSS per-client
reference counting and its `NOT_STARTED`/`NOT_STOPPED`/`STOPPED` result model
are **intentional deviations/out-of-scope behavior**, not a conformance
claim.

Asynchronous binding verification uses `RET_BUSY` internally while the
command is pending. The final ZCL status is completed by the binding/command
callback; `RET_BUSY` is not intended to be the wire Default Response status.

## 5. Status and attribute-update policies

The generic `status_to_zcl_status()` mapping and the Poll Control binding
path use these choices:

- Invalid Set Long Poll Interval and Set Short Poll Interval parameters map
  to `ZB_ZCL_STATUS_INVALID_VALUE`.
- Rejected Set values are validated before assignment, so they do not update
  the corresponding cluster attribute.
- Binding failures and the selected unbound/stop failure cases produce a
  non-success `ZB_ZCL_STATUS_FAIL` result.
- `RET_NOT_IMPLEMENTED` maps to `ZB_ZCL_STATUS_UNSUP_CMD`; other unmapped
  errors use the generic failure mapping.

These status choices are intended to provide the required non-success
responses where ZCL requires them. The stop-policy reference-counting
deviation is documented separately above.

## 6. Startup, persistence, and sleepy-device configuration

ZBOSS invokes an attribute write hook before copying the new value into the
attribute storage. The Check-in Interval hook therefore assigns the incoming
value before saving it. Fast Poll Timeout persistence is deferred to a scheduled
callback so the save runs after ZBOSS's copy. This hook-timing handling is a
library integration choice; the remaining dataset ownership and retry gaps are
open PC-09 items.

`poll_ctrl_cfg_t` exposes library-specific startup controls:

- `callback_on_check_in` for an optional actual-send notification;
- `sleepy_end_device` to select sleepy-device startup handling;
- `long_poll_at_start` for the initial PIM long-poll interval; and
- `start_awake_time` for how long the temporary startup interval is used.

For a sleepy device with a nonzero awake time, when the helper runs it
intentionally uses a temporary PIM long-poll interval and later restores the
cluster's Long Poll Interval when it is not the reserved unknown value. This is
an application/power-management configuration policy, not a claim that the PIM
interval and the ZCL attribute are always identical during startup.

For non-sleepy devices, and for sleepy devices with `start_awake_time == 0`,
the helper uses the cluster's Long Poll Interval directly unless it is the
reserved unknown value. The normal quartersecond-to-millisecond conversions
at the ZCL/PIM boundary are deliberate unit handling, not deviations.

The helper also initializes Fast Poll Interval from `short_poll_interval` and
Fast Poll Timeout from `fast_poll_timeout` using the same conversion. For the
annotation-driven path, all three PIM settings are initialized only after a
successful join/rejoin signal; the sleepy temporary Long Poll interval is the
intentional exception during the awake period. The direct/manual path initializes
them immediately.

### Delayed annotation-driven PIM configuration

The original PC-11 concern was that `SKIP_STARTUP` occurs before joining, while
ZBOSS documents Long Poll configuration as something that should be done after
joining because joining resets it to the default. In this application the first
signal is `ZB_ZDO_SIGNAL_SKIP_STARTUP`: `zigbee_enable()` uses
`zboss_start_no_autostart()`, and `tpl_signal_handler()` calls `zb_ctx.init()`
before default BDB handling.

For an annotated `poll_ctrl_auto_t` member, `handler::init(ep)` performs normal
endpoint/handler initialization and registers one-shot handlers for
`ZB_BDB_SIGNAL_STEERING` and `ZB_BDB_SIGNAL_DEVICE_REBOOT`. It does not assign
the Check-in callback, start delayed Check-ins, or call the PIM setters at
`SKIP_STARTUP`. The one-shot dispatcher passes the signal status to the callback.
A failed signal leaves the handler pending; a successful signal runs the
configuration once. Unannotated members receive only normal endpoint/handler
initialization.

This is a resolved PC-11 ordering issue for the annotation-driven path, not a
claim about the direct/manual `auto_config=false` path, which remains immediate.
The ZBOSS source note proves the Long Poll reset hazard, not equivalent reset
behavior for Fast Poll Interval or Fast Poll Timeout. Host tests verify the
call sequence and status handling only; they do not establish on-device PIM
behavior.

## 7. ZCL declaration and interpretation choices

The following choices are intended to remain aligned with ZCL revision 3:

- Standard Poll Control cluster ID, revision, attribute IDs/types/defaults,
  command directions, command IDs, and payload widths are used. ZBOSS private
  state attributes are not added to the wire declaration.
- The client has no standard attributes, as required by ZCL §3.16.5.1.
- Long Poll Interval and Short Poll Interval are read-only attributes with
  the cluster-specific Set commands. This follows the attribute table and the
  more specific Set-command sections despite looser prose elsewhere in the
  ZCL document.
- The ordinary relational validation uses the inclusive relationship
  `Check-inInterval >= LongPollInterval >= ShortPollInterval`; equality is
  allowed. When Check-in Interval is zero, that upper-bound comparison is
  skipped; when Long Poll Interval is the reserved `0xffffffff` value, it is
  treated as unknown and does not impose a Check-in lower bound.
- `FastPollTimeoutMax == 0` intentionally means **no additional maximum** in
  this library. A nonzero maximum is enforced as an upper bound. This differs
  from ZBOSS's literal zero comparison, but is retained because it does not
  directly contradict ZCL; it is not a claim of ZBOSS parity.
- Attribute and command intervals remain in quarterseconds. PIM APIs that
  take milliseconds are converted at that boundary.
- Where ZBOSS and the ZCL text differ, the ZCL text is the reference. Known
  ZBOSS raw getter/write-hook quirks are not copied merely for parity.

The PC-07 validation behaviors above are intentional and covered by the M-18
regressions. Remaining open issues are listed separately below.

## 8. Known open issues — not deliberate deviations

The following are known defects, ambiguities, or robustness gaps. They must
not be inferred to be intentional merely because they appear in this design
review:

- **PC-09 persistence:** dataset ownership, retry after failures, and save
  failure reporting are incomplete.
- **PC-10 resource failures:** delayed output-buffer allocation and ordinary
  next-Check-in alarm scheduling failures are reported through `global_error()`
  without automatic recovery. The incoming Check-in Response/Fast Poll Stop
  bind-check path now copies the payload/header, repacks the existing buffer,
  and has a compile-time capacity assertion for the inspected
  single-default ZBOSS mult-buffer layout. It does not allocate another buffer.
  `zb_buf_initial_alloc()` resets the buffer metadata and centers the data, so
  the separate `zb_buf_reuse()` call is not needed. The repack result is still
  unchecked before `memcpy`, and the inspected ZBOSS failure paths call
  `zb_verify()`; explicit runtime failure handling remains open.

  There is no non-mutating public query for current free data/tail capacity in
  the inspected ZBOSS API. The new assertion instead checks the single-buffer
  payload array, `sizeof(((zb_mult_buf_t *)0)->buf)`, using a conservative bound:
  aligned header/payload data plus two aligned request/response tail margins.
  This assumes matching ZBOSS headers/library and the inspected mult-buffer
  configuration; it is not a runtime free-space query or proof for every buffer.
  Static ARM header/object inspection of the application C++ include path measured
  a 152-byte data array, a 12-byte header, 4-byte allocation alignment, a 28-byte
  parsed header, an 8-byte bind
  request, a 6-byte bind response, and a 3-byte Check-in Response payload. The
  resulting conservative bounds are 64 bytes for Check-in Response and 60 bytes
  for Fast Poll Stop; the host-stub equivalents are 76 and 72 bytes. The earlier
  exact post-repack minima were 40 bytes for reuse and 44 bytes for centered
  `zb_buf_initial_alloc()` with one 8-byte ARM bind tail (48 and 60 with the host
  request tail), or 48 and 60 if request and response tails coexist on ARM.
  These are not whole incoming-ZCL minimums. `zb_buf_get_max_size()` remains the
  runtime total-capacity query, not a remaining-free-space query. Host stubs now
  model the buffer metadata and centered repack, and a compile-fail regression
  verifies that an undersized buffer produces the intended assertion.

  Static Default Response/APS review: `ZB_ZCL_PROCESS_COMMAND_FINISH` uses the
  non-manufacturer `ZB_ZCL_SEND_DEFAULT_RESP` path with a NULL callback. Its ZCL
  data is 5 bytes (a 3-byte short frame header plus a 2-byte Default Response
  payload). The ZBOSS C target-header probe gives a 29-byte
  `zb_apsde_data_req_t`; the inspected tail allocator rounds that to 32 bytes.
  The actual data-plus-APS footprint is 37 bytes, or 40 bytes with the data
  conservatively rounded to 8. No send-status tail is allocated on this
  NULL-callback path. The response starts with `zb_buf_reuse()`, not centered
  `zb_buf_initial_alloc()`, so the centered-allocation formula does not apply.
  The 37/40-byte footprint is numerically below the reported 60/64-byte
  bind-check bounds, but that is not a general response-path proof; no separate
  response-path assertion was added. Later APS/NWK tail allocations and other
  buffer configurations are not covered.

  The application C++ and ZBOSS C probes use different configuration macros
  (their parsed-header probes report 28 and 29 bytes respectively). No ABI
  conclusion is drawn from mixing them. The response bound is conditional on
  the C-probe APS layout and must be revalidated with matching target headers.

  The response macro also discards the `zb_zcl_finish_and_send_packet()` return
  value. With a NULL callback, ZBOSS can return an error without freeing the
  buffer; `RET_CANCELLED` has path-dependent ownership as well. The Poll Control
  Default Response path does not implement the raw-send cleanup policy. Final
  APS scheduling also discards the scheduler callback's return value; whether
  that failure changes ownership is not visible in the inspected source and is
  not claimed here. No blind free or incoming-pointer check was added; this
  remains a separate runtime/design item.

  PC-10 remains open for repack/runtime send-failure handling and on-target
  validation. The response calculation above is static and does not assert
  runtime capacity.
- **Additional review notes:** optional attributes are detected using object
  size in some derived types, and Check-in Response Boolean wire values are
  not strictly validated. The adjacent button helper also needs reserved
  Long Poll value handling before conversion.

The detailed review is the authoritative list of current findings and
recommended remediation. This document intentionally does not turn those
open issues into approved ZCL deviations.

## 9. Verification limits

The host regression cases cover the selected response-window, stop-policy,
status-mapping, persistence-hook, lifecycle, and bind-check repack behavior,
including a negative compile-time buffer-capacity case. C-03/C-05 cover the
unannotated/annotated initialization paths and the endpoint concept; C-05 also
exercises delayed configuration through `SKIP_STARTUP`, a failed
`DEVICE_REBOOT`, and a successful `STEERING` signal. M-18 models callback-based
send failure through the status callback. They use ZBOSS stubs, including
controllable signal IDs/statuses, and do not establish real APS binding-table
fan-out, NVRAM dataset compatibility, PIM scheduler behavior, on-wire Default
Response statuses, or hardware timing. The buffer review is static source/linked-object inspection
plus host-stub testing. The compile-time assertion assumes matching ZBOSS
headers/library and the inspected single-default mult-buffer configuration; it
does not establish actual target buffer capacity, all tail-layout
configurations, runtime ZBOSS assertion behavior, or on-device incoming-ZCL
handling. The Default Response size and send-ownership review is also static;
the host stubs do not execute that ZBOSS path. No on-device validation is
implied by this document.
