#ifndef ZBM_TEST_ZB_ZCL_POLL_CONTROL_H
#define ZBM_TEST_ZB_ZCL_POLL_CONTROL_H

#include <zboss_api.h>

#define ZB_ZCL_POLL_CONTROL_FAST_POLL_MAX_TIMEOUT_DEFAULT_VALUE ((zb_uint16_t)0)

/* Host equivalent of the packed ZBOSS Check-In Response payload. */
typedef struct zb_zcl_poll_control_check_in_res_s
{
    zb_uint8_t is_start;
    zb_uint16_t timeout;
} __attribute__((packed)) zb_zcl_poll_control_check_in_res_t;

#endif
