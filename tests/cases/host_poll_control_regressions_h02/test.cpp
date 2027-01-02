#include <meta>

#include <array>
#include <cstdio>
#include <span>
#include <string_view>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "H-02 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    consteval std::meta::info find_handler_method(std::string_view name)
    {
        for (auto member : std::meta::members_of(^^handler_t, std::meta::access_context::unchecked()))
            if (std::meta::has_identifier(member) && std::meta::identifier_of(member) == name)
                return member;
        return {};
    }

    constexpr auto check_in_response_cb = find_handler_method("on_check_in_response_cb");
    static_assert(check_in_response_cb != std::meta::info{});

    zbm::cmd_handling_result_t dispatch(handler_t &handler, std::array<uint8_t, 3> &raw)
    {
        return zbm::call_handler_method<check_in_response_cb, std::meta::type_of(check_in_response_cb)>(
            handler, std::span<uint8_t>{raw.data(), raw.size()});
    }

    void prepare_response_window(handler_t &handler)
    {
        zb_test_state = {};
        handler.active = true;
        handler.active_response_window = true;
        handler.fast_poll_active = true;
        handler.fast_poll_start_timestamp = 0;
        handler.fast_poll_deadline_ms = 1000;
        handler.last_fast_poll_duration_ms = 1000;
        handler.at_least_one_response_received = false;
        handler.pending_response_process = 1;
        // Directly dispatching the response callback represents a response
        // admitted while the original watchdog was registered.
        zb_test_state.get_alarm_override = ZB_TRUE;
        zb_test_state.get_alarm_result = RET_OK;
        zb_test_state.pim_fast_poll_refcount = 1;
        zb_test_state.pim_in_fast_poll = ZB_TRUE;
    }
}

int main()
{
    zbm::zcl::poll_ctrl_auto_t cluster{};
    handler_t handler{cluster};
    handler.init(1);

    prepare_response_window(handler);
    std::array<uint8_t, 3> explicit_timeout{1, 40, 0};
    auto result = dispatch(handler, explicit_timeout);
    CHECK(result.status == RET_OK);
    CHECK(result.processed);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.fast_poll_timeout_ms == 10000);
    CHECK(zb_test_state.start_fast_poll_calls == 1);
    CHECK(zb_test_state.start_fast_poll_param == 0);
    CHECK(zb_test_state.stop_fast_poll_calls == 1);
    CHECK(zb_test_state.pim_calls == 3);

    prepare_response_window(handler);
    cluster.fast_poll_timeout = 12;
    std::array<uint8_t, 3> cluster_default{1, 0, 0};
    result = dispatch(handler, cluster_default);
    CHECK(result.status == RET_OK);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.fast_poll_timeout_ms == 3000);
    CHECK(zb_test_state.start_fast_poll_calls == 1);
    CHECK(zb_test_state.stop_fast_poll_calls == 1);
    CHECK(zb_test_state.pim_calls == 3);

    prepare_response_window(handler);
    std::array<uint8_t, 3> do_not_start{0, 40, 0};
    result = dispatch(handler, do_not_start);
    CHECK(result.status == RET_OK);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 0);
    CHECK(zb_test_state.start_fast_poll_calls == 0);
    CHECK(zb_test_state.stop_fast_poll_calls == 1);
    CHECK(zb_test_state.pim_calls == 1);
    // The response window stays open; the watchdog is not cancelled here.
    CHECK(zb_test_state.zigbee_cancel_calls == 0);

    return failures == 0 ? 0 : 1;
}
