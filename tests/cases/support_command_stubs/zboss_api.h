#ifndef ZBM_TEST_ZBOSS_API_H
#define ZBM_TEST_ZBOSS_API_H

#include <stddef.h>
#include <stdint.h>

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

#define ZB_TRUE 1
#define ZB_FALSE 0
#define ZB_BUF_INVALID 0xff
#define ZB_ASSERT(condition) ((void)(condition))
#define ZB_UNKNOWN_SHORT_ADDR 0xffff
#define ZB_ZDO_INVALID_TSN 0xff
#define ZB_ALARM_ANY_PARAM 0xff
#define ZB_ALARM_ALL_CB 0xff
#define ZB_MILLISECONDS_TO_BEACON_INTERVAL(ms) (ms)
#define ZB_QUARTERECONDS_TO_MSEC(qs) ((qs) * 250)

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
#define RET_OVERFLOW 12
#define RET_INVALID_PARAMETER_1 13
#define RET_INVALID_PARAMETER_2 14
#define RET_INVALID_PARAMETER_3 15
#define RET_INVALID_PARAMETER_4 16
#define RET_INVALID_PARAMETER_5 17
#define RET_INVALID_PARAMETER_6 18

#define ZB_ZCL_STATUS_SUCCESS 0
#define ZB_ZCL_STATUS_FAIL 1
#define ZB_ZCL_STATUS_UNSUP_CMD 0x81
#define ZB_ZCL_STATUS_INVALID_FIELD 0x85
#define ZB_ZCL_STATUS_INVALID_VALUE 0x87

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
} zb_zcl_parsed_hdr_t;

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

typedef struct zb_test_buffer_state_s
{
    zb_bufid_t id;
    void *begin;
    zb_uint_t len;
    void *param;
    int finish_calls;
    zb_uint8_t finish_status;
    zb_bufid_t finish_buf;
    void *finish_info;
    int free_calls;
} zb_test_buffer_state_t;

static zb_test_buffer_state_t zb_test_buffer_state = {};

static inline zb_uint_t zb_buf_len(zb_bufid_t buf)
{
    return buf == zb_test_buffer_state.id ? zb_test_buffer_state.len : 0;
}
static inline void *zb_buf_begin(zb_bufid_t buf)
{
    return buf == zb_test_buffer_state.id ? zb_test_buffer_state.begin : 0;
}
static inline void *zb_buf_get_tail_func(zb_bufid_t buf, zb_uint_t size)
{
    (void)size;
    return buf == zb_test_buffer_state.id ? zb_test_buffer_state.param : 0;
}
#define ZB_BUF_GET_PARAM(buf, type) ((type *)zb_buf_get_tail_func((buf), sizeof(type)))
static inline void zb_buf_free(zb_bufid_t buf)
{
    if (buf == zb_test_buffer_state.id)
        ++zb_test_buffer_state.free_calls;
}
static inline zb_bufid_t zb_buf_get_out(void) { return ZB_BUF_INVALID; }
static inline void zb_buf_reuse(zb_bufid_t buf) { (void)buf; }
static inline zb_ret_t zb_buf_get_status(zb_bufid_t buf) { (void)buf; return RET_OK; }
static inline void zb_test_process_command_finish(zb_bufid_t buf, zb_zcl_parsed_hdr_t *info, zb_uint8_t status)
{
    ++zb_test_buffer_state.finish_calls;
    zb_test_buffer_state.finish_buf = buf;
    zb_test_buffer_state.finish_info = info;
    zb_test_buffer_state.finish_status = status;
}
#define ZB_ZCL_PROCESS_COMMAND_FINISH(buf, info, status) zb_test_process_command_finish((buf), (info), (status))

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
    (void)buf; (void)fc; (void)manuf; (void)cmd; (void)tsn; return 0;
}
static inline zb_ret_t zb_zcl_finish_and_send_packet_new(zb_bufid_t buf, void *data,
    const zb_addr_u *addr, zb_uint8_t mode, zb_uint8_t dst_ep, zb_uint8_t src_ep,
    zb_uint16_t profile, zb_uint16_t cluster, zb_callback_t cb, zb_bool_t a,
    zb_bool_t b, zb_uint16_t c)
{
    (void)buf; (void)data; (void)addr; (void)mode; (void)dst_ep; (void)src_ep;
    (void)profile; (void)cluster; (void)cb; (void)a; (void)b; (void)c; return RET_OK;
}
static inline zb_ret_t zigbee_schedule_alarm(zb_callback_t cb, zb_uint8_t param, zb_time_t timeout)
{
    (void)cb; (void)param; (void)timeout; return RET_OK;
}
static inline zb_ret_t zigbee_schedule_alarm_cancel(zb_callback_t cb, zb_uint8_t param)
{
    (void)cb; (void)param; return RET_OK;
}
static inline zb_ret_t zb_nvram_write_dataset(zb_uint8_t dataset) { (void)dataset; return RET_OK; }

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
    (void)buf; (void)header; return 0;
}
static inline zb_ret_t zigbee_default_signal_handler(zb_bufid_t buf) { (void)buf; return RET_OK; }

#ifdef __cplusplus
}
#endif

#endif
