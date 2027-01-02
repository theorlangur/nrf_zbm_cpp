#ifndef ZBM_ZCL_POLL_CTRL_HPP_
#define ZBM_ZCL_POLL_CTRL_HPP_

#include "zbm_zcl_poll_ctrl_types.hpp"
#include "zbm_zcl_poll_ctrl_impl.hpp"

namespace zbm
{
    namespace zcl
    {
        namespace literals
        {
            constexpr uint32_t operator""_sec_to_qs(unsigned long long v) { return v * 4; }
            constexpr uint32_t operator""_min_to_qs(unsigned long long v) { return v * 4 * 60; }
            constexpr uint32_t operator""_h_to_qs(unsigned long long v) { return v * 4 * 60 * 60; }
        }

        constexpr uint32_t qs_to_s(uint32_t v) { return v / 4; }

        using namespace literals;

        /**********************************************************************/
        /* Cluster definitions                                                */
        /**********************************************************************/

        static constexpr uint16_t kZB_ZCL_CLUSTER_ID_POLL_CTRL = 0x0020;
        struct 
            [[=cluster_a{.id = kZB_ZCL_CLUSTER_ID_POLL_CTRL, .rev = ZB_ZCL_POLL_CONTROL_CLUSTER_REVISION_DEFAULT}]]
            poll_ctrl_basic_t
        {
            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID, .a = access_t::RW}]]
            uint32_t check_in_interval = 1_h_to_qs;//1h
                                                   //
            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_INTERVAL_ID}]]
            uint32_t long_poll_interval = 5_sec_to_qs;//5sec

            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_SHORT_POLL_INTERVAL_ID}]]
            uint16_t short_poll_interval = 2;//2quater-sec

            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_TIMEOUT_ID, .a = access_t::RW}]]
            uint16_t fast_poll_timeout = 10_sec_to_qs;//10sec

            [[=cmd_out_a{{.id = ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_ID}}]]
            [[no_unique_address]]cmd_out_t<void()> check_in;
        };

        struct poll_ctrl_basic_manual_t: poll_ctrl_basic_t
        {
            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID}]]
            cmd_handling_result_t(*on_check_in_response)(bool start_fast_poll, uint16_t fast_poll_timeout) = {};

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID}]]
            cmd_handling_result_t(*on_fast_poll_stop)() = {};

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_SET_LONG_POLL_INTERVAL_ID}]]
            cmd_handling_result_t(*on_set_long_poll)(uint32_t new_long_poll) = {};

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_SET_SHORT_POLL_INTERVAL_ID}]]
            cmd_handling_result_t(*on_set_short_poll)(uint16_t new_short_poll) = {};
        };

        struct 
            [[=cluster_a{.id = kZB_ZCL_CLUSTER_ID_POLL_CTRL, .rev = ZB_ZCL_POLL_CONTROL_CLUSTER_REVISION_DEFAULT, .handler=^^poll_ctrl_impl::handler, .unique = true}]]
            poll_ctrl_basic_auto_t: poll_ctrl_basic_t
        {
            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID}]]
            cmd_handling_result_t(*on_check_in_response)(cmd_raw_t raw) = &poll_ctrl_impl::handler::on_check_in_response;

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID}]]
            cmd_handling_result_t(*on_fast_poll_stop)(cmd_raw_t raw) = &poll_ctrl_impl::handler::on_fast_poll_stop;

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_SET_LONG_POLL_INTERVAL_ID}]]
            cmd_handling_result_t(*on_set_long_poll)(uint32_t new_long_poll) = &poll_ctrl_impl::handler::on_set_long_poll;

            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_SET_SHORT_POLL_INTERVAL_ID}]]
            cmd_handling_result_t(*on_set_short_poll)(uint16_t new_short_poll) = &poll_ctrl_impl::handler::on_set_short_poll;
        };

        template<class Base>
        struct poll_ctrl_tpl_t: Base
        {
            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_MIN_CHECKIN_INTERVAL_ID}]]
            uint32_t check_in_interval_min = 0;

            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_MIN_INTERVAL_ID}]]
            uint32_t long_poll_interval_min = 0;

            [[=attribute_a{.id = ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_MAX_TIMEOUT_ID}]]
            uint16_t fast_poll_timeout_max = 0;
        };


        using poll_ctrl_auto_t = poll_ctrl_tpl_t<poll_ctrl_basic_auto_t>;
        using poll_ctrl_manual_t = poll_ctrl_tpl_t<poll_ctrl_basic_manual_t>;

        struct 
            [[=cluster_a{.id = kZB_ZCL_CLUSTER_ID_POLL_CTRL, .rev = ZB_ZCL_POLL_CONTROL_CLUSTER_REVISION_DEFAULT, .role=role_t::Client}]]
            poll_ctrl_client_t
        {
            [[=cmd_in_a{ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_ID}]]
            cmd_handling_result_t(*on_check_in)() = {};

            [[=cmd_out_a{{.id = ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID}}]]
            [[no_unique_address]]cmd_out_t<void(bool start_fast_poll, uint16_t fast_poll_timeout)> check_in_response;

            [[=cmd_out_a{{.id = ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID}}]]
            [[no_unique_address]]cmd_out_t<void()> fast_poll_stop;

            [[=cmd_out_a{{.id = ZB_ZCL_CMD_POLL_CONTROL_SET_LONG_POLL_INTERVAL_ID}}]]
            [[no_unique_address]]cmd_out_t<void(uint32_t new_long_poll)> set_long_poll;

            [[=cmd_out_a{{.id = ZB_ZCL_CMD_POLL_CONTROL_SET_SHORT_POLL_INTERVAL_ID}}]]
            [[no_unique_address]]cmd_out_t<void(uint16_t new_short_poll)> set_short_poll;
        };

        /**********************************************************************/
        /* Cluster configuration helpers                                      */
        /**********************************************************************/
        inline static constexpr uint32_t kLongPollUndefined = 0xffffffff;

        template<poll_ctrl_cfg_t cfg, is_ep_front EpCtxT, bool auto_config>
        void configure_poll_control(EpCtxT &ep_ctx)
        {
            const auto &c = ep_ctx.template cluster<poll_ctrl_basic_auto_t>();
            auto &h = ep_ctx.template handler<poll_ctrl_basic_auto_t>();

            static auto configPIM = [](const poll_ctrl_basic_auto_t &c, auto &h)
            {
                h.callback_on_check_in = cfg.callback_on_check_in;
                h.start(true);//starting delayed

                if constexpr (cfg.sleepy_end_device)
                {
                    if constexpr (cfg.start_awake_time)
                    {
                        static alarm_ext_16_t g_EnterLowPowerLongPollMode;
                        //we start with 2-sec long poll for the first 30 seconds
                        zb_zdo_pim_set_long_poll_interval(cfg.long_poll_at_start);
                        g_EnterLowPowerLongPollMode.Setup([&c]{
                                if (c.long_poll_interval != kLongPollUndefined)
                                {
                                    zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(c.long_poll_interval));
                                }
                            }, cfg.start_awake_time);
                    }else
                    {
                        if (c.long_poll_interval != kLongPollUndefined)
                        {
                            zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(c.long_poll_interval));
                        }
                    }
                }
                else if (c.long_poll_interval != kLongPollUndefined)
                {
                    zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(c.long_poll_interval));
                }

                zb_zdo_pim_set_fast_poll_interval(ZB_QUARTERECONDS_TO_MSEC(c.short_poll_interval));
                zb_zdo_pim_set_fast_poll_timeout(ZB_QUARTERECONDS_TO_MSEC(c.fast_poll_timeout));
            };

            if constexpr (auto_config)
            {
                static one_shot_signal_handler_t g_DelayedPIMConfigSteering{ZB_BDB_SIGNAL_STEERING, {}};
                static one_shot_signal_handler_t g_DelayedPIMConfigReboot{ZB_BDB_SIGNAL_DEVICE_REBOOT, {}};
                g_DelayedPIMConfigSteering.handler = [&](zb_bufid_t, zb_ret_t status){
                    if (status == RET_OK)
                    {
                        g_DelayedPIMConfigReboot.RemoveFromList();
                        configPIM(c, h);
                    }
                    else
                        g_OneShotSignalHandlers += g_DelayedPIMConfigSteering;//re-add
                };
                g_DelayedPIMConfigReboot.handler = [&](zb_bufid_t, zb_ret_t status){
                    if (status == RET_OK)
                    {
                        g_DelayedPIMConfigSteering.RemoveFromList();
                        configPIM(c, h);
                    }
                    else
                        g_OneShotSignalHandlers += g_DelayedPIMConfigReboot;//re-add
                };

                g_OneShotSignalHandlers += g_DelayedPIMConfigSteering;
                g_OneShotSignalHandlers += g_DelayedPIMConfigReboot;
            }else
                configPIM(c, h);
        }
    }
}
#endif
