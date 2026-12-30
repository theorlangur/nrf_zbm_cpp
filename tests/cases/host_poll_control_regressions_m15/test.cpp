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
            std::fprintf(stderr, "M-15 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)
}

void m15_callback(zb_uint8_t)
{
}

struct ep_t
{
    zbm::zcl::poll_ctrl_auto_t poll_ctrl;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xEAAD, .dev_ver = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr zbm::zcl::poll_ctrl_cfg_t cfg{.callback_on_check_in = m15_callback};

int main()
{
    device.init();
    zb_test_state = {};

    auto &ep = device.ep<1>();
    zbm::zcl::configure_poll_control<cfg>(ep);

    auto &handler = ep.handler<zbm::zcl::poll_ctrl_auto_t>();
    CHECK(handler.ep == 1);
    CHECK(handler.callback_on_check_in == m15_callback);
    // Startup is delayed; the non-sleepy path uses the cluster Long Poll value.
    CHECK(zb_test_state.next_out_buf == 0);
    CHECK(zb_test_state.schedule_alarm_calls == 1);
    CHECK(zb_test_state.set_long_poll_interval_calls == 1);
    CHECK(zb_test_state.long_poll_interval_ms == 5000);
    CHECK(zb_test_state.set_fast_poll_interval_calls == 1);
    CHECK(zb_test_state.fast_poll_interval_ms == 500);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.fast_poll_timeout_ms == 10000);
    CHECK(zb_test_state.assertion_failures == 0);

    return failures == 0 ? 0 : 1;
}
