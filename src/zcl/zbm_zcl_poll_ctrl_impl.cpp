#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>
#include <zcl/zb_zcl_poll_control.h>

namespace zbm
{
    namespace zcl
    {
        namespace poll_ctrl_impl{

            consteval size_t get_param_total_size(std::meta::info m)
            {
                auto params = std::meta::parameters_of(std::meta::type_of(m));
                return std::ranges::fold_left(params, 0, [](size_t s, std::meta::info param){return s + std::meta::size_of(param);});
            }

            zb_time_t kCheckInNoResponseIntervalMS = 7680;
            zb_time_t kCheckInNoResponseInterval = ZB_MILLISECONDS_TO_BEACON_INTERVAL(kCheckInNoResponseIntervalMS);
            constinit static handler *g_pHandler = nullptr;

            template<void (handler::*MemberMethod)(uint8_t)>
            void callback(uint8_t b) { return (g_pHandler->*MemberMethod)(b); }

            template<auto MemberMethod>
            constexpr zb_callback_t callback_to = callback<MemberMethod>;


            template<auto CB>
            concept bind_complete_handler_c = requires(uint8_t param, bool exists) { (g_pHandler->*CB)(param, exists); };

            void handler::callback_to_save(uint8_t param)
            {
                auto ret = zb_nvram_write_dataset(ZB_NVRAM_HA_POLL_CONTROL_DATA);
                g_pHandler->dataset_dirty = ret != RET_OK;
            }

            /**********************************************************************/
            /* handler                                                            */
            /**********************************************************************/

            void handler::hook_check_in_interval(uint8_t ep, uint32_t new_val)
            {
                g_pHandler->stop();

                g_pHandler->cluster.check_in_interval = new_val;
                if (new_val != ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE)
                    g_pHandler->start(true);

                auto ret = zb_nvram_write_dataset(ZB_NVRAM_HA_POLL_CONTROL_DATA);
                g_pHandler->dataset_dirty = ret != RET_OK;
            }

            void handler::hook_fast_poll_timeout(uint8_t ep, uint16_t new_val)
            {
                auto ret = ZB_SCHEDULE_APP_CALLBACK(callback_to_save, 0);
                g_pHandler->dataset_dirty = ret != RET_OK;
                if (ret != RET_OK)
                {
                    //above our pay-grade
                    global_error(ret, ep, kZB_ZCL_CLUSTER_ID_POLL_CTRL, ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_TIMEOUT_ID);
                    ZB_ASSERT(false);
                }
            }

            zb_ret_t handler::validate_check_in_interval(const zb_uint8_t *value)
            {
                uint32_t v;
                memcpy(&v, value, sizeof(v));
                if (v > ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_MAX_VALUE)
                    return RET_ERROR;
                if ((v != ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE) && g_pHandler->type_size == sizeof(poll_ctrl_auto_t))
                {
                    poll_ctrl_auto_t *pFull = static_cast<poll_ctrl_auto_t *>(&g_pHandler->cluster);
                    if (v < pFull->check_in_interval_min)
                        return RET_ERROR;
                    if ((g_pHandler->cluster.long_poll_interval != kLongPollUndefined) && v < g_pHandler->cluster.long_poll_interval)
                        return RET_ERROR;
                }
                return RET_OK;
            }

            zb_ret_t handler::validate_long_poll_interval(const zb_uint8_t *value)
            {
                uint32_t v;
                memcpy(&v, value, sizeof(v));

                //if (v == kLongPollUndefined)
                //    return RET_ERROR;

                if (v < ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MIN_VALUE || v > ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MAX_VALUE)//this will also include kLongPollUndefined
                    return RET_ERROR;

                if (g_pHandler->type_size == sizeof(poll_ctrl_auto_t))
                {
                    poll_ctrl_auto_t *pFull = static_cast<poll_ctrl_auto_t *>(&g_pHandler->cluster);
                    if ((pFull->long_poll_interval_min > ZB_ZCL_POLL_CONTROL_LONG_POLL_MIN_INTERVAL_DEFAULT_VALUE) && v < pFull->long_poll_interval_min)
                        return RET_ERROR;
                }

                if (g_pHandler->cluster.check_in_interval && v > g_pHandler->cluster.check_in_interval)
                    return RET_ERROR;
                if (v < g_pHandler->cluster.short_poll_interval)
                    return RET_ERROR;

                return RET_OK;
            }


            zb_ret_t handler::validate_short_poll_interval(const zb_uint8_t *value)
            {
                uint16_t v;
                memcpy(&v, value, sizeof(v));

                if (v < ZB_ZCL_POLL_CONTROL_SHORT_POLL_INTERVAL_MIN_VALUE || v > ZB_ZCL_POLL_CONTROL_SHORT_POLL_INTERVAL_MAX_VALUE)
                    return RET_ERROR;
                if (v > g_pHandler->cluster.long_poll_interval)
                    return RET_ERROR;

                return RET_OK;
            }

            zb_ret_t handler::validate_fast_poll_timeout(const zb_uint8_t *value)
            {
                uint16_t v;
                memcpy(&v, value, sizeof(v));

                if (v < ZB_ZCL_POLL_CONTROL_FAST_POLL_TIMEOUT_MIN_VALUE)
                    return RET_ERROR;
                if (g_pHandler->type_size == sizeof(poll_ctrl_auto_t))
                {
                    poll_ctrl_auto_t *pFull = static_cast<poll_ctrl_auto_t *>(&g_pHandler->cluster);
                    if ((pFull->fast_poll_timeout_max > ZB_ZCL_POLL_CONTROL_FAST_POLL_MAX_TIMEOUT_DEFAULT_VALUE) && v > pFull->fast_poll_timeout_max)
                        return RET_ERROR;
                }
                return RET_OK;
            }

            void handler::start_operation(in_flight_type_t t)
            {
                switch(t)
                {
                    case in_flight_type_t::check_in:
                        ++in_flight_check_in;
                        ZB_ASSERT(in_flight_check_in <= 1);
                        break;
                    case in_flight_type_t::check_bind:
                        ++in_flight_bind_check;
                        break;
                    case in_flight_type_t::check_in_sent:
                        ++in_flight_check_in_sent;
                        ZB_ASSERT(in_flight_check_in_sent <= 1);
                        break;
                }
            }

            void handler::end_operation(in_flight_type_t t)
            {
                switch(t)
                {
                    case in_flight_type_t::check_in:
                        ZB_ASSERT(in_flight_check_in);
                        --in_flight_check_in;
                        break;
                    case in_flight_type_t::check_in_sent:
                        ZB_ASSERT(in_flight_check_in_sent);
                        --in_flight_check_in_sent;
                        break;
                    case in_flight_type_t::check_bind:
                        ZB_ASSERT(in_flight_bind_check);
                        --in_flight_bind_check;
                        break;
                }
                if ((get_in_flight_operations() == 0) && pending_start)
                {
                    pending_start = false;
                    start(pending_start_delayed);
                }
            }

            template<auto CB>
            void generic_check_bind_handler(uint8_t param)
            {
                zb_aps_check_binding_resp_t *check_binding_resp = NULL;
                check_binding_resp = ZB_BUF_GET_PARAM(param, zb_aps_check_binding_resp_t);
                static_assert(bind_complete_handler_c<CB>, "Unsupported callback for the result of bind checking");
                if constexpr (bind_complete_handler_c<CB>)
                {
                    (g_pHandler->*CB)(param, check_binding_resp->exists);
                }
                g_pHandler->end_operation(in_flight_type_t::check_bind);
            }

            template<auto cb>
            void check_bind(uint8_t buf)
            {
                zb_aps_check_binding_req_t *check_binding_req = nullptr;
                check_binding_req = ZB_BUF_GET_PARAM(buf, zb_aps_check_binding_req_t);
                ZB_BZERO(check_binding_req, sizeof(*check_binding_req));

                g_pHandler->start_operation(in_flight_type_t::check_bind);
                check_binding_req->src_endpoint = g_pHandler->ep;
                check_binding_req->cluster_id = ZB_ZCL_CLUSTER_ID_POLL_CONTROL;
                check_binding_req->response_cb = generic_check_bind_handler<cb>;
                zb_zdo_check_binding_request(buf);
            }

            uint8_t handler::get_in_flight_operations() const
            {
                return in_flight_check_in + in_flight_bind_check + in_flight_check_in_sent;
            }

            void handler::init(uint8_t _ep)
            {
                g_pHandler = this;
                ep = _ep;
            }

            void handler::start(bool delayed)
            {
                if (active)
                    return;

                pending_start_delayed = delayed;
                if (get_in_flight_operations())
                {
                    //operations from previous 'start-stop' cycle didn't finish
                    //need to wait for them first, only then start new
                    pending_start = true;
                    return;
                }
                active = true;
                if (pending_start_delayed)
                {
                    pending_start_delayed = false;
                    schedule_next_check_in(active);
                }
                else if (cluster.check_in_interval)
                    send_check_in(0);
            }

            void handler::stop()
            {
                active = false;
                pending_start = false;
                pending_start_delayed = false;
                uint8_t no_resp_param = 0; //ep ID actually, not a buffer ID
                uint8_t check_in_param = 0;
                active_response_window = false;
                pending_check_in = false;
                at_least_one_response_received = false;
                fast_poll_start_timestamp = 0;
                fast_poll_deadline_ms = 0;
                stop_fast_poll();
                auto ret = zb_schedule_alarm_cancel(callback_to<&handler::on_no_response>, ZB_ALARM_ANY_PARAM, &no_resp_param);
                ZB_ASSERT((ret == RET_OK) || (ret == RET_NOT_FOUND));
                ret = zb_schedule_alarm_cancel(callback_to<&handler::on_wait_until_the_end_of_fast_poll>, ZB_ALARM_ANY_PARAM, &no_resp_param);
                ZB_ASSERT((ret == RET_OK) || (ret == RET_NOT_FOUND));
                ret = zb_schedule_alarm_cancel(callback_to<&handler::send_check_in>, ZB_ALARM_ANY_PARAM, &check_in_param);
                if ((ret == RET_OK) && (check_in_param != 0))
                    zb_buf_free(check_in_param);
                ZB_ASSERT((ret == RET_OK) || (ret == RET_NOT_FOUND));
            }

            void handler::send_check_in(uint8_t buf)
            {
                if (active_response_window || fast_poll_active || pending_response_process)
                {
                    pending_check_in = true;
                    if (buf != ZB_BUF_INVALID)
                    {
                        if (in_flight_check_in)
                            end_operation(in_flight_type_t::check_in);
                        zb_buf_free(buf);
                    }
                    return;
                }

                bool was_active = active;
                if (buf == ZB_BUF_INVALID)
                {
                    if (in_flight_check_in)
                    {
                        //not more than one may be in flight at any given moment
                        end_operation(in_flight_type_t::check_in);
                        //this means allocating out buffer has failed
                    }
                    if (!was_active) return;
                    auto ret = zb_buf_get_out_delayed(callback_to<&handler::send_check_in>);
                    if (ret == RET_OK)
                        start_operation(in_flight_type_t::check_in);
                    else
                    {
                        global_error(ret, ep, kZB_ZCL_CLUSTER_ID_POLL_CTRL, ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID);
                    }
                    return;
                }
                end_operation(in_flight_type_t::check_in);
                if (!was_active)
                {
                    //it may have been actually restarted as a result of end_operation
                    //but it has nothing to do with this particular send_check_in call
                    zb_buf_free(buf);
                    return;
                }

                //It makes sense sending check-in requests only when there's someone interested in them (bound to our cluster)
                check_bind<&handler::send_check_in_validated>(buf);
            }

            void handler::send_check_in_validated(uint8_t param, bool ok)
            {
                bool free_buf = true;
                bool _schedule_next_check_in = true;
                if (ok && active)
                {
                    at_least_one_response_received = false;
                    auto r = send_cmd_mem<^^poll_ctrl_basic_auto_t::check_in>::to(param, callback_to<&handler::on_check_in_sent>, ep, {});

                    if (r == RET_OK)
                    {
                        _schedule_next_check_in = false;//will be scheduled in on_check_in_sent
                        start_operation(in_flight_type_t::check_in_sent);
                        if (callback_on_check_in)
                            callback_on_check_in(ZB_BUF_INVALID);
                        free_buf = false;
                    }else
                    {
                        //is unexpected for a case when a callback is provided
                        ZB_ASSERT(false);
                        global_error(r, ep, kZB_ZCL_CLUSTER_ID_POLL_CTRL);
                    }

                    if (dataset_dirty)
                    {
                        r = zb_nvram_write_dataset(ZB_NVRAM_HA_POLL_CONTROL_DATA);
                        dataset_dirty = r != RET_OK;
                    }
                }

                if (free_buf)
                    zb_buf_free(param);

                schedule_next_check_in(_schedule_next_check_in && active);
            }


            void handler::schedule_next_check_in(bool active_state)
            {
                if (active_state && cluster.check_in_interval)
                {
                    //schedule next check-in either way
                    auto ret = ZB_SCHEDULE_APP_ALARM(callback_to<&handler::send_check_in>, 0, ZB_QUARTERECONDS_TO_BEACON_INTERVAL(cluster.check_in_interval));
                    if (ret != RET_OK)
                    {
                        global_error(ret, ep, kZB_ZCL_CLUSTER_ID_POLL_CTRL, ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID);
                    }
                }
            }

            template<std::meta::info method, std::meta::info on_failure>
            void handler::on_cmd_handler_validated(uint8_t param, bool ok)
            {
                uint8_t* pRawParams = (uint8_t*)zb_buf_begin(param);
                zb_zcl_parsed_hdr_t *cmd_info = (zb_zcl_parsed_hdr_t *)(pRawParams);
                std::span<uint8_t> raw_data{(pRawParams + sizeof(zb_zcl_parsed_hdr_t)), zb_buf_len(param) - sizeof(zb_zcl_parsed_hdr_t)};
                static_assert(alignof(zb_zcl_parsed_hdr_t) == 1, "Unexpected alignment requirement of zb_zcl_parsed_hdr_t");
                if (!ok)
                {
                    if constexpr (on_failure != std::meta::info{})
                        call_handler_method<on_failure, std::meta::type_of(on_failure)>(*g_pHandler, raw_data);

                    //finish command with 'failed'
                    ZB_ZCL_PROCESS_COMMAND_FINISH(param, cmd_info, ZB_ZCL_STATUS_FAIL);
                }else
                {
                    auto [status, processed] = call_handler_method<method, std::meta::type_of(method)>(*g_pHandler, raw_data);
                    if(cmd_info->disable_default_response && status == RET_OK)
                    {
                        zb_buf_free(param);
                    }else
                    {
                        ZB_ZCL_PROCESS_COMMAND_FINISH(param, cmd_info, status_to_zcl_status(status));
                    }
                }
            }

            template<std::meta::info method, std::meta::info on_failure>
            void handler::check_bind_for_cmd_handler(uint8_t param)
            {
                constexpr auto params = std::define_static_array(std::meta::parameters_of(std::meta::type_of(method)));
                static_assert((params | std::ranges::views::filter([](auto p){ return is_variable_length_type(type_refl_to_type_id(p)); })).empty(), "Only fixed-sized parameters are allowed");
                constexpr auto header_size = sizeof(zb_zcl_parsed_hdr_t);
                constexpr auto param_size = get_param_total_size(method);
                constexpr auto needed_tail_space = sizeof(zb_aps_check_binding_req_t);

                constexpr auto data_size = header_size + param_size;
                constexpr auto aligned_data_size =
                    (data_size + ZB_BUF_ALLOC_ALIGN - 1) / ZB_BUF_ALLOC_ALIGN * ZB_BUF_ALLOC_ALIGN;
                constexpr auto aligned_request_tail_size =
                    (needed_tail_space + ZB_BUF_ALLOC_ALIGN - 1) / ZB_BUF_ALLOC_ALIGN * ZB_BUF_ALLOC_ALIGN;
                constexpr auto aligned_response_tail_size =
                    (sizeof(zb_aps_check_binding_resp_t) + ZB_BUF_ALLOC_ALIGN - 1) /
                    ZB_BUF_ALLOC_ALIGN * ZB_BUF_ALLOC_ALIGN;
                constexpr auto tail_size = aligned_request_tail_size + aligned_response_tail_size;

                // This is the single-default-buffer mult-buffer payload array;
                // zb_buf_hdr_t precedes it and is not part of that capacity.
                // The bound conservatively covers centered data and separate
                // aligned request/response tail slots in the inspected layout.
                static_assert(aligned_data_size + 2 * tail_size <= sizeof(((zb_mult_buf_t *)0)->buf),
                              "Insufficient ZBOSS buffer for Poll Control bind check");

                zb_zcl_parsed_hdr_t cmd_info;
                uint8_t args[param_size];
                std::memcpy(&cmd_info, ZB_BUF_GET_PARAM(param, zb_zcl_parsed_hdr_t), sizeof(zb_zcl_parsed_hdr_t));
                uint8_t *pRaw = (uint8_t *)zb_buf_begin(param);
                std::memcpy(args, pRaw, param_size);

                // initial_alloc() resets the buffer metadata and centers the
                // header/payload data; no separate zb_buf_reuse() is needed.
                pRaw = (uint8_t*)zb_buf_initial_alloc(param, param_size + sizeof(zb_zcl_parsed_hdr_t));
                std::memcpy(pRaw, &cmd_info, sizeof(cmd_info));
                std::memcpy(pRaw + sizeof(cmd_info), args, sizeof(args));

                //re-using param for bind-check
                check_bind<&handler::on_cmd_handler_validated<method, on_failure>>(param);
            }

            void handler::stop_fast_poll()
            {
                if (fast_poll_active)
                    zb_zdo_pim_stop_fast_poll(0);
                fast_poll_active = false;
                fast_poll_start_timestamp = 0;
                fast_poll_deadline_ms = 0;
                last_fast_poll_duration_ms = 0;
            }

            bool handler::is_response_window_open() const
            {
                zb_time_t tmp;
                return ZB_SCHEDULE_GET_ALARM_TIME(callback_to<&handler::on_no_response>, ep, &tmp) == RET_OK;
            }

            void handler::finish_response_window()
            {
                if (!active_response_window && !fast_poll_active && !pending_check_in)
                    return;

                active_response_window = false;
                stop_fast_poll();
                if (pending_check_in && pending_response_process == 0)
                {
                    pending_check_in = false;
                    send_check_in(0);
                }
            }

            void handler::on_wait_until_the_end_of_fast_poll(uint8_t param)
            {
                (void)param;
                // The deadline may have been extended after this alarm was
                // scheduled. Re-evaluate it instead of closing early.
                on_no_response(ZB_BUF_INVALID);
            }

            void handler::on_no_response(uint8_t param)
            {
                (void)param;
                if (pending_response_process)
                    return;

                const auto now = k_uptime_get();
                if (at_least_one_response_received && fast_poll_active && fast_poll_deadline_ms > now)
                {
                    // A response extended the fast-poll window beyond the
                    // original no-response watchdog. Keep the window alive
                    // until the longest requested deadline.
                    const auto left = fast_poll_deadline_ms - now;
                    const auto ret = ZB_SCHEDULE_APP_ALARM(callback_to<&handler::on_wait_until_the_end_of_fast_poll>, ep,
                        ZB_MILLISECONDS_TO_BEACON_INTERVAL(left));
                    if (ret == RET_OK)
                        return;
                    // If the wait alarm cannot be scheduled, fail closed and
                    // release the deferred Check-in instead of waiting forever.
                }

                finish_response_window();
            }

            void handler::on_check_in_sent(uint8_t param)
            {
                bool was_active = active;
                end_operation(in_flight_type_t::check_in_sent);
                if (!was_active)
                {
                    zb_buf_free(param);
                    return;
                }

                //regardless of the command send status we schedule the next check-in
                schedule_next_check_in(was_active);

                zb_zcl_command_send_status_t *cmd_send_status = ZB_BUF_GET_PARAM(param, zb_zcl_command_send_status_t);
                if (cmd_send_status->status == 0)
                {
                    active_response_window = true;
                    ZB_SCHEDULE_APP_ALARM_CANCEL(callback_to<&handler::on_no_response>, ep);

                    //re-arm no-response timer
                    //not sure why ref implementation was switching to 'turbo poll'
                    //zb_zdo_pim_start_turbo_poll_packets(0);
                    auto no_response_interval = kCheckInNoResponseInterval;
                    if (cluster.check_in_interval && (kCheckInNoResponseInterval > ZB_QUARTERECONDS_TO_BEACON_INTERVAL(cluster.check_in_interval)))
                        no_response_interval = ZB_QUARTERECONDS_TO_BEACON_INTERVAL(cluster.check_in_interval);
                    const auto alarm_ret = ZB_SCHEDULE_APP_ALARM(callback_to<&handler::on_no_response>, ep, no_response_interval);
                    if (alarm_ret == RET_OK)
                        start_fast_poll(ZB_TIME_BEACON_INTERVAL_TO_MSEC(no_response_interval), false);
                    else
                        finish_response_window();
                }
                zb_buf_free(param);
            }

            bool handler::is_wait_for_fast_poll_timer_running() const
            {
                zb_time_t tmp;
                auto ret = ZB_SCHEDULE_GET_ALARM_TIME(callback_to<&handler::on_wait_until_the_end_of_fast_poll>, ep, &tmp);
                return ret == RET_OK;
            }

            bool handler::is_no_response_timer_running() const
            {
                zb_time_t tmp;
                auto ret = ZB_SCHEDULE_GET_ALARM_TIME(callback_to<&handler::on_no_response>, ep, &tmp);
                return ret == RET_OK;
            }

            cmd_handling_result_t handler::on_check_in_response(cmd_raw_t raw)
            {
                if (g_pHandler) 
                {
                    //validating command arguments size against expectations
                    if (zb_buf_len(raw.param) == sizeof(zb_zcl_poll_control_check_in_res_t))
                    {
                        if (!g_pHandler->is_response_window_open())//discarding late response
                            return {.status = RET_ERROR};
                        ++g_pHandler->pending_response_process;
                        check_bind_for_cmd_handler<^^handler::on_check_in_response_cb, ^^handler::on_check_in_response_bind_failed_cb>(raw.param);
                        return {.status = RET_BUSY};
                    }
                }
                return {.status = RET_ERROR};
            }

            void handler::start_fast_poll(unsigned fast_poll_timeout_ms, bool extend)
            {
                if (fast_poll_timeout_ms == 0)
                {
                    stop_fast_poll();
                    return;
                }

                const auto now = k_uptime_get();
                const auto requested_deadline = now + static_cast<int64_t>(fast_poll_timeout_ms);
                if (!extend || !fast_poll_active || fast_poll_deadline_ms <= now ||
                    requested_deadline > fast_poll_deadline_ms)
                {
                    // Restarting is required to change the PIM timeout. Only
                    // stop a reference owned by this handler; another client
                    // may still have fast polling enabled.
                    stop_fast_poll();
                    zb_zdo_pim_set_fast_poll_timeout(fast_poll_timeout_ms);
                    zb_zdo_pim_start_fast_poll(0);
                    fast_poll_active = true;
                    fast_poll_start_timestamp = now;
                    last_fast_poll_duration_ms = fast_poll_timeout_ms;
                    fast_poll_deadline_ms = requested_deadline;
                }
                // Otherwise the existing deadline is later than the requested
                // one, so the longest requested window already wins.
            }

            cmd_handling_result_t handler::on_check_in_response_bind_failed_cb()
            {
                ZB_ASSERT(pending_response_process > 0);
                if (pending_response_process)
                    --pending_response_process;
                if (pending_response_process == 0 && !is_no_response_timer_running())
                {
                    // The watchdog expired while the binding check was in
                    // flight. Run the same cleanup as a completed response.
                    on_no_response(ZB_BUF_INVALID);
                }
                return {};
            }

            cmd_handling_result_t handler::on_check_in_response_cb(bool _start_fast_poll, uint16_t fast_poll_timeout)
            {
                ZB_ASSERT(pending_response_process > 0);
                if (pending_response_process)
                    --pending_response_process;
                tools::scope_exit_t check_no_response_on_exit = [&]{
                    if (pending_response_process == 0 && !is_no_response_timer_running())
                    {
                        // The watchdog may have expired while this response's
                        // binding check was in flight.
                        on_no_response(ZB_BUF_INVALID);
                    }
                };

                if (!active)
                    return {.status = RET_ERROR};

                // Admission was decided when the response arrived. The
                // asynchronous binding check must not re-open or close that
                // decision based on the original watchdog alarm.

                if (fast_poll_timeout != 0 && validate_fast_poll_timeout((const uint8_t*)&fast_poll_timeout) != RET_OK)
                    return {.status = RET_INVALID_PARAMETER_2};

                if (_start_fast_poll)
                {
                    if (fast_poll_timeout == 0)
                        fast_poll_timeout = cluster.fast_poll_timeout;
                    start_fast_poll(ZB_QUARTERECONDS_TO_MSEC(fast_poll_timeout), true);
                }
                else if (!at_least_one_response_received)
                {
                    stop_fast_poll();
                }
                at_least_one_response_received = true;
                return {};
            }

            cmd_handling_result_t handler::on_fast_poll_stop(cmd_raw_t raw)
            {
                if (g_pHandler) 
                {
                    //validating command arguments size against expectations
                    if (zb_buf_len(raw.param) == 0)
                    {
                        check_bind_for_cmd_handler<^^handler::on_fast_poll_stop_cb>(raw.param);
                        return {.status = RET_BUSY};
                    }
                }
                return {.status = RET_ERROR};
            }

            cmd_handling_result_t handler::on_fast_poll_stop_cb()
            {
                bool was_fast_polling =  zb_zdo_pim_in_fast_poll();
                if (is_wait_for_fast_poll_timer_running())
                {
                    ZB_SCHEDULE_APP_ALARM_CANCEL(callback_to<&handler::on_wait_until_the_end_of_fast_poll>, ep);
                    // Close the extended window now. If response binding
                    // checks are still pending, finish_response_window()
                    // keeps their Check-in deferred until they complete.
                    finish_response_window();
                }
                else
                {
                    stop_fast_poll();
                }

                if (!was_fast_polling || zb_zdo_pim_in_fast_poll())
                    return {.status = RET_ERROR};
                else
                    return {};
            }

            cmd_handling_result_t handler::on_set_long_poll(uint32_t new_long_poll)
            {
                if (g_pHandler) return g_pHandler->on_set_long_poll_cb(new_long_poll);
                return {.status = RET_ERROR};
            }

            cmd_handling_result_t handler::on_set_long_poll_cb(uint32_t new_long_poll)
            {
                if (validate_long_poll_interval((const uint8_t*)&new_long_poll) != RET_OK)
                    return {.status = RET_INVALID_PARAMETER_1};
                cluster.long_poll_interval = new_long_poll;
                zb_zdo_pim_set_long_poll_interval(ZB_QUARTERECONDS_TO_MSEC(new_long_poll));
                //optionally save nvram
                //ZB_SCHEDULE_CALLBACK(zb_zcl_poll_control_save_nvram, 0);
                auto ret = zb_nvram_write_dataset(ZB_NVRAM_HA_POLL_CONTROL_DATA);
                dataset_dirty = ret != RET_OK;
                return {};
            }

            cmd_handling_result_t handler::on_set_short_poll(uint16_t new_short_poll)
            {
                if (g_pHandler) return g_pHandler->on_set_short_poll_cb(new_short_poll);
                return {.status = RET_ERROR};
            }

            cmd_handling_result_t handler::on_set_short_poll_cb(uint16_t new_short_poll)
            {
                if (validate_short_poll_interval((const uint8_t*)&new_short_poll) != RET_OK)
                    return {.status = RET_INVALID_PARAMETER_1};

                if (g_pHandler)
                    cluster.short_poll_interval = new_short_poll;
                zb_zdo_pim_set_fast_poll_interval(ZB_QUARTERECONDS_TO_MSEC(new_short_poll));
                //optionally save nvram
                //ZB_SCHEDULE_CALLBACK(zb_zcl_poll_control_save_nvram, 0);
                auto ret = zb_nvram_write_dataset(ZB_NVRAM_HA_POLL_CONTROL_DATA);
                dataset_dirty = ret != RET_OK;
                return {};
            }
        }
    }
}
