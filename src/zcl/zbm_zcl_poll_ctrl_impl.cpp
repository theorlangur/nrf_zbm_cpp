#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>
#include <zcl/zb_zcl_poll_control.h>

namespace zbm
{
    namespace zcl
    {
        namespace poll_ctrl_impl{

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
                zb_time_t new_interval;
                new_interval = ZB_QUARTERECONDS_TO_BEACON_INTERVAL(new_val);
                g_pHandler->stop();

                g_pHandler->cluster.check_in_interval = new_val;
                if (new_val != ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE)
                {
                    /* re-use buffer specified by canceled_param */
                    g_pHandler->start();
                }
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
                    if (zbm::g_GlobalErrorHandler)
                        zbm::g_GlobalErrorHandler(ret);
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
                    if (v < g_pHandler->cluster.long_poll_interval)
                        return RET_ERROR;
                }
                return RET_OK;
            }

            zb_ret_t handler::validate_long_poll_interval(const zb_uint8_t *value)
            {
                uint32_t v;
                memcpy(&v, value, sizeof(v));

                if (v < ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MIN_VALUE || v > ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MAX_VALUE)
                    return RET_ERROR;

                if (g_pHandler->type_size == sizeof(poll_ctrl_auto_t))
                {
                    poll_ctrl_auto_t *pFull = static_cast<poll_ctrl_auto_t *>(&g_pHandler->cluster);
                    if ((pFull->long_poll_interval_min > ZB_ZCL_POLL_CONTROL_LONG_POLL_MIN_INTERVAL_DEFAULT_VALUE) && v < pFull->long_poll_interval_min)
                        return RET_ERROR;
                }

                if (v > g_pHandler->cluster.check_in_interval)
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
                    start();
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

            void handler::start()
            {
                if (active)
                    return;

                if (get_in_flight_operations())
                {
                    //operations from previous 'start-stop' cycle didn't finish
                    //need to wait for them first, only then start new
                    pending_start = true;
                    return;
                }
                active = true;
                send_check_in(0);
            }

            void handler::stop()
            {
                active = false;
                pending_start = false;
                uint8_t no_resp_param = 0; //ep ID actually, not a buffer ID
                uint8_t check_in_param = 0;
                auto ret = zb_schedule_alarm_cancel(callback_to<&handler::on_no_response>, ZB_ALARM_ANY_PARAM, &no_resp_param);
                ZB_ASSERT((ret == RET_OK) || (ret == RET_NOT_FOUND));
                ret = zb_schedule_alarm_cancel(callback_to<&handler::send_check_in>, ZB_ALARM_ANY_PARAM, &check_in_param);
                if ((ret == RET_OK) && (check_in_param != 0))
                    zb_buf_free(check_in_param);
                ZB_ASSERT((ret == RET_OK) || (ret == RET_NOT_FOUND));
            }

            void handler::send_check_in(uint8_t buf)
            {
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
                    start_operation(in_flight_type_t::check_in);
                    zb_buf_get_out_delayed(callback_to<&handler::send_check_in>);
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
                    auto r = send_cmd_mem<^^poll_ctrl_basic_auto_t::check_in>::to(param, callback_to<&handler::on_check_in_sent>, ep);
                    if (r == RET_OK)
                    {
                        _schedule_next_check_in = false;//will be scheduled in on_check_in_sent
                        start_operation(in_flight_type_t::check_in_sent);
                        if (callback_on_check_in)
                            callback_on_check_in(ZB_BUF_INVALID);
                        free_buf = false;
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
                    ZB_SCHEDULE_APP_ALARM(callback_to<&handler::send_check_in>, 0, ZB_QUARTERECONDS_TO_BEACON_INTERVAL(cluster.check_in_interval));
                }
            }

            template<std::meta::info method>
            void handler::on_cmd_handler_validated(uint8_t param, bool ok)
            {
                uint8_t* pRawParams = (uint8_t*)zb_buf_begin(param);
                zb_zcl_parsed_hdr_t *cmd_info = (zb_zcl_parsed_hdr_t *)(pRawParams);
                std::span<uint8_t> raw_data{(pRawParams + sizeof(zb_zcl_parsed_hdr_t)), zb_buf_len(param) - sizeof(zb_zcl_parsed_hdr_t)};
                static_assert(alignof(zb_zcl_parsed_hdr_t) == 1, "Unexpected alignment requirement of zb_zcl_parsed_hdr_t");
                if (!ok)
                {
                    //finish command with 'failed'
                    ZB_ZCL_PROCESS_COMMAND_FINISH(param, cmd_info, ZB_ZCL_STATUS_ACTION_DENIED);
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

            template<std::meta::info method>
            void handler::check_bind_for_cmd_handler(uint8_t param)
            {
                zb_zcl_parsed_hdr_t cmd_info;
                std::memcpy(&cmd_info, ZB_BUF_GET_PARAM(param, zb_zcl_parsed_hdr_t), sizeof(zb_zcl_parsed_hdr_t));
                uint8_t *pRaw = (uint8_t *)zb_buf_alloc_left(param, sizeof(zb_zcl_parsed_hdr_t));
                std::memcpy(pRaw, &cmd_info, sizeof(zb_zcl_parsed_hdr_t));//saving zb_zcl_parsed_hdr_t right before expected parameter data
                //re-using param for bind-check
                check_bind<&handler::on_cmd_handler_validated<method>>(param);
            }

            void handler::on_no_response(uint8_t param)
            {
                //stop fast poll
                zb_zdo_pim_stop_fast_poll(0);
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
                    ZB_SCHEDULE_APP_ALARM_CANCEL(callback_to<&handler::on_no_response>, ep);

                    //re-arm no-response timer
                    //not sure why ref implementation was switching to 'turbo poll'
                    //zb_zdo_pim_start_turbo_poll_packets(0);
                    ZB_SCHEDULE_APP_ALARM(callback_to<&handler::on_no_response>, ep, kCheckInNoResponseInterval);

                    zb_zdo_pim_set_fast_poll_timeout(kCheckInNoResponseIntervalMS);
                    zb_zdo_pim_start_fast_poll(0);
                }
                zb_buf_free(param);
            }

            cmd_handling_result_t handler::on_check_in_response(cmd_raw_t raw)
            {
                if (g_pHandler) 
                {
                    //validating command arguments size against expectations
                    if (zb_buf_len(raw.param) == sizeof(zb_zcl_poll_control_check_in_res_t))
                    {
                        check_bind_for_cmd_handler<^^handler::on_check_in_response_cb>(raw.param);
                        return {.status = RET_BUSY};
                    }
                }
                return {.status = RET_ERROR};
            }

            cmd_handling_result_t handler::on_check_in_response_cb(bool start_fast_poll, uint16_t fast_poll_timeout)
            {
                if (fast_poll_timeout != 0 && validate_fast_poll_timeout((const uint8_t*)&fast_poll_timeout) != RET_OK)
                    return {.status = RET_INVALID_PARAMETER_2};

                zb_time_t tmp;
                auto ret = ZB_SCHEDULE_GET_ALARM_TIME(callback_to<&handler::on_no_response>, ep, &tmp);
                if (ret != RET_OK)//discarding late response
                    return {.status = RET_ERROR};

                ZB_SCHEDULE_APP_ALARM_CANCEL(callback_to<&handler::on_no_response>, ep);
                if (start_fast_poll)
                {
                    if (fast_poll_timeout == 0) fast_poll_timeout = cluster.fast_poll_timeout;
                    zb_zdo_pim_stop_fast_poll(0);
                    zb_zdo_pim_set_fast_poll_timeout(ZB_QUARTERECONDS_TO_MSEC(fast_poll_timeout));
                    zb_zdo_pim_start_fast_poll(0);
                }else
                    zb_zdo_pim_stop_fast_poll(0);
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
                zb_zdo_pim_stop_fast_poll(0);
                if (zb_zdo_pim_in_fast_poll())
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
