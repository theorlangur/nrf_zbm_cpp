# ZBOSS add-on patches

This document describes the NCS ZigBee Add-on changes used by `nrf_zbm_cpp`.
The patches are in [`zboss_patches/`](zboss_patches/) and are based on the
vanilla ZBOSS **v1.4.1** tag (`a3e7d50f5988a670c12353e27e73ce7996dcd912`).
They represent the tracked source differences between that tag and the
`custom_1.4.1` branch at commit `f0e8523`.

## Scope

The patch set contains only source files, public/private headers, and the
de-LTO shell scripts. It does **not** contain library binaries or binary
patches. In particular, these files under
`lib/zboss/lib/cortex-m33/hard-float/` are intentionally excluded:

- `libzboss.a` and `libzboss.ed.a`
- `libzboss.a.no_lto` and `libzboss.ed.a.no_lto`
- `libzboss.a.orig.with_lto` and `libzboss.ed.a.orig.with_lto`
- `libzboss.ed.a.trace`

The pre-existing untracked notes `TASK_1_4_1.md` and
`docs/zboss-buffer-ownership-v1.4.1.md` in `ncs-zigbee.git` are not tracked
source changes and are not included in these patches.

## Patches

Apply the patches in numeric order.

| Patch | Files changed | Purpose |
| --- | --- | --- |
| `0001-expose-zdo-and-thread-api.patch` | `lib/zboss/include/zboss_api_zdo.h`, `subsys/osif/zb_nrf_platform.c`, `subsys/osif/zb_nrf_platform.h` | Expose the fast-poll ZDO functions and the Zigbee thread ID needed by the wrapper. |
| `0002-add-de-lto-support.patch` | `lib/zboss/include/osif/libzboss_config.h`, `lib/zboss/include/osif/libzboss_config.ed.h`, `lib/zboss/lib/cortex-m33/hard-float/de-lto.sh`, `lib/zboss/lib/cortex-m33/hard-float/de-lto.ed.sh` | Disable stack LTO in both regular and ED configurations and add the regular/ED de-LTO scripts. |
| `0003-disable-legacy-poll-control.patch` | `lib/zboss/include/zcl/zb_zcl_poll_control.h`, `lib/zboss/src/zcl/zcl_common.c`, `lib/zboss/src/zcl/zcl_nvram.c`, `lib/zboss/src/zcl/zcl_poll_control_commands.c` | Add a runtime switch for ZBOSS's legacy Poll Control server behavior. |

## Change details

### 1. ZDO and platform API exposure

`zboss_api_zdo.h` now publicly declares:

- `zb_zdo_pim_set_fast_poll_interval()`
- `zb_zdo_pim_set_fast_poll_timeout()`
- `zb_zdo_pim_start_fast_poll()`
- `zb_zdo_fast_poll_leave()`
- `zb_zdo_pim_stop_fast_poll()`
- `zb_zdo_pim_in_fast_poll()`

`zb_nrf_platform.c` and `zb_nrf_platform.h` add `zigbee_thread_id()`, which
returns the ZBOSS thread ID (`zboss_tid`).

### 2. De-LTO support

`libzboss_config.h` and `libzboss_config.ed.h` comment out
`CONFIG_ZBOSS_STACK_LTO` so both the regular and ED libraries can be linked
with the GCC 16 toolchain used by this project.

The two new scripts process the archives in
`lib/zboss/lib/cortex-m33/hard-float/`:

```sh
./de-lto.sh libzboss.a
./de-lto.ed.sh libzboss.ed.a
```

They produce `libzboss.a.no_lto` and `libzboss.ed.a.no_lto`, respectively.
The scripts source `~/ncs/toolchains/fbf7391cab/env.sh`; adjust that path if
the toolchain is installed elsewhere. They use the ARM Zephyr GCC `lto1`,
assembler, and archiver and target Cortex-M33 hard-float objects. The scripts
do not create the `.orig.with_lto` or `.trace` artifacts; those binary files
are not part of this source patch set.

### 3. Runtime Poll Control legacy disable

The Poll Control API adds `g_zb_zcl_poll_control_legacy_enabled`, which
defaults to `ZB_TRUE`, and `zb_zcl_poll_control_set_legacy_enabled()`.

When legacy behavior is disabled:

- `zb_zcl_init_periodic_activities()` does not call
  `zb_zcl_poll_control_start()` and releases the periodic-activity buffer.
- HA NVRAM reading does not restore the legacy Poll Control address fields.
- HA NVRAM writing leaves `poll_ctrl_ep` and `poll_ctrl_short_addr` zeroed.
- The `ZB_NVRAM_HA_POLL_CONTROL_DATA` read/write callbacks remain unchanged,
  so the custom Poll Control persistence continues to work.

Call the setter before device-context registration:

```cpp
zb_zcl_poll_control_set_legacy_enabled(ZB_FALSE);
ZB_AF_REGISTER_DEVICE_CTX(zb_ctx.device_context());
```

The default remains enabled for other ZBOSS users. If legacy behavior is
re-enabled after disabled-mode HA writes, the two HA fields must be restored
to ZBOSS's invalid sentinels (`0xff` for the endpoint and `0xffff` for the
short address).

## Applying the patches

Use a clean checkout or worktree of `ncs-zigbee.git` at `v1.4.1`. From that
repository, run:

```sh
git apply --check /path/to/nrf_zbm_cpp/zboss_patches/0001-expose-zdo-and-thread-api.patch
git apply /path/to/nrf_zbm_cpp/zboss_patches/0001-expose-zdo-and-thread-api.patch
git apply --check /path/to/nrf_zbm_cpp/zboss_patches/0002-add-de-lto-support.patch
git apply /path/to/nrf_zbm_cpp/zboss_patches/0002-add-de-lto-support.patch
git apply --check /path/to/nrf_zbm_cpp/zboss_patches/0003-disable-legacy-poll-control.patch
git apply /path/to/nrf_zbm_cpp/zboss_patches/0003-disable-legacy-poll-control.patch
```

Do not apply them again to a checkout that already contains these changes.

## Verification

The patches were checked against a clean temporary `v1.4.1` worktree. All
three `git apply --check` operations passed, and the combined result matched
the tracked `v1.4.1..HEAD` source diff exactly. No binary artifacts were
included.
