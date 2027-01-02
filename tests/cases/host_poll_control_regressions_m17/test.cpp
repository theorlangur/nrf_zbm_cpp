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
            std::fprintf(stderr, "M-17 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    zbm::zcl::poll_ctrl_auto_t cluster{};
    handler_t handler{cluster};
    alignas(8) uint8_t buffer_storage[256]{};
    alignas(8) uint8_t tail_storage[256]{};

    void reset_handler_state()
    {
        handler.active = false;
        handler.pending_start = false;
        handler.active_response_window = false;
        handler.pending_check_in = false;
        handler.at_least_one_response_received = false;
        handler.fast_poll_active = false;
        handler.fast_poll_start_timestamp = 0;
        handler.fast_poll_deadline_ms = 0;
        handler.last_fast_poll_duration_ms = 0;
        handler.pending_response_process = 0;
        handler.in_flight_check_in = 0;
        handler.in_flight_bind_check = 0;
        handler.in_flight_check_in_sent = 0;
    }

    void prepare_fast_poll()
    {
        handler.fast_poll_active = true;
        handler.fast_poll_start_timestamp = 0;
        handler.fast_poll_deadline_ms = 7680;
        handler.last_fast_poll_duration_ms = 7680;
        zb_test_state.pim_fast_poll_refcount = 1;
        zb_test_state.pim_in_fast_poll = ZB_TRUE;
    }

    zb_zcl_parsed_hdr_t make_header(zb_uint8_t command)
    {
        zb_zcl_parsed_hdr_t header{};
        header.addr_data.common_data.src_endpoint = 7;
        header.addr_data.common_data.dst_endpoint = 7;
        header.cluster_id = ZB_ZCL_CLUSTER_ID_POLL_CONTROL;
        header.cmd_id = command;
        header.seq_number = 0x42;
        header.disable_default_response = ZB_FALSE;
        return header;
    }

    zb_zcl_parsed_hdr_t prepare_buffer(const uint8_t *payload, std::size_t payload_size,
                                       zb_uint8_t command, std::size_t data_offset)
    {
        zb_test_state = {};
        reset_handler_state();
        std::memset(buffer_storage, 0, sizeof(buffer_storage));
        std::memset(tail_storage, 0, sizeof(tail_storage));

        auto header = make_header(command);
        zb_test_state.buffer_id = 1;
        zb_test_state.buffer_allocation_begin = buffer_storage;
        zb_test_state.buffer_begin = buffer_storage + data_offset;
        zb_test_state.buffer_data_offset = data_offset;
        zb_test_state.buffer_capacity = sizeof(buffer_storage);
        zb_test_state.buffer_len = payload_size;
        zb_test_state.buffer_param = tail_storage;
        zb_test_state.binding_exists = ZB_TRUE;

        if (payload_size != 0)
            std::memcpy(buffer_storage + data_offset, payload, payload_size);
        std::memcpy(tail_storage, &header, sizeof(header));
        return header;
    }

    void check_prepared(const zb_zcl_parsed_hdr_t &header, const uint8_t *payload,
                        std::size_t payload_size)
    {
        CHECK(zb_test_state.buffer_len == sizeof(zb_zcl_parsed_hdr_t) + payload_size);
        auto *begin = static_cast<uint8_t *>(zb_test_state.buffer_begin);
        CHECK(begin != nullptr);
        if (begin != nullptr)
        {
            CHECK(std::memcmp(begin, &header, sizeof(header)) == 0);
            if (payload_size != 0)
                CHECK(std::memcmp(begin + sizeof(header), payload, payload_size) == 0);
        }

        CHECK(zb_test_state.binding_request_calls == 1);
        CHECK(zb_test_state.binding_request.src_endpoint == 7);
        CHECK(zb_test_state.binding_request.cluster_id == ZB_ZCL_CLUSTER_ID_POLL_CONTROL);
        CHECK(zb_test_state.finish_calls == 1);
        CHECK(zb_test_state.finish_buf == zb_test_state.buffer_id);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
        CHECK(zb_test_state.finish_header.seq_number == header.seq_number);
        CHECK(zb_test_state.assertion_failures == 0);
    }

    void run_check_in(std::size_t data_offset)
    {
        std::array<uint8_t, 3> payload{1, 40, 0};
        auto header = prepare_buffer(payload.data(), payload.size(),
                                     ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID, data_offset);
        prepare_fast_poll();
        handler.active = true;
        handler.active_response_window = true;
        // The response arrives while the original watchdog is registered.
        zb_test_state.get_alarm_override = ZB_TRUE;
        zb_test_state.get_alarm_result = RET_OK;
        auto result = cluster.on_check_in_response(
            {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});

        CHECK(result.status == RET_BUSY);
        CHECK(result.processed);
        CHECK(zb_test_state.start_fast_poll_calls == 1);
        CHECK(zb_test_state.fast_poll_timeout_ms == 10000);
        check_prepared(header, payload.data(), payload.size());
    }

    void run_fast_poll_stop(std::size_t data_offset)
    {
        std::array<uint8_t, 1> unused{};
        auto header = prepare_buffer(unused.data(), 0,
                                     ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID, data_offset);
        prepare_fast_poll();
        auto result = cluster.on_fast_poll_stop(
            {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});

        CHECK(result.status == RET_BUSY);
        CHECK(result.processed);
        CHECK(zb_test_state.stop_fast_poll_calls == 1);
        check_prepared(header, unused.data(), 0);
    }

    void run_invalid_lengths()
    {
        std::array<uint8_t, 4> payload{1, 2, 3, 4};
        prepare_buffer(payload.data(), 2, ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID, 32);
        auto result = cluster.on_check_in_response(
            {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        CHECK(result.status == RET_ERROR);
        CHECK(result.processed);
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.finish_calls == 0);
        CHECK(zb_test_state.buffer_len == 2);

        prepare_buffer(payload.data(), 4, ZB_ZCL_CMD_POLL_CONTROL_CHECK_IN_RESPONSE_ID, 32);
        result = cluster.on_check_in_response(
            {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        CHECK(result.status == RET_ERROR);
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.finish_calls == 0);
        CHECK(zb_test_state.buffer_len == 4);

        prepare_buffer(payload.data(), 1, ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID, 32);
        result = cluster.on_fast_poll_stop(
            {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        CHECK(result.status == RET_ERROR);
        CHECK(result.processed);
        CHECK(zb_test_state.binding_request_calls == 0);
        CHECK(zb_test_state.finish_calls == 0);
        CHECK(zb_test_state.buffer_len == 1);
    }
}

int main()
{
    static_assert(sizeof(zb_zcl_poll_control_check_in_res_t) == 3,
                  "Check-In Response payload must be three bytes");

    handler.init(7);
    run_check_in(32);
    run_check_in(4);
    run_fast_poll_stop(32);
    run_fast_poll_stop(4);
    run_invalid_lengths();

    return failures == 0 ? 0 : 1;
}
