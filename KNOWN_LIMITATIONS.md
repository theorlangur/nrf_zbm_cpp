# Known Limitations

## M-14: Temperature measurement non-value defaults

- **Status:** Intentional for now.
- **Affected code:** The signed measuring templates in `include/nrfzbmcpp/zcl/zbm_zcl_measuring_cluster_template.hpp`, including the `temp_basic_t`, `temp_t`, and `temp_ext_t` aliases in `zbm_zcl_temperature.hpp`.
- **Current behavior:** `measured_value`, `min_measured_value`, and `max_measured_value` are not initialized to `ZB_ZCL_NON_VALUE_INT16` (`0x8000`). `measured_value{}` value-initializes to `0`; the min/max members have no explicit default member initializer.
- **ZBOSS/ZCL expectation:** `zb_zcl_temp_measurement.h` defines the defaults for all three attributes as `ZB_ZCL_NON_VALUE_INT16` (lines 117–124).
- **Impact:** A default-initialized temperature cluster can therefore report `0`, or indeterminate min/max values when default initialization is used, instead of the standard non-value sentinel. Applications that require the sentinel must initialize these attributes explicitly.
- **Scope:** This limitation does not affect the M-14 wire-type corrections: Relative Humidity uses `U16`, CO2 uses `SINGLE` (`float`), and Temperature `Tolerance` uses `U16`. No `ZB_ZCL_NON_VALUE_INT16` default has been introduced intentionally.
- **Follow-up:** Revisit the defaults if ZBOSS-compatible non-value initialization is required; this entry preserves the limitation after M-14 is closed.
