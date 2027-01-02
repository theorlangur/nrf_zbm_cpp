#ifndef ZBM_TEST_ZEPHYR_DRIVERS_ADC_H
#define ZBM_TEST_ZEPHYR_DRIVERS_ADC_H

#include <zboss_api.h>
#include <stddef.h>
#include <stdint.h>

struct device
{
    const char *name;
};

struct adc_dt_spec
{
    const struct device *dev;
};

struct adc_sequence
{
    void *buffer;
    size_t buffer_size;
};

namespace test_zephyr
{
    inline int sequence_init_result = RET_OK;
    inline int read_result = RET_OK;
    inline int convert_result = RET_OK;
    inline int setup_result = RET_OK;
    inline int ready_result = 1;
    inline uint16_t raw_value = 0;
    inline int32_t converted_value = 0;
    inline int conversion_calls = 0;
}

inline bool adc_is_ready_dt(const adc_dt_spec *)
{
    return test_zephyr::ready_result != 0;
}

inline int adc_channel_setup_dt(const adc_dt_spec *)
{
    return test_zephyr::setup_result;
}

inline int adc_sequence_init_dt(const adc_dt_spec *, adc_sequence *)
{
    return test_zephyr::sequence_init_result;
}

inline int adc_read_dt(const adc_dt_spec *, const adc_sequence *sequence)
{
    if (test_zephyr::read_result == RET_OK)
        *static_cast<uint16_t *>(sequence->buffer) = test_zephyr::raw_value;
    return test_zephyr::read_result;
}

inline int adc_raw_to_millivolts_dt(const adc_dt_spec *, int32_t *value)
{
    ++test_zephyr::conversion_calls;
    if (test_zephyr::convert_result == RET_OK)
        *value = test_zephyr::converted_value;
    return test_zephyr::convert_result;
}

#endif
