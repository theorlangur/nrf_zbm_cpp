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
            std::fprintf(stderr, "PC-08 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)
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

constexpr zbm::zcl::poll_ctrl_cfg_t cfg{
    .callback_on_check_in = nullptr,
    .sleepy_end_device = true,
    .long_poll_at_start = 2000,
    .start_awake_time = 30000,
};

int main()
{
    device.init();
    zb_test_state = {};

    auto &ep = device.ep<1>();
    auto &cluster = ep.cluster<zbm::zcl::poll_ctrl_auto_t>();
    cluster.long_poll_interval = 20;
    cluster.short_poll_interval = 4;
    cluster.fast_poll_timeout = 80;

    zbm::zcl::configure_poll_control<cfg>(ep);

    // The sleepy startup interval is deliberate. Check-in startup is delayed,
    // and the awake-period alarm is separate from that Check-in alarm.
    CHECK(zb_test_state.next_out_buf == 0);
    CHECK(zb_test_state.schedule_alarm_calls == 2);
    CHECK(zb_test_state.set_long_poll_interval_calls == 1);
    CHECK(zb_test_state.long_poll_interval_ms == 2000);
    CHECK(zb_test_state.set_fast_poll_interval_calls == 1);
    CHECK(zb_test_state.fast_poll_interval_ms == 1000);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.fast_poll_timeout_ms == 20000);

    // Advance past the beacon-rounded awake alarm deadline.
    zb_test_advance_time(31000);
    zb_test_fire_due_alarms();

    CHECK(zb_test_state.set_long_poll_interval_calls == 2);
    CHECK(zb_test_state.long_poll_interval_ms == 5000);
    CHECK(zb_test_state.set_fast_poll_interval_calls == 1);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 1);
    CHECK(zb_test_state.assertion_failures == 0);

    return failures == 0 ? 0 : 1;
}
