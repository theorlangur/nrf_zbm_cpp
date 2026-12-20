#ifndef ZBM_ZCL_TIME_HPP_
#define ZBM_ZCL_TIME_HPP_

#include "../zbm.hpp"

namespace zbm
{
    namespace zcl
    {
        struct time_status_t
        {
            static constexpr type_t type_id() { return type_t::Map8; }

            zb_uint8_t master          : 1 = 0;
            zb_uint8_t synchronized    : 1 = 0;
            zb_uint8_t master_zone_dst : 1 = 0;
            zb_uint8_t superseding     : 1 = 0;
            zb_uint8_t reserved        : 4 = 0;
        };

        struct
            [[=cluster_a{
                .id = ZB_ZCL_CLUSTER_ID_TIME,
                .rev = ZB_ZCL_TIME_CLUSTER_REVISION_DEFAULT,
                .pre_init = ZB_ZCL_CLUSTER_ID_TIME_SERVER_ROLE_INIT
            }]]
            time_server_min_t
        {
            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_TIME_ID,
                .a = access_t::RW,
                .type = type_t::UTCTime
            }]]
            zb_uint32_t time{ZB_ZCL_TIME_TIME_DEFAULT_VALUE};

            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_TIME_STATUS_ID,
                .a = access_t::RW
            }]]
            time_status_t time_status{};
        };

        struct time_server_zone_dst_t: time_server_min_t
        {
            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_TIME_ZONE_ID,
                .a = access_t::RW
            }]]
            zb_int32_t time_zone{ZB_ZCL_TIME_TIME_ZONE_DEFAULT_VALUE};

            // The three DST attributes must be implemented together (ZCL 3.12.2.2.4).
            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_DST_START_ID,
                .a = access_t::RW
            }]]
            zb_uint32_t dst_start{ZB_ZCL_TIME_DST_START_DEFAULT_VALUE};

            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_DST_END_ID,
                .a = access_t::RW
            }]]
            zb_uint32_t dst_end{ZB_ZCL_TIME_DST_END_DEFAULT_VALUE};

            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_DST_SHIFT_ID,
                .a = access_t::RW
            }]]
            zb_int32_t dst_shift{ZB_ZCL_TIME_DST_SHIFT_DEFAULT_VALUE};
        };

        struct time_server_local_t: time_server_zone_dst_t
        {
            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_STANDARD_TIME_ID,
                .a = access_t::Read
            }]]
            zb_uint32_t standard_time{ZB_ZCL_TIME_STANDARD_TIME_DEFAULT_VALUE};

            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_LOCAL_TIME_ID,
                .a = access_t::Read
            }]]
            zb_uint32_t local_time{ZB_ZCL_TIME_LOCAL_TIME_DEFAULT_VALUE};
        };

        struct time_server_full_t: time_server_local_t
        {
            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_LAST_SET_TIME_ID,
                .a = access_t::Read,
                .type = type_t::UTCTime
            }]]
            zb_uint32_t last_set_time{ZB_ZCL_TIME_LAST_SET_TIME_DEFAULT_VALUE};

            [[=attribute_a{
                .id = ZB_ZCL_ATTR_TIME_VALID_UNTIL_TIME_ID,
                .a = access_t::RW,
                .type = type_t::UTCTime
            }]]
            zb_uint32_t valid_until_time{ZB_ZCL_TIME_VALID_UNTIL_TIME_DEFAULT_VALUE};
        };

        // The Time client has no cluster-specific attributes or commands.
        struct
            [[=cluster_a{
                .id = ZB_ZCL_CLUSTER_ID_TIME,
                .rev = ZB_ZCL_TIME_CLUSTER_REVISION_DEFAULT,
                .role = role_t::Client,
                .pre_init = ZB_ZCL_CLUSTER_ID_TIME_CLIENT_ROLE_INIT
            }]]
            time_client_t
        {
        };
    }
}

#endif
