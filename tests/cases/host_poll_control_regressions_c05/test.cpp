#include <meta>

#include <cstdio>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-05 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    void on_check_in(zb_uint8_t)
    {
    }

    struct ep_t
    {
        [[=zbm::zcl::poll_ctrl_cfg_t{.callback_on_check_in = on_check_in}]]
        zbm::zcl::poll_ctrl_auto_t poll_ctrl;
    };

    struct device_ctx_t
    {
        [[=zbm::ep_a{.ep = 1, .dev_id = 0xEAAD, .dev_ver = 1}]]
        ep_t ep1;
    };

    static constinit device_ctx_t dev_ctx =
        zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
    using device_t = zbm::device_full_t<^^dev_ctx>;
    constinit static device_t device{};
}

int main()
{
    zb_test_state = {};
    device.init();

    auto &handler = device.ep<1>().handler<zbm::zcl::poll_ctrl_auto_t>();
    CHECK(handler.ep == 1);
    CHECK(handler.callback_on_check_in == on_check_in);
    CHECK(handler.in_flight_check_in == 0);
    CHECK(handler.in_flight_check_in_sent == 0);
    CHECK(zb_test_state.schedule_alarm_calls == 1);
    CHECK(zb_test_state.set_long_poll_interval_calls == 1);
    CHECK(zb_test_state.set_fast_poll_interval_calls == 1);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.assertion_failures == 0);

    return failures == 0 ? 0 : 1;
}
