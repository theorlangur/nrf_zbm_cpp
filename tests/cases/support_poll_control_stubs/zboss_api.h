#ifndef ZBM_TEST_ZBOSS_API_H
#define ZBM_TEST_ZBOSS_API_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ZB_PACKED_PRE
#define ZB_PACKED_STRUCT

typedef uint8_t zb_uint8_t;
typedef uint16_t zb_uint16_t;
typedef uint32_t zb_uint32_t;
typedef uint64_t zb_uint64_t;
typedef int8_t zb_int8_t;
typedef int16_t zb_int16_t;
typedef int32_t zb_int32_t;
typedef int64_t zb_int64_t;
typedef unsigned zb_uint_t;
typedef uint8_t zb_bufid_t;
typedef uint8_t zb_bool_t;
typedef uint32_t zb_time_t;
typedef uint8_t zb_ieee_addr_t[8];
typedef int zb_ret_t;
typedef void (*zb_callback_t)(zb_uint8_t);
typedef uint8_t zb_zcl_status_t;
typedef uint8_t zb_zcl_attr_access_t;

/* Host model of the default ZBOSS mult-buffer layout.  These definitions are
 * for the device-free tests; target builds use the real ZBOSS headers. */
#ifndef ZB_IO_BUF_SIZE
#define ZB_IO_BUF_SIZE 152U
#endif
#ifndef ZB_BUF_ALLOC_ALIGN
#define ZB_BUF_ALLOC_ALIGN 4U
#endif

typedef struct zb_buf_hdr_s
{
    zb_ret_t status;
    zb_uint16_t len;
    zb_uint16_t data_offset;
    zb_uint8_t tail_len;
    zb_uint8_t handle;
    zb_uint8_t flags;
    zb_uint8_t multiplicity;
} __attribute__((packed)) zb_buf_hdr_t;

typedef struct zb_mult_buf_s
{
    zb_buf_hdr_t hdr;
    zb_uint8_t buf[ZB_IO_BUF_SIZE];
} zb_mult_buf_t;

#define ZB_TRUE 1
#define ZB_FALSE 0
#define ZB_BUF_INVALID 0U
static inline void zb_test_assert(int condition);
#define ZB_ASSERT(condition) zb_test_assert((condition))
#define ZB_UNKNOWN_SHORT_ADDR 0xffff
#define ZB_ZDO_INVALID_TSN 0xff
#define ZB_ALARM_ANY_PARAM 0xff
#define ZB_ALARM_ALL_CB 0xff
#define ZB_BEACON_INTERVAL_USEC 15360U
#define ZB_MILLISECONDS_TO_BEACON_INTERVAL(ms) \
    ((zb_time_t)(((zb_uint64_t)(ms) * 1000U + (ZB_BEACON_INTERVAL_USEC - 1U)) / ZB_BEACON_INTERVAL_USEC))
#define ZB_QUARTERECONDS_TO_BEACON_INTERVAL(qs) ZB_MILLISECONDS_TO_BEACON_INTERVAL(250U * (qs))
#define ZB_TIME_BEACON_INTERVAL_TO_MSEC(t) ((zb_time_t)(((zb_uint64_t)(t) * ZB_BEACON_INTERVAL_USEC) / 1000U))
#define ZB_QUARTERECONDS_TO_MSEC(qs) ((qs) * 250)
#define ZB_BZERO(ptr, size) memset((ptr), 0, (size))

#define RET_OK 0
#define RET_ERROR 1
#define RET_ALREADY_EXISTS 2
#define RET_NO_MEMORY 3
#define RET_INVALID_PARAMETER 4
#define RET_CANCELLED 5
#define RET_ILLEGAL_REQUEST 6
#define RET_TIMEOUT 7
#define RET_NOT_IMPLEMENTED 8
#define RET_BUSY 9
#define RET_NO_RESOURCES 10
#define RET_NOT_FOUND 11
#ifndef RET_INVALID_PARAMETER_1
#define RET_INVALID_PARAMETER_1 12
#endif
#ifndef RET_INVALID_PARAMETER_2
#define RET_INVALID_PARAMETER_2 13
#endif
#ifndef RET_INVALID_PARAMETER_3
#define RET_INVALID_PARAMETER_3 15
#endif
#ifndef RET_INVALID_PARAMETER_4
#define RET_INVALID_PARAMETER_4 16
#endif
#ifndef RET_INVALID_PARAMETER_5
#define RET_INVALID_PARAMETER_5 17
#endif
#ifndef RET_INVALID_PARAMETER_6
#define RET_INVALID_PARAMETER_6 18
#endif
#define RET_OVERFLOW 14

#define ZB_ZCL_STATUS_SUCCESS 0
#define ZB_ZCL_STATUS_FAIL 1
#define ZB_ZCL_STATUS_UNSUP_CMD 0x81
#define ZB_ZCL_STATUS_INVALID_FIELD 0x85
#define ZB_ZCL_STATUS_INVALID_VALUE 0x87
#define ZB_ZCL_STATUS_ACTION_DENIED 0x7f

#define ZB_ZCL_ATTR_TYPE_NULL 0x00
#define ZB_ZCL_ATTR_TYPE_8BIT 0x08
#define ZB_ZCL_ATTR_TYPE_16BIT 0x09
#define ZB_ZCL_ATTR_TYPE_24BIT 0x0a
#define ZB_ZCL_ATTR_TYPE_32BIT 0x0b
#define ZB_ZCL_ATTR_TYPE_40BIT 0x0c
#define ZB_ZCL_ATTR_TYPE_48BIT 0x0d
#define ZB_ZCL_ATTR_TYPE_56BIT 0x0e
#define ZB_ZCL_ATTR_TYPE_64BIT 0x0f
#define ZB_ZCL_ATTR_TYPE_BOOL 0x10
#define ZB_ZCL_ATTR_TYPE_8BITMAP 0x18
#define ZB_ZCL_ATTR_TYPE_16BITMAP 0x19
#define ZB_ZCL_ATTR_TYPE_24BITMAP 0x1a
#define ZB_ZCL_ATTR_TYPE_32BITMAP 0x1b
#define ZB_ZCL_ATTR_TYPE_40BITMAP 0x1c
#define ZB_ZCL_ATTR_TYPE_48BITMAP 0x1d
#define ZB_ZCL_ATTR_TYPE_56BITMAP 0x1e
#define ZB_ZCL_ATTR_TYPE_64BITMAP 0x1f
#define ZB_ZCL_ATTR_TYPE_U8 0x20
#define ZB_ZCL_ATTR_TYPE_U16 0x21
#define ZB_ZCL_ATTR_TYPE_U24 0x22
#define ZB_ZCL_ATTR_TYPE_U32 0x23
#define ZB_ZCL_ATTR_TYPE_U40 0x24
#define ZB_ZCL_ATTR_TYPE_U48 0x25
#define ZB_ZCL_ATTR_TYPE_U56 0x26
#define ZB_ZCL_ATTR_TYPE_U64 0x27
#define ZB_ZCL_ATTR_TYPE_S8 0x28
#define ZB_ZCL_ATTR_TYPE_S16 0x29
#define ZB_ZCL_ATTR_TYPE_S24 0x2a
#define ZB_ZCL_ATTR_TYPE_S32 0x2b
#define ZB_ZCL_ATTR_TYPE_S40 0x2c
#define ZB_ZCL_ATTR_TYPE_S48 0x2d
#define ZB_ZCL_ATTR_TYPE_S56 0x2e
#define ZB_ZCL_ATTR_TYPE_S64 0x2f
#define ZB_ZCL_ATTR_TYPE_8BIT_ENUM 0x30
#define ZB_ZCL_ATTR_TYPE_16BIT_ENUM 0x31
#define ZB_ZCL_ATTR_TYPE_SEMI 0x38
#define ZB_ZCL_ATTR_TYPE_SINGLE 0x39
#define ZB_ZCL_ATTR_TYPE_DOUBLE 0x3a
#define ZB_ZCL_ATTR_TYPE_OCTET_STRING 0x41
#define ZB_ZCL_ATTR_TYPE_CHAR_STRING 0x42
#define ZB_ZCL_ATTR_TYPE_LONG_OCTET_STRING 0x43
#define ZB_ZCL_ATTR_TYPE_LONG_CHAR_STRING 0x44
#define ZB_ZCL_ATTR_TYPE_ARRAY 0x48
#define ZB_ZCL_ATTR_TYPE_STRUCTURE 0x4c
#define ZB_ZCL_ATTR_TYPE_SET 0x50
#define ZB_ZCL_ATTR_TYPE_BAG 0x51
#define ZB_ZCL_ATTR_TYPE_TIME_OF_DAY 0x52
#define ZB_ZCL_ATTR_TYPE_DATE 0x53
#define ZB_ZCL_ATTR_TYPE_UTC_TIME 0x54
#define ZB_ZCL_ATTR_TYPE_CLUSTER_ID 0x55
#define ZB_ZCL_ATTR_TYPE_ATTRIBUTE_ID 0x56
#define ZB_ZCL_ATTR_TYPE_BACNET_OID 0x57
#define ZB_ZCL_ATTR_TYPE_IEEE_ADDR 0x58
#define ZB_ZCL_ATTR_TYPE_128_BIT_KEY 0x59
#define ZB_ZCL_ATTR_TYPE_CUSTOM_32ARRAY 0x5a
#define ZB_ZCL_ATTR_TYPE_INVALID 0xff

#define ZB_APS_ADDR_MODE_DST_ADDR_ENDP_NOT_PRESENT 0
#define ZB_APS_ADDR_MODE_16_GROUP_ENDP_NOT_PRESENT 1
#define ZB_APS_ADDR_MODE_16_ENDP_PRESENT 2
#define ZB_APS_ADDR_MODE_64_ENDP_PRESENT 3
#define ZB_APS_ADDR_MODE_BIND_TBL_ID 4
#define ZB_ZCL_FRAME_DIRECTION_TO_SRV 0
#define ZB_ZCL_FRAME_DIRECTION_TO_CLI 1
#define ZB_ZCL_ADDR_TYPE_SHORT 0
#define ZB_ZCL_ADDR_TYPE_IEEE_GPD 1
#define ZB_ZCL_ADDR_TYPE_SRC_ID_GPD 2
#define ZB_ZCL_ADDR_TYPE_IEEE 3

#define ZB_AF_HA_PROFILE_ID 0x0104
#define ZB_ZCL_MANUF_CODE_INVALID 0xffff
#define ZB_ZCL_NON_MANUFACTURER_SPECIFIC 0xffff
#define ZB_ZCL_NULL_ID 0xffff
#define ZB_ZCL_ATTR_GLOBAL_CLUSTER_REVISION_ID 0xfffd
#define ZB_ZCL_CLUSTER_REVISION_DEFAULT 1
#define ZB_ZCL_GENERAL_GET_CMD_LISTS_PARAM 0xff
#define ZB_ZCL_CMD_READ_ATTRIB 0x00
#define ZB_ZCL_CMD_READ_ATTRIB_RESP 0x01
#define ZB_NVRAM_APP_DATA1 1
#define ZB_NVRAM_APP_DATA2 2
#define ZB_NVRAM_APP_DATA3 3
#define ZB_NVRAM_APP_DATA4 4
#define ZB_ZCL_SET_ATTR_VALUE_CB_ID 0

#define ZB_ZCL_CLUSTER_ID_ON_OFF 0x0006
#define ZB_ZCL_ON_OFF_CLUSTER_REVISION_DEFAULT 2
#define ZB_ZCL_ATTR_ON_OFF_ON_OFF_ID 0x0000
#define ZB_ZCL_ATTR_ON_OFF_GLOBAL_SCENE_CONTROL 0x4000
#define ZB_ZCL_ATTR_ON_OFF_ON_TIME 0x4001
#define ZB_ZCL_ATTR_ON_OFF_OFF_WAIT_TIME 0x4002
#define ZB_ZCL_ATTR_ON_OFF_START_UP_ON_OFF 0x4003
#define ZB_ZCL_CMD_ON_OFF_OFF_ID 0x00
#define ZB_ZCL_CMD_ON_OFF_ON_ID 0x01
#define ZB_ZCL_CMD_ON_OFF_TOGGLE_ID 0x02
#define ZB_ZCL_CMD_ON_OFF_OFF_WITH_EFFECT_ID 0x40
#define ZB_ZCL_CMD_ON_OFF_ON_WITH_RECALL_GLOBAL_SCENE_ID 0x41
#define ZB_ZCL_CMD_ON_OFF_ON_WITH_TIMED_OFF_ID 0x42

#define ZB_ZDO_SIGNAL_DEFAULT_START 0
#define ZB_DEBUG_SIGNAL_TCLK_READY 100
#define ZB_ZDO_SIGNAL_SKIP_STARTUP 1
#define ZB_BDB_SIGNAL_DEVICE_REBOOT 6
#define ZB_BDB_SIGNAL_STEERING 10
#define ZB_ZDO_SIGNAL_DEVICE_ANNCE 1
#define ZB_ZDO_SIGNAL_LEAVE 2
#define ZB_NWK_SIGNAL_DEVICE_ASSOCIATED 3
#define ZB_ZDO_SIGNAL_LEAVE_INDICATION 4
#define ZB_COMMON_SIGNAL_CAN_SLEEP 5
#define ZB_ZDO_SIGNAL_DEVICE_AUTHORIZED 6
#define ZB_ZDO_SIGNAL_DEVICE_UPDATE 7
#define ZB_NLME_STATUS_INDICATION 8
#define ZB_NWK_SIGNAL_PERMIT_JOIN_STATUS 9
#define ZB_ZDO_SIGNAL_DEVICE_INTERVIEW_FINISHED 10
#define ZB_ZDO_DEVICE_UNAVAILABLE 11

/* Poll-control cluster constants used by the public header and implementation. */
#define ZB_ZCL_CLUSTER_ID_POLL_CONTROL 0x0020
#define ZB_ZCL_POLL_CONTROL_CLUSTER_REVISION_DEFAULT 3
#define ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID 0x0000
#define ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_INTERVAL_ID 0x0001
#define ZB_ZCL_ATTR_POLL_CONTROL_SHORT_POLL_INTERVAL_ID 0x0002
#define ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_TIMEOUT_ID 0x0003
#define ZB_ZCL_ATTR_POLL_CONTROL_ADDR_DATA_ID 0xeffe
#define ZB_ZCL_ATTR_POLL_CONTROL_MIN_CHECKIN_INTERVAL_ID 0x0004
#define ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_MIN_INTERVAL_ID 0x0005
#define ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_MAX_TIMEOUT_ID 0x0006
#define ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_ID 0x00
#define ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID 0x00
#define ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID 0x01
#define ZB_ZCL_CMD_POLL_CONTROL_SET_LONG_POLL_INTERVAL_ID 0x02
#define ZB_ZCL_CMD_POLL_CONTROL_SET_SHORT_POLL_INTERVAL_ID 0x03
#define ZB_ZCL_POLL_CTRL_INVALID_ADDR 0xffff
#define ZB_ZCL_POLL_INVALID_EP 0xff
#define ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE 0x0000
#define ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_MAX_VALUE 0x6e0000
#define ZB_ZCL_POLL_CONTROL_FAST_POLL_TIMEOUT_MIN_VALUE 1
#define ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MAX_VALUE 0x6e0000
#define ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MIN_VALUE 0x04
#define ZB_ZCL_POLL_CONTROL_LONG_POLL_MIN_INTERVAL_DEFAULT_VALUE ((zb_uint32_t)0)
#define ZB_ZCL_POLL_CONTROL_SHORT_POLL_INTERVAL_MIN_VALUE 0x01
#define ZB_ZCL_POLL_CONTROL_SHORT_POLL_INTERVAL_MAX_VALUE 0xffff
#define ZB_NVRAM_HA_POLL_CONTROL_DATA 5
#define ZB_ZCL_BROADCAST_ENDPOINT 0xff

static inline void zb_test_poll_control_server_role_init(void) {}
#define ZB_ZCL_CLUSTER_ID_POLL_CONTROL_SERVER_ROLE_INIT zb_test_poll_control_server_role_init

typedef struct zb_zcl_attr_s
{
    zb_uint16_t id;
    zb_uint8_t type;
    zb_uint8_t access;
    zb_uint16_t manuf_code;
    void *data_p;
} zb_zcl_attr_t;

typedef void (*zb_zcl_cluster_init_t)(void);
typedef zb_bool_t (*zb_zcl_cluster_handler_t)(zb_uint8_t);
typedef zb_ret_t (*zb_zcl_cluster_check_value_t)(zb_uint16_t, zb_uint8_t, zb_uint8_t *);
typedef void (*zb_zcl_cluster_write_attr_hook_t)(zb_uint8_t, zb_uint16_t, zb_uint8_t *, zb_uint16_t);

typedef struct zb_zcl_cluster_desc_s
{
    zb_uint16_t cluster_id;
    zb_uint16_t attr_count;
    zb_zcl_attr_t *attr_desc_list;
    zb_uint8_t role_mask;
    zb_uint16_t manuf_code;
    zb_zcl_cluster_init_t cluster_init;
} zb_zcl_cluster_desc_t;

typedef struct zb_zcl_reporting_info_s { int unused; } zb_zcl_reporting_info_t;
typedef struct zb_zcl_cvc_alarm_variables_s { int unused; } zb_zcl_cvc_alarm_variables_t;

typedef struct zb_af_simple_desc_1_1_s
{
    zb_uint8_t endpoint;
    zb_uint16_t app_profile_id;
    zb_uint16_t app_device_id;
    zb_uint8_t app_device_version;
    zb_uint8_t reserved;
    zb_uint8_t app_input_cluster_count;
    zb_uint8_t app_output_cluster_count;
    zb_uint16_t app_cluster_list[2];
} zb_af_simple_desc_1_1_t;

typedef zb_uint8_t (*zb_device_handler_t)(zb_uint8_t);
typedef struct zb_af_endpoint_desc_s
{
    zb_uint8_t ep_id;
    zb_uint16_t profile_id;
    zb_device_handler_t device_handler;
    zb_callback_t identify_handler;
    zb_uint8_t reserved_size;
    void *reserved_ptr;
    zb_uint8_t cluster_count;
    zb_zcl_cluster_desc_t *cluster_desc_list;
    zb_af_simple_desc_1_1_t *simple_desc;
    zb_uint8_t rep_info_count;
    zb_zcl_reporting_info_t *reporting_info;
    zb_uint8_t cvc_alarm_count;
    zb_zcl_cvc_alarm_variables_t *cvc_alarm_info;
} zb_af_endpoint_desc_t;

typedef struct zb_af_device_ctx_s
{
    zb_uint8_t ep_count;
    zb_af_endpoint_desc_t **ep_desc_list;
} zb_af_device_ctx_t;

typedef union zb_addr_u_t
{
    zb_uint16_t addr_short;
    zb_ieee_addr_t addr_long;
} zb_addr_u;

typedef struct zb_zcl_addr_s
{
    zb_uint8_t addr_type;
    union
    {
        zb_uint16_t short_addr;
        zb_uint32_t src_id;
        zb_ieee_addr_t ieee_addr;
    } u;
} zb_zcl_addr_t;

typedef struct zb_zcl_parsed_hdr_s
{
    union
    {
        struct
        {
            zb_zcl_addr_t source;
            zb_uint16_t dst_addr;
            zb_uint8_t src_endpoint;
            zb_uint8_t dst_endpoint;
            zb_uint8_t fc;
        } common_data;
    } addr_data;
    zb_uint16_t cluster_id;
    zb_uint16_t profile_id;
    zb_uint8_t cmd_id;
    zb_uint8_t cmd_direction;
    zb_uint8_t seq_number;
    zb_bool_t is_common_command;
    zb_bool_t disable_default_response;
    zb_bool_t is_manuf_specific;
    zb_uint16_t manuf_specific;
} __attribute__((packed)) zb_zcl_parsed_hdr_t;

typedef struct zb_zcl_set_attr_value_param_s
{
    zb_uint16_t cluster_id;
    zb_uint16_t attr_id;
    union
    {
        zb_uint8_t data8;
        zb_uint16_t data16;
        zb_uint32_t data32;
        zb_ieee_addr_t data_ieee;
        struct { zb_uint8_t size; zb_uint8_t *p_data; } data_variable;
    } values;
} zb_zcl_set_attr_value_param_t;

typedef enum zb_zcl_device_callback_id_e
{
    ZB_ZCL_SET_ATTR_VALUE_CALLBACK = 0
} zb_zcl_device_callback_id_t;

typedef struct zb_zcl_device_cmd_generic_param_s
{
    const zb_zcl_parsed_hdr_t *in_cmd_info;
    const void *in;
    void *out;
} zb_zcl_device_cmd_generic_param_t;

typedef struct zb_zcl_device_callback_param_s
{
    zb_zcl_device_callback_id_t device_cb_id;
    zb_uint8_t endpoint;
    zb_zcl_attr_access_t attr_type;
    zb_ret_t status;
    union
    {
        zb_zcl_set_attr_value_param_t set_attr_value_param;
        zb_zcl_device_cmd_generic_param_t gnr;
    } cb_param;
} zb_zcl_device_callback_param_t;

typedef struct zb_zcl_command_send_status_s { zb_ret_t status; } zb_zcl_command_send_status_t;
typedef struct zb_discover_cmd_list_s
{
    zb_uint8_t received_cnt;
    zb_uint8_t *received;
    zb_uint8_t generated_cnt;
    zb_uint8_t *generated;
} zb_discover_cmd_list_t;

typedef struct zb_zcl_globals_s
{
    zb_discover_cmd_list_t *zb_zcl_cluster_cmd_list;
} zb_zcl_globals_t;

static inline zb_zcl_globals_t *zb_zcl_get_ctx(void)
{
    static zb_zcl_globals_t ctx;
    return &ctx;
}
#define ZCL_CTX() (*zb_zcl_get_ctx())

typedef struct zb_zcl_poll_control_srv_cfg_data_s
{
    zb_uint16_t addr;
    zb_uint8_t ep;
    zb_uint8_t reserved1;
    zb_uint8_t reserved2;
} zb_zcl_poll_control_srv_cfg_data_t;

typedef struct zb_aps_check_binding_resp_s { zb_bool_t exists; } zb_aps_check_binding_resp_t;
typedef struct zb_aps_check_binding_req_s
{
    zb_uint8_t src_endpoint;
    zb_uint16_t cluster_id;
    zb_callback_t response_cb;
} zb_aps_check_binding_req_t;

/* Signal parameter types used by zbm_signals.hpp. */
typedef struct { int unused; } zb_zdo_signal_device_annce_params_t;
typedef struct { int unused; } zb_zdo_signal_leave_params_t;
typedef struct { int unused; } zb_nwk_signal_device_associated_params_t;
typedef struct { int unused; } zb_zdo_signal_leave_indication_params_t;
typedef struct { int unused; } zb_zdo_signal_can_sleep_params_t;
typedef struct { int unused; } zb_zdo_signal_device_authorized_params_t;
typedef struct { int unused; } zb_zdo_signal_device_update_params_t;
typedef struct { int unused; } zb_nwk_command_status_t;
typedef struct { int unused; } zb_zdo_signal_device_ready_for_interview_params_t;
typedef struct { int unused; } zb_zdo_device_unavailable_params_t;
typedef struct { int unused; } zb_zdo_app_signal_hdr_t;

typedef void (*zb_nvram_read_app_data_t)(zb_uint8_t, zb_uint32_t, zb_uint16_t);
typedef zb_ret_t (*zb_nvram_write_app_data_t)(zb_uint8_t, zb_uint32_t);
typedef zb_uint16_t (*zb_nvram_get_app_data_size_t)(void);
typedef void (*zb_callback2_t)(zb_uint8_t param, zb_uint16_t cb_param);

#define ZB_TEST_MAX_ALARMS 8

typedef struct zb_test_alarm_s
{
    zb_callback_t callback;
    zb_uint8_t param;
    zb_bool_t active;
    zb_time_t timeout_bi;
    int64_t deadline_us;
} zb_test_alarm_t;

/* One inline state object is shared by the test and the real implementation TU. */
typedef struct zb_test_state_s
{
    unsigned cancel_calls;
    zb_ret_t cancel_results[4];
    zb_uint8_t cancel_params[4];
    zb_callback_t cancel_callbacks[4];
    zb_uint8_t cancel_input_params[4];
    void *cancel_param_ptrs[4];

    unsigned free_count;
    zb_bufid_t freed[64];
    zb_bufid_t next_out_buf;
    zb_bufid_t buffer_id;
    void *buffer_begin;
    zb_uint_t buffer_len;
    void *buffer_param;
    void *buffer_allocation_begin;
    zb_uint_t buffer_capacity;
    zb_uint_t buffer_data_offset;

    zb_callback2_t delayed_callback_ext;
    zb_uint16_t delayed_callback_ext_param;
    zb_uint_t delayed_callback_ext_max_size;

    unsigned set_fast_poll_timeout_calls;
    zb_time_t fast_poll_timeout_ms;
    unsigned set_fast_poll_interval_calls;
    zb_time_t fast_poll_interval_ms;
    unsigned start_fast_poll_calls;
    zb_uint8_t start_fast_poll_param;
    unsigned stop_fast_poll_calls;
    unsigned pim_calls;
    unsigned pim_fast_poll_refcount;
    unsigned pim_stop_without_start_calls;
    zb_bool_t pim_in_fast_poll;
    unsigned set_long_poll_interval_calls;
    zb_time_t long_poll_interval_ms;
    unsigned turbo_leave_calls;
    unsigned turbo_start_calls;
    zb_time_t turbo_interval_ms;
    unsigned zigbee_cancel_calls;
    unsigned schedule_alarm_calls;
    unsigned get_alarm_calls;
    zb_ret_t get_alarm_result;
    zb_time_t get_alarm_timeout;
    zb_ret_t schedule_callback_result;
    unsigned schedule_callback_calls;
    zb_callback_t scheduled_callback;
    zb_uint8_t scheduled_param;
    zb_callback_t delayed_callback;
    zb_callback_t send_status_callback;
    zb_bufid_t send_status_param;
    zb_ret_t send_result;
    zb_bool_t defer_binding_response;
    zb_callback_t binding_callback;
    zb_bufid_t binding_param;
    zb_bool_t binding_exists;
    unsigned binding_request_calls;
    zb_aps_check_binding_req_t binding_request;
    unsigned finish_calls;
    zb_bufid_t finish_buf;
    zb_uint8_t finish_status;
    zb_zcl_parsed_hdr_t finish_header;
    unsigned nvram_write_calls;
    zb_ret_t nvram_write_result;
    int64_t uptime_ms;
    zb_test_alarm_t alarms[ZB_TEST_MAX_ALARMS];
    zb_ret_t schedule_alarm_result;
    zb_bool_t get_alarm_override;
    zb_bool_t cancel_override[4];
    zb_callback_t last_scheduled_callback;
    zb_uint8_t last_scheduled_param;
    zb_time_t last_scheduled_timeout_bi;
    zb_callback_t last_canceled_callback;
    zb_uint8_t last_canceled_param;
    unsigned assertion_failures;

    unsigned app_signal;
    zb_ret_t app_signal_status;
    unsigned default_signal_calls;
} zb_test_state_t;

#ifdef __cplusplus
#define ZBM_TEST_INLINE inline
#else
#define ZBM_TEST_INLINE static
#endif
ZBM_TEST_INLINE zb_test_state_t zb_test_state = {};

static inline int64_t k_uptime_get(void)
{
    return zb_test_state.uptime_ms;
}

static inline int64_t zb_test_now_us(void)
{
    return zb_test_state.uptime_ms * 1000;
}

static inline zb_test_alarm_t *zb_test_find_alarm(zb_callback_t callback, zb_uint8_t param)
{
    for (unsigned i = 0; i < ZB_TEST_MAX_ALARMS; ++i)
    {
        zb_test_alarm_t *alarm = &zb_test_state.alarms[i];
        if (alarm->active && alarm->callback == callback &&
            (param == ZB_ALARM_ANY_PARAM || alarm->param == param))
            return alarm;
    }
    return 0;
}

static inline zb_ret_t zb_test_cancel_alarm(zb_callback_t callback, zb_uint8_t param)
{
    zb_test_alarm_t *alarm = zb_test_find_alarm(callback, param);
    if (!alarm)
        return RET_NOT_FOUND;
    alarm->active = ZB_FALSE;
    return RET_OK;
}

static inline void zb_test_advance_time(int64_t milliseconds)
{
    zb_test_state.uptime_ms += milliseconds;
}

static inline void zb_test_fire_due_alarms(void)
{
    // Run one due callback at a time. A callback may cancel another due alarm
    // or schedule a new one, so re-scan the table after every callback.
    for (unsigned pass = 0; pass < ZB_TEST_MAX_ALARMS; ++pass)
    {
        zb_test_alarm_t due = {0, 0, 0, 0, 0};
        zb_bool_t found = ZB_FALSE;
        for (unsigned i = 0; i < ZB_TEST_MAX_ALARMS; ++i)
        {
            if (zb_test_state.alarms[i].active &&
                zb_test_state.alarms[i].deadline_us <= zb_test_now_us())
            {
                due = zb_test_state.alarms[i];
                zb_test_state.alarms[i].active = ZB_FALSE;
                found = ZB_TRUE;
                break;
            }
        }
        if (!found)
            break;
        if (due.callback)
            due.callback(due.param);
    }
}

static inline void zb_test_assert(int condition)
{
    if (!condition)
        ++zb_test_state.assertion_failures;
}

static inline zb_uint_t zb_buf_len(zb_bufid_t buf)
{
    return buf == zb_test_state.buffer_id ? zb_test_state.buffer_len : 0;
}
static inline void *zb_buf_begin(zb_bufid_t buf)
{
    return buf == zb_test_state.buffer_id ? zb_test_state.buffer_begin : 0;
}
static inline void *zb_buf_get_tail_func(zb_bufid_t buf, zb_uint_t size)
{
    (void)size;
    return buf == zb_test_state.buffer_id ? zb_test_state.buffer_param : 0;
}
static inline void *zb_buf_alloc_left(zb_bufid_t buf, zb_uint_t size)
{
    if (buf != zb_test_state.buffer_id || !zb_test_state.buffer_begin ||
        !zb_test_state.buffer_allocation_begin || zb_test_state.buffer_len > zb_test_state.buffer_capacity ||
        size > zb_test_state.buffer_capacity - zb_test_state.buffer_len)
        return 0;

    if (zb_test_state.buffer_data_offset < size)
    {
        memmove((uint8_t *)zb_test_state.buffer_allocation_begin + size,
                (uint8_t *)zb_test_state.buffer_allocation_begin + zb_test_state.buffer_data_offset,
                zb_test_state.buffer_len);
        zb_test_state.buffer_data_offset = 0;
    }
    else
    {
        zb_test_state.buffer_data_offset -= size;
    }

    zb_test_state.buffer_begin = (uint8_t *)zb_test_state.buffer_allocation_begin + zb_test_state.buffer_data_offset;
    zb_test_state.buffer_len += size;
    return zb_test_state.buffer_begin;
}
#define ZB_BUF_GET_PARAM(buf, type) ((type *)zb_buf_get_tail_func((buf), sizeof(type)))
static inline void zb_buf_free(zb_bufid_t buf)
{
    if (zb_test_state.free_count < sizeof(zb_test_state.freed) / sizeof(zb_test_state.freed[0]))
        zb_test_state.freed[zb_test_state.free_count] = buf;
    ++zb_test_state.free_count;
}
static inline zb_bufid_t zb_buf_get_out(void)
{
    if (zb_test_state.next_out_buf >= 0xfe)
        return ZB_BUF_INVALID;
    return ++zb_test_state.next_out_buf;
}
static inline zb_ret_t zb_buf_get_out_delayed(zb_callback_t cb)
{
    const auto buf = zb_buf_get_out();
    if (buf == ZB_BUF_INVALID)
        return RET_NO_MEMORY;

    zb_test_state.delayed_callback = cb;
    return RET_OK;
}
static inline zb_ret_t zb_buf_get_out_delayed_ext(zb_callback2_t cb, zb_uint16_t arg, zb_uint_t max_size)
{
    zb_test_state.delayed_callback_ext = cb;
    zb_test_state.delayed_callback_ext_param = arg;
    zb_test_state.delayed_callback_ext_max_size = max_size;
    return RET_OK;
}
static inline void *zb_buf_reuse(zb_bufid_t buf)
{
    if (buf != zb_test_state.buffer_id || !zb_test_state.buffer_allocation_begin)
        return 0;
    zb_test_state.buffer_len = 0;
    zb_test_state.buffer_data_offset = 0;
    zb_test_state.buffer_begin = zb_test_state.buffer_allocation_begin;
    return zb_test_state.buffer_begin;
}
static inline void *zb_buf_initial_alloc(zb_bufid_t buf, zb_uint_t size)
{
    if (buf != zb_test_state.buffer_id || !zb_test_state.buffer_allocation_begin ||
        size > zb_test_state.buffer_capacity)
        return 0;

    /* The fixtures are aligned to at least ZB_BUF_ALLOC_ALIGN.  Model the
     * centered data area and its metadata; the separate tail fixture remains
     * available to the binding request/response stubs. */
    zb_uint_t offset = (zb_test_state.buffer_capacity - size) / 2;
    offset &= ~(ZB_BUF_ALLOC_ALIGN - 1);
    zb_test_state.buffer_len = size;
    zb_test_state.buffer_data_offset = offset;
    zb_test_state.buffer_begin = (uint8_t *)zb_test_state.buffer_allocation_begin + offset;
    return zb_test_state.buffer_begin;
}
static inline zb_ret_t zb_buf_get_status(zb_bufid_t buf) { (void)buf; return zb_test_state.app_signal_status; }

static inline void zb_test_process_command_finish(zb_bufid_t buf, zb_zcl_parsed_hdr_t *info, zb_uint8_t status)
{
    ++zb_test_state.finish_calls;
    zb_test_state.finish_buf = buf;
    zb_test_state.finish_status = status;
    if (info)
        zb_test_state.finish_header = *info;
}
#define ZB_ZCL_PROCESS_COMMAND_FINISH(buf, info, status) zb_test_process_command_finish((buf), (info), (status))

static inline zb_ret_t zb_schedule_alarm_cancel(zb_callback_t cb, zb_uint8_t param, zb_uint8_t *param_ptr)
{
    unsigned index = zb_test_state.cancel_calls++;
    zb_test_state.last_canceled_callback = cb;
    zb_test_state.last_canceled_param = param;
    if (index < 4)
    {
        zb_test_state.cancel_callbacks[index] = cb;
        zb_test_state.cancel_input_params[index] = param;
        zb_test_state.cancel_param_ptrs[index] = param_ptr;
    }

    const zb_bool_t overridden = index < 4 &&
        (zb_test_state.cancel_override[index] ||
         zb_test_state.cancel_results[index] != RET_OK ||
         zb_test_state.cancel_params[index] != 0);
    if (overridden)
    {
        if (param_ptr)
            *param_ptr = index < 4 ? zb_test_state.cancel_params[index] : 0;
        return index < 4 ? zb_test_state.cancel_results[index] : RET_NOT_FOUND;
    }

    zb_test_alarm_t *alarm = zb_test_find_alarm(cb, param);
    if (!alarm)
    {
        if (param_ptr)
            *param_ptr = 0;
        return RET_NOT_FOUND;
    }
    if (param_ptr)
        *param_ptr = alarm->param;
    alarm->active = ZB_FALSE;
    return RET_OK;
}

static inline zb_ret_t zigbee_schedule_alarm(zb_callback_t cb, zb_uint8_t param, zb_time_t timeout)
{
    ++zb_test_state.schedule_alarm_calls;
    zb_test_state.last_scheduled_callback = cb;
    zb_test_state.last_scheduled_param = param;
    zb_test_state.last_scheduled_timeout_bi = timeout;
    if (zb_test_state.schedule_alarm_result != RET_OK)
        return zb_test_state.schedule_alarm_result;

    zb_test_alarm_t *alarm = 0;
    for (unsigned i = 0; i < ZB_TEST_MAX_ALARMS; ++i)
    {
        if (zb_test_state.alarms[i].active &&
            zb_test_state.alarms[i].callback == cb &&
            zb_test_state.alarms[i].param == param)
        {
            alarm = &zb_test_state.alarms[i];
            break;
        }
        if (!alarm && !zb_test_state.alarms[i].active)
            alarm = &zb_test_state.alarms[i];
    }
    if (!alarm)
        return RET_OVERFLOW;

    alarm->callback = cb;
    alarm->param = param;
    alarm->active = ZB_TRUE;
    alarm->timeout_bi = timeout;
    alarm->deadline_us = zb_test_now_us() + (int64_t)timeout * ZB_BEACON_INTERVAL_USEC;
    return RET_OK;
}
static inline zb_ret_t zigbee_schedule_alarm_cancel(zb_callback_t cb, zb_uint8_t param)
{
    ++zb_test_state.zigbee_cancel_calls;
    zb_test_state.last_canceled_callback = cb;
    zb_test_state.last_canceled_param = param;
    return zb_test_cancel_alarm(cb, param);
}
static inline zb_ret_t zb_schedule_get_alarm_time(zb_callback_t cb, zb_uint8_t param, zb_time_t *timeout_bi)
{
    ++zb_test_state.get_alarm_calls;
    if (zb_test_state.get_alarm_override ||
        zb_test_state.get_alarm_result != RET_OK ||
        zb_test_state.get_alarm_timeout != 0)
    {
        if (timeout_bi)
            *timeout_bi = zb_test_state.get_alarm_timeout;
        return zb_test_state.get_alarm_result;
    }

    zb_test_alarm_t *alarm = zb_test_find_alarm(cb, param);
    if (!alarm)
    {
        if (timeout_bi)
            *timeout_bi = 0;
        return RET_NOT_FOUND;
    }
    if (timeout_bi)
    {
        // ZBOSS reports the registered alarm, not a separately computed
        // wall-clock deadline. A due alarm remains registered until the
        // scheduler dispatches it.
        const int64_t remaining_us = alarm->deadline_us - zb_test_now_us();
        *timeout_bi = remaining_us > 0
            ? (zb_time_t)((remaining_us + ZB_BEACON_INTERVAL_USEC - 1) /
                          ZB_BEACON_INTERVAL_USEC)
            : 0;
    }
    return RET_OK;
}
#define ZB_SCHEDULE_APP_ALARM(cb, param, timeout) zigbee_schedule_alarm((cb), (param), (timeout))
#define ZB_SCHEDULE_APP_ALARM_CANCEL(cb, param) zigbee_schedule_alarm_cancel((cb), (param))
#define ZB_SCHEDULE_GET_ALARM_TIME(cb, param, timeout_bi) zb_schedule_get_alarm_time((cb), (param), (timeout_bi))

static inline zb_ret_t zb_nvram_write_dataset(zb_uint8_t dataset)
{
    (void)dataset;
    ++zb_test_state.nvram_write_calls;
    return zb_test_state.nvram_write_result;
}

static inline zb_ret_t zb_zcl_add_cluster_handlers(zb_uint16_t id, zb_uint8_t role,
    zb_zcl_cluster_check_value_t checker, zb_zcl_cluster_write_attr_hook_t hook,
    zb_zcl_cluster_handler_t handler)
{
    (void)id; (void)role; (void)checker; (void)hook; (void)handler; return RET_OK;
}
static inline zb_zcl_status_t zb_zcl_set_attr_val(zb_uint8_t ep, zb_uint16_t cluster,
    zb_uint8_t role, zb_uint16_t attr, zb_uint8_t *value, zb_bool_t checked)
{
    (void)ep; (void)cluster; (void)role; (void)attr; (void)value; (void)checked;
    return ZB_ZCL_STATUS_SUCCESS;
}
static inline zb_uint_t zb_zcl_get_attribute_size(zb_uint8_t type, zb_uint8_t *value)
{
    (void)value; return type == ZB_ZCL_ATTR_TYPE_U16 ? 2 : 1;
}
static inline zb_uint8_t *zb_zcl_start_command_header(zb_bufid_t buf, zb_uint8_t fc,
    zb_uint16_t manuf, zb_uint8_t cmd, zb_uint8_t *tsn)
{
    (void)buf; (void)fc; (void)manuf; (void)cmd; (void)tsn;
    static zb_uint8_t header[8];
    return header;
}
static inline zb_ret_t zb_zcl_finish_and_send_packet_new(zb_bufid_t buf, void *data,
    const zb_addr_u *addr, zb_uint8_t mode, zb_uint8_t dst_ep, zb_uint8_t src_ep,
    zb_uint16_t profile, zb_uint16_t cluster, zb_callback_t cb, zb_bool_t a,
    zb_bool_t b, zb_uint16_t c)
{
    (void)data; (void)addr; (void)mode; (void)dst_ep; (void)src_ep;
    (void)profile; (void)cluster; (void)a; (void)b; (void)c;
    /* With a callback, ZBOSS reports submission failures through the
     * status-abort callback and returns RET_OK. */
    if (cb != nullptr)
    {
        zb_test_state.send_status_callback = cb;
        zb_test_state.send_status_param = buf;
        return RET_OK;
    }
    return zb_test_state.send_result;
}

static inline void zb_zdo_check_binding_request(zb_bufid_t buf)
{
    zb_aps_check_binding_req_t *request = (zb_aps_check_binding_req_t *)zb_buf_get_tail_func(buf, sizeof(zb_aps_check_binding_req_t));
    if (!request || !request->response_cb)
        return;
    ++zb_test_state.binding_request_calls;
    zb_test_state.binding_request = *request;
    if (zb_test_state.defer_binding_response)
    {
        zb_test_state.binding_callback = request->response_cb;
        zb_test_state.binding_param = buf;
        return;
    }
    zb_callback_t response_cb = request->response_cb;
    zb_aps_check_binding_resp_t *response = (zb_aps_check_binding_resp_t *)zb_buf_get_tail_func(buf, sizeof(zb_aps_check_binding_resp_t));
    response->exists = zb_test_state.binding_exists;
    response_cb(buf);
}
static inline void zb_zcl_poll_control_start(zb_bufid_t buf, zb_uint8_t ep) { (void)buf; (void)ep; }
static inline void zb_zcl_poll_controll_register_cb(zb_callback_t cb) { (void)cb; }
static inline void zb_zdo_pim_set_fast_poll_timeout(zb_time_t timeout)
{
    ++zb_test_state.pim_calls;
    ++zb_test_state.set_fast_poll_timeout_calls;
    zb_test_state.fast_poll_timeout_ms = timeout;
}
static inline void zb_zdo_pim_set_fast_poll_interval(zb_time_t timeout)
{
    ++zb_test_state.pim_calls;
    ++zb_test_state.set_fast_poll_interval_calls;
    zb_test_state.fast_poll_interval_ms = timeout;
}
static inline void zb_zdo_pim_start_fast_poll(zb_uint8_t param)
{
    ++zb_test_state.pim_calls;
    ++zb_test_state.start_fast_poll_calls;
    zb_test_state.start_fast_poll_param = param;
    ++zb_test_state.pim_fast_poll_refcount;
    zb_test_state.pim_in_fast_poll = ZB_TRUE;
}
static inline void zb_zdo_pim_stop_fast_poll(zb_uint8_t param)
{
    (void)param;
    ++zb_test_state.pim_calls;
    ++zb_test_state.stop_fast_poll_calls;
    if (zb_test_state.pim_fast_poll_refcount)
        --zb_test_state.pim_fast_poll_refcount;
    else
        ++zb_test_state.pim_stop_without_start_calls;
    zb_test_state.pim_in_fast_poll = zb_test_state.pim_fast_poll_refcount != 0;
}
static inline zb_bool_t zb_zdo_pim_in_fast_poll(void)
{
    ++zb_test_state.pim_calls;
    zb_test_state.pim_in_fast_poll = zb_test_state.pim_fast_poll_refcount != 0;
    return zb_test_state.pim_in_fast_poll;
}
static inline void zb_zdo_pim_set_long_poll_interval(zb_time_t timeout)
{
    ++zb_test_state.pim_calls;
    ++zb_test_state.set_long_poll_interval_calls;
    zb_test_state.long_poll_interval_ms = timeout;
}
static inline void zb_zdo_pim_turbo_poll_continuous_leave(zb_uint8_t param)
{
    (void)param;
    ++zb_test_state.pim_calls;
    ++zb_test_state.turbo_leave_calls;
}
static inline void zb_zdo_pim_start_turbo_poll_continuous(zb_time_t timeout)
{
    ++zb_test_state.pim_calls;
    ++zb_test_state.turbo_start_calls;
    zb_test_state.turbo_interval_ms = timeout;
}

static inline zb_ret_t zigbee_schedule_callback(zb_callback_t cb, zb_uint8_t param)
{
    ++zb_test_state.schedule_callback_calls;
    if (zb_test_state.schedule_callback_result == RET_OK)
    {
        zb_test_state.scheduled_callback = cb;
        zb_test_state.scheduled_param = param;
    }
    return zb_test_state.schedule_callback_result;
}
#define ZB_SCHEDULE_APP_CALLBACK(cb, param) zigbee_schedule_callback((cb), (param))
static inline void zb_bdb_reset_via_local_action(zb_uint8_t param) { (void)param; }
#define ZB_JOINED() ZB_TRUE

#define ZBM_STUB_NVRAM_REGISTER(dataset) \
    static inline void zb_nvram_register_app##dataset##_read_cb(zb_nvram_read_app_data_t cb) { (void)cb; } \
    static inline void zb_nvram_register_app##dataset##_write_cb(zb_nvram_write_app_data_t wcb, zb_nvram_get_app_data_size_t gcb) { (void)wcb; (void)gcb; }
ZBM_STUB_NVRAM_REGISTER(1)
ZBM_STUB_NVRAM_REGISTER(2)
ZBM_STUB_NVRAM_REGISTER(3)
ZBM_STUB_NVRAM_REGISTER(4)

static inline zb_ret_t zb_address_ieee_by_short(zb_uint16_t short_addr, zb_ieee_addr_t ieee)
{
    (void)short_addr; (void)ieee; return RET_ERROR;
}
static inline zb_uint16_t zb_address_short_by_ieee(const zb_ieee_addr_t ieee)
{
    (void)ieee; return ZB_UNKNOWN_SHORT_ADDR;
}
static inline unsigned zb_get_app_signal(zb_bufid_t buf, zb_zdo_app_signal_hdr_t **header)
{
    (void)buf;
    static zb_zdo_app_signal_hdr_t signal_header;
    if (header)
        *header = &signal_header;
    return zb_test_state.app_signal;
}
static inline zb_ret_t zigbee_default_signal_handler(zb_bufid_t buf)
{
    (void)buf;
    ++zb_test_state.default_signal_calls;
    return RET_OK;
}

#ifdef __cplusplus
}
#endif

#endif
