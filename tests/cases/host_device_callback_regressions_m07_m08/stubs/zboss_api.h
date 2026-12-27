#ifndef ZBOSS_API_H_STUB
#define ZBOSS_API_H_STUB

#include <stddef.h>
#include <stdint.h>

typedef uint8_t zb_uint8_t;
typedef uint16_t zb_uint16_t;
typedef uint32_t zb_uint32_t;
typedef uint64_t zb_uint64_t;
typedef int8_t zb_int8_t;
typedef int16_t zb_int16_t;
typedef int32_t zb_int32_t;
typedef int64_t zb_int64_t;
typedef unsigned int zb_uint_t;
typedef uint8_t zb_bufid_t;
typedef int zb_ret_t;

#define RET_OK 0
#define RET_ERROR 1
#define RET_NOT_FOUND 11
#define RET_OVERFLOW 12
#define ZB_BUF_INVALID 0xff
#define ZB_ASSERT(condition) ((void)(condition))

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
#define ZB_ZCL_ADDR_TYPE_SRC_ID_GPD 1
#define ZB_ZCL_ADDR_TYPE_IEEE 2
#define ZB_ZCL_ADDR_TYPE_IEEE_GPD 3
#define ZB_ZCL_NULL_ID 0
#define ZB_ZCL_NON_MANUFACTURER_SPECIFIC 0
#define ZB_ZCL_MANUF_CODE_INVALID 0
#define ZB_AF_HA_PROFILE_ID 0

typedef struct
{
    int addr_type;
    union
    {
        uint16_t short_addr;
        uint32_t src_id;
        uint8_t ieee_addr[8];
    } u;
} zb_zcl_addr_t;

typedef struct
{
    int unused;
} zb_zcl_parsed_hdr_t;

typedef struct
{
    uint16_t id;
    uint8_t type;
    uint8_t access;
    uint16_t manuf_code;
    void *data_p;
} zb_zcl_attr_t;

enum zb_zcl_device_callback_id_e
{
    ZB_ZCL_SET_ATTR_VALUE_CB_ID = 0,
    ZB_ZCL_TEST_CALLBACK_ID_9 = 9,
    ZB_ZCL_TEST_CALLBACK_ID_10 = 10,
    ZB_ZCL_TEST_CALLBACK_ID_11 = 11,
    ZB_ZCL_TEST_CALLBACK_ID_12 = 12,
    ZB_ZCL_TEST_CALLBACK_ID_13 = 13,
    ZB_ZCL_TEST_CALLBACK_ID_14 = 14,
    ZB_ZCL_TEST_CALLBACK_ID_15 = 15
};

typedef struct
{
    uint16_t attr_id;
    uint16_t cluster_id;
    union
    {
        struct
        {
            void *p_data;
        } data_variable;
    } values;
} zb_zcl_set_attr_value_param_t;

typedef struct
{
    enum zb_zcl_device_callback_id_e device_cb_id;
    uint8_t endpoint;
    zb_ret_t status;
    union
    {
        zb_zcl_set_attr_value_param_t set_attr_value_param;
    } cb_param;
} zb_zcl_device_callback_param_t;

extern void *zb_test_buffer_param;

static inline zb_uint_t zb_buf_len(zb_bufid_t bufid)
{
    (void)bufid;
    return 0;
}

static inline void *zb_buf_begin(zb_bufid_t bufid)
{
    (void)bufid;
    return NULL;
}

static inline void *zb_buf_get_tail_func(zb_bufid_t bufid, zb_uint_t size)
{
    (void)size;
    return bufid == 1 ? zb_test_buffer_param : NULL;
}

static inline void zb_buf_free(zb_bufid_t bufid)
{
    (void)bufid;
}

static inline void zb_buf_reuse(zb_bufid_t bufid)
{
    (void)bufid;
}

static inline zb_bufid_t zb_buf_get_out(void)
{
    return ZB_BUF_INVALID;
}

#endif
