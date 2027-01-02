#include <array>
#include <cstddef>
#include <cstdio>
#include <cstring>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>
#include <zcl/zb_zcl_poll_control.h>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "PC-02 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    struct fixture
    {
        zbm::zcl::poll_ctrl_auto_t cluster{};
        handler_t handler{cluster};
        alignas(8) uint8_t buffer_storage[512]{};
        alignas(8) uint8_t tail_storage[512]{};
        alignas(8) uint8_t send_status_storage[sizeof(zb_zcl_command_send_status_t)]{};

        fixture()
        {
            handler.init(1);
            zb_test_state = {};
            cluster.check_in_interval = 100;
            cluster.long_poll_interval = 20;
            cluster.short_poll_interval = 2;
            cluster.fast_poll_timeout = 40;
        }

        void prepare_buffer(zb_bufid_t id = 1)
        {
            std::memset(buffer_storage, 0, sizeof(buffer_storage));
            std::memset(tail_storage, 0, sizeof(tail_storage));
            zb_test_state.buffer_id = id;
            zb_test_state.buffer_begin = buffer_storage;
            zb_test_state.buffer_allocation_begin = buffer_storage;
            zb_test_state.buffer_param = tail_storage;
            zb_test_state.buffer_len = 0;
            zb_test_state.buffer_capacity = sizeof(buffer_storage);
            zb_test_state.buffer_data_offset = 0;
            zb_test_state.binding_exists = ZB_TRUE;
        }

        void complete_delayed(zb_bufid_t id)
        {
            CHECK(zb_test_state.delayed_callback != nullptr);
            if (!zb_test_state.delayed_callback)
                return;
            auto callback = zb_test_state.delayed_callback;
            zb_test_state.delayed_callback = nullptr;
            callback(id);
        }

        void complete_binding(zb_bool_t exists = ZB_TRUE)
        {
            CHECK(zb_test_state.binding_callback != nullptr);
            if (!zb_test_state.binding_callback)
                return;
            auto callback = zb_test_state.binding_callback;
            const auto param = zb_test_state.binding_param;
            zb_test_state.binding_callback = nullptr;
            zb_test_state.buffer_id = param;
            zb_test_state.buffer_param = tail_storage;
            auto *response = reinterpret_cast<zb_aps_check_binding_resp_t *>(tail_storage);
            response->exists = exists;
            callback(param);
        }

        void complete_send(zb_ret_t status = RET_OK)
        {
            CHECK(zb_test_state.send_status_callback != nullptr);
            if (!zb_test_state.send_status_callback)
                return;
            auto callback = zb_test_state.send_status_callback;
            const auto param = zb_test_state.send_status_param;
            zb_test_state.send_status_callback = nullptr;
            zb_test_state.buffer_id = param;
            zb_test_state.buffer_begin = send_status_storage;
            zb_test_state.buffer_param = send_status_storage;
            zb_test_state.buffer_len = sizeof(send_status_storage);
            auto *send_status = reinterpret_cast<zb_zcl_command_send_status_t *>(send_status_storage);
            send_status->status = status;
            callback(param);
        }

        void start_and_confirm(zb_time_t expected_window_ms = 7680)
        {
            prepare_buffer();
            handler.start();
            complete_delayed(1);
            complete_send(RET_OK);
            CHECK(handler.active_response_window);
            CHECK(handler.fast_poll_active);
            CHECK(handler.fast_poll_deadline_ms == expected_window_ms);
            CHECK(zb_test_state.pim_fast_poll_refcount == 1);
            CHECK(zb_test_state.pim_stop_without_start_calls == 0);
        }

        zb_time_t short_window_ms() const
        {
            return ZB_TIME_BEACON_INTERVAL_TO_MSEC(
                ZB_MILLISECONDS_TO_BEACON_INTERVAL(250U * cluster.check_in_interval));
        }

        zb_zcl_parsed_hdr_t prepare_command(const uint8_t *payload, std::size_t payload_size,
                                            zb_uint8_t command, std::size_t data_offset = 32)
        {
            prepare_buffer();
            zb_test_state.buffer_begin = buffer_storage + data_offset;
            zb_test_state.buffer_data_offset = data_offset;
            zb_test_state.buffer_len = payload_size;
            if (payload_size)
                std::memcpy(buffer_storage + data_offset, payload, payload_size);

            zb_zcl_parsed_hdr_t header{};
            header.addr_data.common_data.src_endpoint = 7;
            header.addr_data.common_data.dst_endpoint = 1;
            header.cluster_id = ZB_ZCL_CLUSTER_ID_POLL_CONTROL;
            header.cmd_id = command;
            header.seq_number = 0x42;
            header.disable_default_response = ZB_FALSE;
            std::memcpy(tail_storage, &header, sizeof(header));
            return header;
        }

        zbm::cmd_handling_result_t check_in_response(bool start, uint16_t timeout)
        {
            const std::array<uint8_t, 3> payload{
                static_cast<uint8_t>(start ? 1 : 0),
                static_cast<uint8_t>(timeout & 0xff),
                static_cast<uint8_t>(timeout >> 8)
            };
            prepare_command(payload.data(), payload.size(), ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID);
            return cluster.on_check_in_response(
                {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        }

        zbm::cmd_handling_result_t fast_poll_stop()
        {
            prepare_command(nullptr, 0, ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID);
            return cluster.on_fast_poll_stop(
                {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        }

        void advance_and_fire(int64_t milliseconds)
        {
            zb_test_advance_time(milliseconds);
            zb_test_fire_due_alarms();
        }

        void check_successful_response(zbm::cmd_handling_result_t result)
        {
            CHECK(result.status == RET_BUSY);
            CHECK(result.processed);
            CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
            CHECK(handler.pending_response_process == 0);
            CHECK(zb_test_state.assertion_failures == 0);
        }

        void stop_and_drain_delayed_check_in()
        {
            handler.stop();
            if (zb_test_state.delayed_callback)
                complete_delayed(ZB_BUF_INVALID);
            CHECK(handler.in_flight_check_in == 0);
            CHECK(handler.in_flight_bind_check == 0);
            CHECK(handler.in_flight_check_in_sent == 0);
            CHECK(zb_test_state.assertion_failures == 0);
        }
    };

    void test_multiple_responses_keep_longest_deadline()
    {
        fixture f;
        f.start_and_confirm();

        f.advance_and_fire(1000);
        f.check_successful_response(f.check_in_response(true, 20)); // 5 s: shorter than 7.68 s
        CHECK(f.handler.fast_poll_deadline_ms == 7680);
        CHECK(zb_test_state.start_fast_poll_calls == 1);

        f.advance_and_fire(1000);
        f.check_successful_response(f.check_in_response(true, 40)); // 10 s from now: new longest
        CHECK(f.handler.fast_poll_deadline_ms == 12000);
        CHECK(zb_test_state.fast_poll_timeout_ms == 10000);
        CHECK(zb_test_state.start_fast_poll_calls == 2);
        CHECK(zb_test_state.stop_fast_poll_calls == 1);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);

        f.advance_and_fire(1000);
        f.check_successful_response(f.check_in_response(true, 30)); // 7.5 s from now: still shorter
        CHECK(f.handler.fast_poll_deadline_ms == 12000);
        CHECK(zb_test_state.start_fast_poll_calls == 2);

        f.check_successful_response(f.check_in_response(false, 40));
        CHECK(f.handler.fast_poll_deadline_ms == 12000);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);
        CHECK(zb_test_state.pim_stop_without_start_calls == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_pending_check_in_waits_for_longest_window()
    {
        fixture f;
        f.cluster.check_in_interval = 1; // 250 ms, rounded to 17 beacon intervals
        f.start_and_confirm(f.short_window_ms());

        f.advance_and_fire(100);
        const auto response_time = zb_test_state.uptime_ms;
        f.check_successful_response(f.check_in_response(true, 40)); // 10 s from response
        const auto extended_deadline = response_time + 10000;
        CHECK(f.handler.fast_poll_deadline_ms == extended_deadline);
        CHECK(!f.handler.pending_check_in);

        // The next Check-in and the initial watchdog are due together.
        // The admitted response keeps the fast-poll window open.
        f.advance_and_fire(f.short_window_ms() + 1 - response_time);
        CHECK(f.handler.pending_check_in);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(f.handler.active_response_window);
        CHECK(f.handler.fast_poll_active);
        CHECK(f.handler.fast_poll_deadline_ms == extended_deadline);
        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);

        f.advance_and_fire(11000); // extended deadline and its wait alarm
        CHECK(!f.handler.pending_check_in);
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        CHECK(zb_test_state.delayed_callback != nullptr);
        CHECK(zb_test_state.pim_stop_without_start_calls == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_late_response_cannot_extend_after_watchdog()
    {
        fixture f;
        f.start_and_confirm();
        f.check_successful_response(f.check_in_response(true, 40));
        CHECK(f.handler.fast_poll_deadline_ms == 10000);

        // The original response window closes when its watchdog is dispatched.
        // The admitted response may keep fast polling alive beyond that point.
        f.advance_and_fire(7680);
        CHECK(f.handler.active_response_window);
        CHECK(f.handler.fast_poll_active);
        CHECK(f.handler.fast_poll_deadline_ms == 10000);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);

        const auto binding_requests = zb_test_state.binding_request_calls;
        const auto start_calls = zb_test_state.start_fast_poll_calls;
        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_ERROR);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(zb_test_state.binding_request_calls == binding_requests);
        CHECK(f.handler.fast_poll_deadline_ms == 10000);
        CHECK(zb_test_state.start_fast_poll_calls == start_calls);

        f.advance_and_fire(3000);
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        CHECK(zb_test_state.assertion_failures == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_binding_failure_releases_pending_response()
    {
        fixture f;
        f.start_and_confirm();
        zb_test_state.defer_binding_response = ZB_TRUE;

        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_BUSY);
        CHECK(f.handler.pending_response_process == 1);
        CHECK(zb_test_state.binding_callback != nullptr);

        f.complete_binding(ZB_FALSE);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_FAIL);
        CHECK(f.handler.fast_poll_deadline_ms == 7680);
        CHECK(f.handler.fast_poll_active);
        CHECK(zb_test_state.assertion_failures == 0);

        f.advance_and_fire(7680);
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_delayed_binding_after_timeout_keeps_admitted_response()
    {
        fixture f;
        f.start_and_confirm();
        zb_test_state.defer_binding_response = ZB_TRUE;

        // This response arrived while the original watchdog was registered.
        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_BUSY);
        CHECK(f.handler.pending_response_process == 1);

        // Watchdog dispatch does nothing while the response is pending.
        f.advance_and_fire(7680);
        CHECK(f.handler.pending_response_process == 1);
        CHECK(f.handler.active_response_window);
        CHECK(f.handler.fast_poll_active);
        CHECK(f.handler.fast_poll_deadline_ms == 7680);

        // Binding completion is not a new admission check. The admitted
        // response may extend fast polling after the original window closed.
        f.complete_binding(ZB_TRUE);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(f.handler.active_response_window);
        CHECK(f.handler.fast_poll_active);
        CHECK(f.handler.fast_poll_deadline_ms == 17680);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);
        CHECK(zb_test_state.start_fast_poll_calls == 2);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
        CHECK(zb_test_state.assertion_failures == 0);

        f.advance_and_fire(11000);
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_stop_during_pending_binding_ignores_success()
    {
        fixture f;
        f.start_and_confirm();
        zb_test_state.defer_binding_response = ZB_TRUE;

        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_BUSY);
        CHECK(f.handler.pending_response_process == 1);
        const auto start_calls = zb_test_state.start_fast_poll_calls;

        f.handler.stop();
        CHECK(!f.handler.active);
        f.complete_binding(ZB_TRUE);

        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.start_fast_poll_calls == start_calls);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(f.handler.in_flight_bind_check == 0);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_FAIL);
        CHECK(zb_test_state.assertion_failures == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_stop_during_pending_binding_ignores_failure()
    {
        fixture f;
        f.start_and_confirm();
        zb_test_state.defer_binding_response = ZB_TRUE;

        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_BUSY);
        CHECK(f.handler.pending_response_process == 1);
        const auto start_calls = zb_test_state.start_fast_poll_calls;

        f.handler.stop();
        f.complete_binding(ZB_FALSE);

        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.start_fast_poll_calls == start_calls);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(f.handler.in_flight_bind_check == 0);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_FAIL);
        CHECK(zb_test_state.assertion_failures == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_stop_restart_does_not_replay_pending_response()
    {
        fixture f;
        f.start_and_confirm();
        zb_test_state.defer_binding_response = ZB_TRUE;

        auto result = f.check_in_response(true, 40);
        CHECK(result.status == RET_BUSY);
        const auto start_calls = zb_test_state.start_fast_poll_calls;

        f.handler.stop();
        f.handler.start();
        CHECK(!f.handler.active);
        CHECK(f.handler.pending_start);

        f.complete_binding(ZB_TRUE);

        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.start_fast_poll_calls == start_calls);
        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(f.handler.pending_response_process == 0);
        CHECK(f.handler.in_flight_bind_check == 0);
        CHECK(zb_test_state.assertion_failures == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_stop_restart_cancels_extended_window()
    {
        fixture f;
        f.cluster.check_in_interval = 1;
        f.start_and_confirm(f.short_window_ms());
        f.check_successful_response(f.check_in_response(true, 40));
        f.advance_and_fire(300);
        CHECK(f.handler.pending_check_in);
        f.advance_and_fire(7380);
        CHECK(f.handler.active_response_window);

        f.handler.stop();
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.pending_check_in);
        CHECK(!f.handler.fast_poll_active);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        CHECK(zb_test_state.assertion_failures == 0);

        f.handler.start();
        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(zb_test_state.delayed_callback != nullptr);
        f.stop_and_drain_delayed_check_in();
    }

    void test_fast_poll_stop_releases_deferred_check_in()
    {
        fixture f;
        f.cluster.check_in_interval = 1;
        f.start_and_confirm(f.short_window_ms());
        f.check_successful_response(f.check_in_response(true, 40));
        f.advance_and_fire(300);
        CHECK(f.handler.pending_check_in);
        f.advance_and_fire(7380);
        CHECK(f.handler.active_response_window);

        auto result = f.fast_poll_stop();
        CHECK(result.status == RET_BUSY);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
        CHECK(!f.handler.active_response_window);
        CHECK(!f.handler.fast_poll_active);
        CHECK(!f.handler.pending_check_in);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
        CHECK(zb_test_state.delayed_callback != nullptr);
        CHECK(zb_test_state.pim_stop_without_start_calls == 0);
        f.stop_and_drain_delayed_check_in();
    }

    void test_alarm_scheduling_failures_fail_closed()
    {
        {
            fixture f;
            f.prepare_buffer();
            f.handler.start();
            f.complete_delayed(1);
            zb_test_state.schedule_alarm_result = RET_OVERFLOW;
            f.complete_send(RET_OK);
            CHECK(!f.handler.active_response_window);
            CHECK(!f.handler.fast_poll_active);
            CHECK(zb_test_state.pim_fast_poll_refcount == 0);
            CHECK(zb_test_state.start_fast_poll_calls == 0);
            CHECK(zb_test_state.assertion_failures == 0);
            f.stop_and_drain_delayed_check_in();
        }
        {
            fixture f;
            f.start_and_confirm();
            f.check_successful_response(f.check_in_response(true, 40));
            zb_test_state.schedule_alarm_result = RET_OVERFLOW;
            f.advance_and_fire(7680);
            CHECK(!f.handler.active_response_window);
            CHECK(!f.handler.fast_poll_active);
            CHECK(zb_test_state.pim_fast_poll_refcount == 0);
            CHECK(zb_test_state.assertion_failures == 0);
            f.stop_and_drain_delayed_check_in();
        }
    }
}

int main()
{
    test_multiple_responses_keep_longest_deadline();
    test_pending_check_in_waits_for_longest_window();
    test_late_response_cannot_extend_after_watchdog();
    test_binding_failure_releases_pending_response();
    test_delayed_binding_after_timeout_keeps_admitted_response();
    test_stop_during_pending_binding_ignores_success();
    test_stop_during_pending_binding_ignores_failure();
    test_stop_restart_does_not_replay_pending_response();
    test_stop_restart_cancels_extended_window();
    test_fast_poll_stop_releases_deferred_check_in();
    test_alarm_scheduling_failures_fail_closed();
    return failures == 0 ? 0 : 1;
}
