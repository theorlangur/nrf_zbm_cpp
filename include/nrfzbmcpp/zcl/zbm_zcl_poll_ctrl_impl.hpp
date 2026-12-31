#ifndef ZBM_ZCL_POLL_CTRL_IMPL_HPP_
#define ZBM_ZCL_POLL_CTRL_IMPL_HPP_

#include "../zbm.hpp"
#include "zbm_zcl_poll_ctrl_types.hpp"

namespace zbm
{
    namespace zcl
    {
        struct poll_ctrl_basic_auto_t;

        namespace poll_ctrl_impl{
            enum class in_flight_type_t
            {
                check_in,
                check_in_sent,
                check_bind
            };
            struct handler
            {
                poll_ctrl_basic_auto_t &cluster;
                zb_callback_t callback_on_check_in{};
                int64_t fast_poll_start_timestamp = 0;
                int64_t fast_poll_deadline_ms = 0;
                unsigned last_fast_poll_duration_ms = 0;
                uint8_t type_size;
                uint8_t ep = 0;
                uint8_t in_flight_check_in = 0;
                uint8_t in_flight_bind_check = 0;
                uint8_t in_flight_check_in_sent = 0;
                struct{
                    uint8_t active                        : 1 = false;
                    uint8_t pending_start                 : 1 = false;
                    uint8_t pending_start_delayed         : 1 = false;
                    uint8_t at_least_one_response_received: 1 = false;
                    uint8_t active_response_window        : 1 = false;
                    uint8_t pending_check_in              : 1 = false;
                    uint8_t fast_poll_active              : 1 = false;
                };
                uint8_t pending_response_process = 0;

                template<class T> requires std::is_base_of_v<poll_ctrl_basic_auto_t, T>
                constexpr handler(T &c): cluster(c), type_size(sizeof(T))
                {
                    static_assert(sizeof(T) <= 255, "Unexpectedly big size of the poll control cluster type");
                }

                void init(uint8_t ep);

                template<is_ep_front EP>
                void init(EP &ep)
                {
                    init(ep.kEP);

                    //poll cluster auto-configuration logic if there's a poll_ctrl_cfg_t annotation
                    constexpr auto cluster_mem = ep.template cluster_member_reflection<poll_ctrl_basic_auto_t>();
                    constexpr auto poll_cfg_annotations = std::define_static_array(std::meta::annotations_of_with_type(cluster_mem, ^^zbm::zcl::poll_ctrl_cfg_t));
                    if constexpr (!poll_cfg_annotations.empty())
                        configure_poll_control<std::meta::extract<zbm::zcl::poll_ctrl_cfg_t>(poll_cfg_annotations[0]), EP, true>(ep);
                }

                void start(bool delayed = false);
                void stop();

                static void hook_check_in_interval(uint8_t ep, uint32_t new_val);
                static void hook_fast_poll_timeout(uint8_t ep, uint16_t new_val);

                static  zb_ret_t validate_check_in_interval(const zb_uint8_t *value);
                static  zb_ret_t validate_fast_poll_timeout(const zb_uint8_t *value);
                static  zb_ret_t validate_long_poll_interval(const zb_uint8_t *value);
                static  zb_ret_t validate_short_poll_interval(const zb_uint8_t *value);
            private:
                void start_fast_poll(unsigned fast_poll_timeout_ms, bool extend);
                void stop_fast_poll();
                void finish_response_window();
                bool is_response_window_open() const;
                void send_check_in(uint8_t buf);
                void send_check_in_validated(uint8_t param, bool ok);
                void on_check_in_sent(uint8_t param);
                void on_no_response(uint8_t param);
                void on_wait_until_the_end_of_fast_poll(uint8_t param);

                void start_operation(in_flight_type_t t);
                void end_operation(in_flight_type_t t);
                uint8_t get_in_flight_operations() const;

                void schedule_next_check_in(bool active_state);
                bool is_no_response_timer_running() const;
                bool is_wait_for_fast_poll_timer_running() const;

                cmd_handling_result_t on_check_in_response_cb(bool start_fast_poll, uint16_t fast_poll_timeout);
                cmd_handling_result_t on_check_in_response_bind_failed_cb();
                cmd_handling_result_t on_fast_poll_stop_cb();
                cmd_handling_result_t on_set_long_poll_cb(uint32_t new_long_poll);
                cmd_handling_result_t on_set_short_poll_cb(uint16_t new_short_poll);

                template<std::meta::info method, std::meta::info on_failure={}>
                void on_cmd_handler_validated(uint8_t param, bool ok);

                static cmd_handling_result_t on_check_in_response(cmd_raw_t raw);
                static cmd_handling_result_t on_fast_poll_stop(cmd_raw_t raw);
                static cmd_handling_result_t on_set_long_poll(uint32_t new_long_poll);
                static cmd_handling_result_t on_set_short_poll(uint16_t new_short_poll);

                template<std::meta::info method, std::meta::info on_failure={}>
                static void check_bind_for_cmd_handler(uint8_t param);

                static void callback_to_save(uint8_t param);

                bool dataset_dirty = false;

                template<void (handler::*)(uint8_t)>
                friend void callback(uint8_t);

                friend struct zbm::zcl::poll_ctrl_basic_auto_t;

                template<std::meta::info method, std::meta::info call_type, class T, class... FixedArgs>
                friend cmd_handling_result_t zbm::call_handler_method(T &o, std::span<uint8_t> raw_data, FixedArgs... fixedArgs);


                template<auto cb>
                friend void check_bind(uint8_t buf);
                template<auto CB>
                friend void generic_check_bind_handler(uint8_t param);
            };
        }
    }
}
#endif
