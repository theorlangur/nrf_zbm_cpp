#include <meta>

#include <array>
#include <cstdio>
#include <cstring>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>
#include <zcl/zb_zcl_poll_control.h>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-18 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    static zbm::zcl::poll_ctrl_auto_t registration_object{};
    constexpr auto registration_ref = std::meta::reflect_object(registration_object);
    using registration_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
        std::meta::reflect_constant(registration_ref),
        std::meta::reflect_constant(^^zbm::zcl::poll_ctrl_auto_t)
    }):];
    static constexpr registration_desc_t registration_desc{};
    constexpr auto registration_desc_ref = std::meta::reflect_object(registration_desc);
    constexpr auto validator_registration_check =
        zbm::cluster_impl::check_handler_for_validator_type<^^handler_t>();

    struct fixture
    {
        zbm::zcl::poll_ctrl_auto_t cluster{};
        handler_t handler{cluster};
        alignas(8) uint8_t buffer_storage[256]{};
        alignas(8) uint8_t tail_storage[256]{};
        alignas(8) uint8_t send_status_storage[sizeof(zb_zcl_command_send_status_t)]{};

        fixture()
        {
            handler.init(1);
            zb_test_state = {};
        }

        void prepare_buffer(zb_bufid_t id = 1)
        {
            zb_test_state.buffer_id = id;
            zb_test_state.buffer_begin = buffer_storage;
            zb_test_state.buffer_allocation_begin = buffer_storage;
            zb_test_state.buffer_param = tail_storage;
            zb_test_state.buffer_len = 0;
            zb_test_state.buffer_capacity = sizeof(buffer_storage);
            zb_test_state.buffer_data_offset = 0;
            zb_test_state.binding_exists = ZB_TRUE;
            std::memset(tail_storage, 0, sizeof(tail_storage));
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

        void check_drained()
        {
            CHECK(!handler.active);
            CHECK(!handler.pending_start);
            CHECK(handler.in_flight_check_in == 0);
            CHECK(handler.in_flight_bind_check == 0);
            CHECK(handler.in_flight_check_in_sent == 0);
            CHECK(zb_test_state.assertion_failures == 0);
        }
    };

    zb_ret_t validate_check_in(uint32_t value)
    {
        std::array<uint8_t, sizeof(value)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        return handler_t::validate_check_in_interval(raw.data());
    }

    zb_ret_t validate_fast_poll(uint16_t value)
    {
        std::array<uint8_t, sizeof(value)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        return handler_t::validate_fast_poll_timeout(raw.data());
    }

    zb_ret_t validate_long_poll(uint32_t value)
    {
        std::array<uint8_t, sizeof(value)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        return handler_t::validate_long_poll_interval(raw.data());
    }

    zb_ret_t validate_short_poll(uint16_t value)
    {
        std::array<uint8_t, sizeof(value)> raw{};
        std::memcpy(raw.data(), &value, sizeof(value));
        return handler_t::validate_short_poll_interval(raw.data());
    }

    zb_ret_t dispatch_check_value(zb_uint16_t attribute, zb_uint8_t *value)
    {
        return zbm::on_cluster_check_value<registration_desc_ref, 1, 0>(attribute, 1, value);
    }

    void test_validator_registration()
    {
        fixture f;
        f.cluster.check_in_interval = 100;
        f.cluster.long_poll_interval = 20;
        f.cluster.short_poll_interval = 2;
        f.cluster.fast_poll_timeout_max = 0;

        CHECK(validator_registration_check.valid);
        CHECK(validator_registration_check.validators == 4);
        CHECK(registration_desc_t::attributes_want_check() == 4);

        uint32_t check_in = 100;
        uint32_t long_poll = 20;
        uint16_t short_poll = 2;
        uint16_t fast_poll = 10;
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&check_in)) == RET_OK);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&long_poll)) == RET_OK);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_SHORT_POLL_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&short_poll)) == RET_OK);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_TIMEOUT_ID,
            reinterpret_cast<zb_uint8_t *>(&fast_poll)) == RET_OK);

        check_in = 19;
        long_poll = 101;
        short_poll = 0;
        fast_poll = 0;
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&check_in)) == RET_ERROR);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_LONG_POLL_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&long_poll)) == RET_ERROR);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_SHORT_POLL_INTERVAL_ID,
            reinterpret_cast<zb_uint8_t *>(&short_poll)) == RET_ERROR);
        CHECK(dispatch_check_value(ZB_ZCL_ATTR_POLL_CONTROL_FAST_POLL_TIMEOUT_ID,
            reinterpret_cast<zb_uint8_t *>(&fast_poll)) == RET_ERROR);
    }

    void test_validators()
    {
        fixture f;
        f.cluster.check_in_interval_min = 10;
        f.cluster.long_poll_interval = 5;
        CHECK(validate_check_in(ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE) == RET_OK);
        CHECK(validate_check_in(9) == RET_ERROR);
        CHECK(validate_check_in(10) == RET_OK);
        CHECK(validate_check_in(ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_MAX_VALUE + 1) == RET_ERROR);

        f.cluster.long_poll_interval = 20;
        CHECK(validate_check_in(19) == RET_ERROR);
        CHECK(validate_check_in(20) == RET_OK);
        CHECK(validate_check_in(ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE) == RET_OK);

        // Zero means that the library does not impose an additional maximum.
        f.cluster.fast_poll_timeout_max = ZB_ZCL_POLL_CONTROL_FAST_POLL_MAX_TIMEOUT_DEFAULT_VALUE;
        CHECK(validate_fast_poll(40) == RET_OK);
        CHECK(validate_fast_poll(0) == RET_ERROR);
        f.cluster.fast_poll_timeout_max = 20;
        CHECK(validate_fast_poll(20) == RET_OK);
        CHECK(validate_fast_poll(21) == RET_ERROR);
        CHECK(validate_fast_poll(0) == RET_ERROR);
    }

    void test_related_interval_validators()
    {
        fixture f;
        f.cluster.check_in_interval = 100;
        f.cluster.long_poll_interval = 20;
        f.cluster.short_poll_interval = 2;
        f.cluster.long_poll_interval_min = 0;

        CHECK(validate_long_poll(3) == RET_ERROR);
        CHECK(validate_long_poll(4) == RET_OK);
        CHECK(validate_long_poll(100) == RET_OK);
        CHECK(validate_long_poll(101) == RET_ERROR);
        CHECK(validate_long_poll(ZB_ZCL_POLL_CONTROL_LONG_POLL_INTERVAL_MAX_VALUE + 1) == RET_ERROR);

        f.cluster.long_poll_interval_min = 10;
        CHECK(validate_long_poll(9) == RET_ERROR);
        CHECK(validate_long_poll(10) == RET_OK);

        f.cluster.long_poll_interval_min = 0;
        f.cluster.short_poll_interval = 10;
        CHECK(validate_long_poll(9) == RET_ERROR);
        CHECK(validate_long_poll(10) == RET_OK);

        f.cluster.check_in_interval = ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE;
        f.cluster.short_poll_interval = 2;
        CHECK(validate_long_poll(4) == RET_OK);

        f.cluster.check_in_interval = 100;
        f.cluster.long_poll_interval = 20;
        f.cluster.short_poll_interval = 2;
        CHECK(validate_short_poll(0) == RET_ERROR);
        CHECK(validate_short_poll(1) == RET_OK);
        CHECK(validate_short_poll(20) == RET_OK);
        CHECK(validate_short_poll(21) == RET_ERROR);

        f.cluster.long_poll_interval = 0;
        CHECK(validate_short_poll(1) == RET_ERROR);
        f.cluster.long_poll_interval = 0xffff;
        CHECK(validate_short_poll(0xffff) == RET_OK);

        // Zero Check-in Interval disables the Check-in/Long Poll upper-bound
        // comparison, while the Short Poll lower bound still applies.
        f.cluster.check_in_interval = ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE;
        f.cluster.long_poll_interval = 20;
        f.cluster.short_poll_interval = 2;
        f.cluster.long_poll_interval_min = 0;
        CHECK(validate_long_poll(3) == RET_ERROR);

        // The reserved Long Poll value means unknown and must not impose a
        // Check-in Interval lower bound.
        f.cluster.check_in_interval = 100;
        f.cluster.long_poll_interval = zbm::zcl::kLongPollUndefined;
        CHECK(validate_long_poll(zbm::zcl::kLongPollUndefined) == RET_OK);
        CHECK(validate_check_in(20) == RET_OK);
    }

    void test_command_validation()
    {
        {
            fixture f;
            f.cluster.check_in_interval = 100;
            f.cluster.long_poll_interval = 20;
            f.cluster.short_poll_interval = 2;

            auto result = f.cluster.on_set_long_poll(101);
            CHECK(result.status == RET_INVALID_PARAMETER_1);
            CHECK(zbm::status_to_zcl_status(result.status) == ZB_ZCL_STATUS_INVALID_VALUE);
            CHECK(f.cluster.long_poll_interval == 20);
            CHECK(zb_test_state.set_long_poll_interval_calls == 0);
            CHECK(zb_test_state.nvram_write_calls == 0);

            result = f.cluster.on_set_long_poll(20);
            CHECK(result.status == RET_OK);
            CHECK(f.cluster.long_poll_interval == 20);
            CHECK(zb_test_state.set_long_poll_interval_calls == 1);
            CHECK(zb_test_state.nvram_write_calls == 1);
        }
        {
            fixture f;
            f.cluster.check_in_interval = 100;
            f.cluster.long_poll_interval = 20;
            f.cluster.short_poll_interval = 10;

            auto result = f.cluster.on_set_long_poll(5);
            CHECK(result.status == RET_INVALID_PARAMETER_1);
            CHECK(zbm::status_to_zcl_status(result.status) == ZB_ZCL_STATUS_INVALID_VALUE);
            CHECK(f.cluster.long_poll_interval == 20);
            CHECK(zb_test_state.set_long_poll_interval_calls == 0);
            CHECK(zb_test_state.nvram_write_calls == 0);
        }
        {
            fixture f;
            f.cluster.check_in_interval = 100;
            f.cluster.long_poll_interval = 20;
            f.cluster.short_poll_interval = 2;

            auto result = f.cluster.on_set_short_poll(0);
            CHECK(result.status == RET_INVALID_PARAMETER_1);
            CHECK(zbm::status_to_zcl_status(result.status) == ZB_ZCL_STATUS_INVALID_VALUE);
            CHECK(f.cluster.short_poll_interval == 2);
            CHECK(zb_test_state.set_fast_poll_interval_calls == 0);
            CHECK(zb_test_state.nvram_write_calls == 0);

            result = f.cluster.on_set_short_poll(21);
            CHECK(result.status == RET_INVALID_PARAMETER_1);
            CHECK(zbm::status_to_zcl_status(result.status) == ZB_ZCL_STATUS_INVALID_VALUE);
            CHECK(f.cluster.short_poll_interval == 2);
            CHECK(zb_test_state.set_fast_poll_interval_calls == 0);
            CHECK(zb_test_state.nvram_write_calls == 0);

            result = f.cluster.on_set_short_poll(20);
            CHECK(result.status == RET_OK);
            CHECK(f.cluster.short_poll_interval == 20);
            CHECK(zb_test_state.set_fast_poll_interval_calls == 1);
            CHECK(zb_test_state.nvram_write_calls == 1);
        }
    }

    void test_send_completion()
    {
        fixture f;
        f.cluster.check_in_interval = 10;
        f.prepare_buffer();
        f.handler.start();
        CHECK(f.handler.in_flight_check_in == 1);
        f.complete_delayed(1);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(f.handler.in_flight_bind_check == 0);
        CHECK(f.handler.in_flight_check_in_sent == 1);
        CHECK(zb_test_state.send_status_callback != nullptr);
        CHECK(zb_test_state.schedule_alarm_calls == 0);
        CHECK(zb_test_state.start_fast_poll_calls == 0);

        f.complete_send(RET_OK);
        CHECK(f.handler.in_flight_check_in_sent == 0);
        CHECK(zb_test_state.schedule_alarm_calls == 2);
        CHECK(zb_test_state.start_fast_poll_calls == 1);
        CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
        CHECK(zb_test_state.assertion_failures == 0);
    }

    void test_zero_interval_start_has_no_send()
    {
        fixture f;
        f.cluster.check_in_interval = ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE;
        f.prepare_buffer();
        f.handler.start();

        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.send_status_callback == nullptr);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(f.handler.in_flight_check_in_sent == 0);
        CHECK(zb_test_state.free_count == 0);
        CHECK(zb_test_state.schedule_alarm_calls == 0);
        CHECK(zb_test_state.start_fast_poll_calls == 0);
        CHECK(zb_test_state.set_fast_poll_timeout_calls == 0);
        CHECK(zb_test_state.zigbee_cancel_calls == 0);
        CHECK(zb_test_state.assertion_failures == 0);

        f.handler.stop();
        f.check_drained();
    }

    void test_failed_send_with_check_in()
    {
        fixture f;
        f.cluster.check_in_interval = 10;
        f.prepare_buffer();
        f.handler.start();
        f.complete_delayed(1);

        // ZBOSS accepts the callback-based send and reports the submission
        // failure later through zb_zcl_command_send_status_t.
        CHECK(zb_test_state.send_status_callback != nullptr);
        CHECK(f.handler.in_flight_check_in_sent == 1);
        CHECK(zb_test_state.schedule_alarm_calls == 0);
        f.complete_send(RET_ERROR);

        CHECK(zb_test_state.send_status_callback == nullptr);
        CHECK(f.handler.in_flight_check_in_sent == 0);
        CHECK(zb_test_state.free_count == 1);
        // A nonzero interval retains the normal next-check-in retry, but a
        // failed send must not enter fast polling or arm its watchdog.
        CHECK(zb_test_state.schedule_alarm_calls == 1);
        CHECK(zb_test_state.start_fast_poll_calls == 0);
        CHECK(zb_test_state.set_fast_poll_timeout_calls == 0);
        CHECK(zb_test_state.zigbee_cancel_calls == 0);
        CHECK(zb_test_state.assertion_failures == 0);

        f.handler.stop();
        f.check_drained();
    }

    void test_zero_interval_start_is_disabled()
    {
        fixture f;
        f.cluster.check_in_interval = ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE;
        f.prepare_buffer();
        f.handler.start();

        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.schedule_alarm_calls == 0);
        CHECK(zb_test_state.start_fast_poll_calls == 0);

        f.handler.stop();
        if (zb_test_state.delayed_callback)
            f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }

    void test_interval_change_delays_first_check_in()
    {
        fixture f;
        f.cluster.check_in_interval = 100;
        f.prepare_buffer();
        f.handler.hook_check_in_interval(1, 10);

        CHECK(f.handler.active);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.schedule_alarm_calls == 1);
        CHECK(zb_test_state.last_scheduled_timeout_bi == ZB_MILLISECONDS_TO_BEACON_INTERVAL(2500U));

        zb_test_advance_time(3000);
        zb_test_fire_due_alarms();
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(zb_test_state.delayed_callback != nullptr);

        f.handler.stop();
        if (zb_test_state.delayed_callback)
            f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }

    void test_delayed_restart_survives_in_flight_drain()
    {
        fixture f;
        f.cluster.check_in_interval = 10;
        f.prepare_buffer();
        zb_test_state.defer_binding_response = ZB_TRUE;
        f.handler.start();
        f.complete_delayed(1);
        CHECK(f.handler.in_flight_bind_check == 1);

        f.handler.hook_check_in_interval(1, 20);
        CHECK(f.handler.pending_start);
        CHECK(f.handler.pending_start_delayed);
        f.complete_binding(ZB_TRUE);

        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.schedule_alarm_calls == 1);
        CHECK(zb_test_state.last_scheduled_timeout_bi == ZB_MILLISECONDS_TO_BEACON_INTERVAL(5000U));

        f.handler.stop();
        if (zb_test_state.delayed_callback)
            f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }

    void test_delayed_buffer_final_stop()
    {
        fixture f;
        f.prepare_buffer();
        f.handler.start();
        f.handler.stop();
        f.handler.start();
        CHECK(f.handler.pending_start);
        f.handler.stop();
        CHECK(!f.handler.pending_start);

        f.complete_delayed(1);
        f.check_drained();
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.free_count == 1);
        CHECK(zb_test_state.next_out_buf == 1);
    }

    void test_delayed_buffer_pending_restart()
    {
        fixture f;
        f.prepare_buffer();
        f.handler.start();
        f.handler.stop();
        f.handler.start();
        CHECK(f.handler.pending_start);
        CHECK(zb_test_state.next_out_buf == 1);

        f.complete_delayed(1);
        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(zb_test_state.next_out_buf == 2);
        CHECK(zb_test_state.free_count == 1);
        CHECK(zb_test_state.binding_request_calls == 0);

        f.handler.stop();
        f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }

    void test_failed_allocation_retry_and_stale_completion()
    {
        {
            fixture f;
            f.handler.start();
            const auto allocations = zb_test_state.next_out_buf;
            f.complete_delayed(ZB_BUF_INVALID);
            CHECK(f.handler.active);
            CHECK(f.handler.in_flight_check_in == 1);
            CHECK(zb_test_state.next_out_buf == allocations + 1);
            CHECK(zb_test_state.assertion_failures == 0);

            f.handler.stop();
            f.complete_delayed(ZB_BUF_INVALID);
            f.check_drained();
            CHECK(zb_test_state.next_out_buf == allocations + 1);
        }
        {
            fixture f;
            f.handler.start();
            f.handler.stop();
            const auto allocations = zb_test_state.next_out_buf;
            f.complete_delayed(ZB_BUF_INVALID);
            f.check_drained();
            CHECK(zb_test_state.next_out_buf == allocations);
        }
    }

    void test_binding_stop_start()
    {
        fixture f;
        f.prepare_buffer();
        zb_test_state.defer_binding_response = ZB_TRUE;
        f.handler.start();
        f.complete_delayed(1);
        CHECK(f.handler.in_flight_bind_check == 1);
        CHECK(zb_test_state.binding_callback != nullptr);

        f.handler.stop();
        f.handler.start();
        CHECK(f.handler.pending_start);
        CHECK(zb_test_state.next_out_buf == 1);
        f.complete_binding(ZB_TRUE);

        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_bind_check == 0);
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(f.handler.in_flight_check_in_sent == 0);
        CHECK(zb_test_state.send_status_callback == nullptr);
        CHECK(zb_test_state.next_out_buf == 2);
        CHECK(zb_test_state.assertion_failures == 0);

        f.handler.stop();
        f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }

    void test_send_stop_start()
    {
        fixture f;
        f.cluster.check_in_interval = 10;
        f.prepare_buffer();
        f.handler.start();
        f.complete_delayed(1);
        CHECK(f.handler.in_flight_check_in_sent == 1);

        f.handler.stop();
        f.handler.start();
        CHECK(f.handler.pending_start);
        CHECK(zb_test_state.next_out_buf == 1);
        f.complete_send(RET_OK);

        CHECK(f.handler.active);
        CHECK(!f.handler.pending_start);
        CHECK(f.handler.in_flight_check_in_sent == 0);
        CHECK(f.handler.in_flight_check_in == 1);
        CHECK(zb_test_state.next_out_buf == 2);
        CHECK(zb_test_state.start_fast_poll_calls == 0);
        CHECK(zb_test_state.zigbee_cancel_calls == 0);
        CHECK(zb_test_state.assertion_failures == 0);

        f.handler.stop();
        f.complete_delayed(ZB_BUF_INVALID);
        f.check_drained();
    }
}

int main()
{
    test_validator_registration();
    test_validators();
    test_related_interval_validators();
    test_command_validation();
    test_send_completion();
    test_zero_interval_start_has_no_send();
    test_failed_send_with_check_in();
    test_zero_interval_start_is_disabled();
    test_interval_change_delays_first_check_in();
    test_delayed_restart_survives_in_flight_drain();
    test_delayed_buffer_final_stop();
    test_delayed_buffer_pending_restart();
    test_failed_allocation_retry_and_stale_completion();
    test_binding_stop_start();
    test_send_stop_start();
    return failures == 0 ? 0 : 1;
}
