#include <cstdio>

#include <nrfzbmcpp/tools/zbm_button_wake_factory_reset.hpp>

inline zbm::zcl::poll_ctrl_basic_t configured_poll_ctrl{};

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "H-03 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using cfg_t = zbm::tools::wake_factory_reset_hander_cfg_t;
    constexpr cfg_t default_cfg{};
    constexpr cfg_t configured_cfg{.pPollCtrl = &configured_poll_ctrl};
    static_assert(default_cfg.defaultLongPollInterval == 20);

    using default_handler_t = zbm::tools::wake_factory_reset_hander_t<default_cfg>;
    using configured_handler_t = zbm::tools::wake_factory_reset_hander_t<configured_cfg>;
}

int main()
{
    zb_test_state = {};
    default_handler_t::restore_long_poll_stop_turbo(0);
    CHECK(zb_test_state.turbo_leave_calls == 1);
    CHECK(zb_test_state.set_long_poll_interval_calls == 1);
    CHECK(zb_test_state.long_poll_interval_ms == 5000);

    zb_test_state = {};
    configured_poll_ctrl.long_poll_interval = 40;
    configured_handler_t::restore_long_poll_stop_turbo(0);
    CHECK(zb_test_state.turbo_leave_calls == 1);
    CHECK(zb_test_state.set_long_poll_interval_calls == 1);
    CHECK(zb_test_state.long_poll_interval_ms == 10000);

    return failures == 0 ? 0 : 1;
}
