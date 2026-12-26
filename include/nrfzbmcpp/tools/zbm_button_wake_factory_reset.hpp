#ifndef ZB_META_BUTTON_WAKE_FACTORY_RESET_HPP_
#define ZB_META_BUTTON_WAKE_FACTORY_RESET_HPP_

#include "../zbm.hpp"
#include "../zcl/zbm_zcl_poll_ctrl.hpp"
#include <zephyr/kernel.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

namespace zbm
{
    namespace tools
    {
        /*
         * Usage example

         Somewhere in main.cpp:

            static void zb_button_input_cb(struct input_event *evt, void *user_data)
            {
                return zbm::tools::wake_factory_reset_hander_t<zbm::tools::wake_factory_reset_hander_cfg_t{
                    .pPollCtrl = &dev_ctx.ep1.poll_ctrl //a pointer to a poll cluster to take the long poll interval from there
                    //.defaultLongPollInterval = 5_sec_to_qs, //or alternatively set this for a constant long-poll interval
                }>::input_cb(evt, user_data);
            }
            INPUT_CALLBACK_DEFINE(DEVICE_DT_GET(DT_NODELABEL(long_presses_zb)), zb_button_input_cb, NULL);
         *
         * Having 'zb_button_input_cb' is necessary because INPUT_CALLBACK_DEFINE doesn't like namespaces, templates and the other C++ goodness
        */

        using namespace zbm::zcl::literals;
        struct wake_factory_reset_hander_cfg_t
        {
            zbm::zcl::poll_ctrl_basic_t *pPollCtrl = nullptr;
            uint32_t defaultLongPollInterval = 5_sec_to_qs;
            int ZB_WAKEUP = INPUT_KEY_A;
            int ZB_FACTORY_RESET = INPUT_KEY_X;
            zb_time_t kWakeUpLongPoll = 250;
            zb_time_t kTurboPoll = 10000;
            zb_time_t kWakeWindowDurationTicks  = ZB_MILLISECONDS_TO_BEACON_INTERVAL(10000);
        };

        template<wake_factory_reset_hander_cfg_t cfg>
        struct wake_factory_reset_hander_t
        {
            static void restore_long_poll_stop_turbo(uint8_t p)
            {
                LOG_INF("restore_long_poll_stop_turbo");
                zb_zdo_pim_turbo_poll_continuous_leave(0);
                if constexpr(cfg.pPollCtrl)
                    zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(cfg.pPollCtrl->long_poll_interval));
                else
                    zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(cfg.defaultLongPollInterval));
            }

            static void input_cb(struct input_event *evt, void *user_data)
            {
                if (evt->sync == 0 || evt->value == 0)
                    return;

                switch(evt->code)
                {
                case cfg.ZB_WAKEUP://short press
                    {
                        LOG_INF("ZB_WAKEUP pressed");
                        if (!ZB_JOINED())
                        {
                            LOG_WRN("not joined, ignoring");
                            return;
                        }

                        zigbee_schedule_callback([](uint8_t){ 
                            LOG_INF("actively polling; window duration: %d", cfg.kWakeWindowDurationTicks);
                            zigbee_schedule_alarm_cancel(restore_long_poll_stop_turbo, ZB_ALARM_ALL_CB);
                            zb_zdo_pim_set_long_poll_interval(cfg.kWakeUpLongPoll);
                            zb_zdo_pim_start_turbo_poll_continuous(cfg.kTurboPoll);
                            zigbee_schedule_alarm(restore_long_poll_stop_turbo, 0, cfg.kWakeWindowDurationTicks);
                        }, 0);
                    }
                    break;
                case cfg.ZB_FACTORY_RESET://long press
                    LOG_INF("ZB_FACTORY_RESET pressed");
                    zigbee_schedule_callback(zb_bdb_reset_via_local_action,0);
                    break;
                default:
                    break;
                }
            }
        };
    }
}

#endif
