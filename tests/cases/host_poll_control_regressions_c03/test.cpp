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
            std::fprintf(stderr, "C-03 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)
}

struct dual_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc90, .handler = ^^dual_handler_t}]] dual_cluster_t
{
};

struct dual_handler_t
{
    dual_cluster_t &cluster;
    inline static int endpoint_init_calls = 0;
    inline static int fallback_init_calls = 0;
    inline static uint8_t endpoint_at_init = 0;

    void init()
    {
        ++fallback_init_calls;
    }

    void init(uint8_t ep)
    {
        ++endpoint_init_calls;
        endpoint_at_init = ep;
    }
};

struct ep_front_probe_t
{
    using ep_front_tag_t = void;
    void init(ep_front_probe_t &) {}
};

struct non_ep_front_probe_t
{
    void init(non_ep_front_probe_t &) {}
};

struct ep1_t
{
    zbm::zcl::poll_ctrl_auto_t poll_ctrl;
};

struct ep2_t
{
    dual_cluster_t dual;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xEAAD, .dev_ver = 1}]]
    ep1_t ep1;
    [[=zbm::ep_a{.ep = 2, .dev_id = 0xEAAD, .dev_ver = 1}]]
    ep2_t ep2;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}, .ep2 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

using poll_handler_t = zbm::zcl::poll_ctrl_impl::handler;
static_assert(zbm::cluster_handler_can_init_with_ep<poll_handler_t>);
static_assert(zbm::cluster_handler_can_init_with_ep<dual_handler_t>);
static_assert(zbm::cluster_handler_can_init<dual_handler_t>);
static_assert(zbm::cluster_handler_can_init_with_ep_front<ep_front_probe_t, ep_front_probe_t>);
static_assert(!zbm::cluster_handler_can_init_with_ep_front<non_ep_front_probe_t, non_ep_front_probe_t>);

int main()
{
    dual_handler_t::endpoint_init_calls = 0;
    dual_handler_t::fallback_init_calls = 0;
    dual_handler_t::endpoint_at_init = 0;
    zb_test_state = {};

    device.init();

    auto &poll_handler = device.ep<1>().handler<zbm::zcl::poll_ctrl_auto_t>();
    CHECK(poll_handler.ep == 1);
    CHECK(poll_handler.callback_on_check_in == nullptr);
    CHECK(zb_test_state.schedule_alarm_calls == 0);
    CHECK(zb_test_state.set_long_poll_interval_calls == 0);
    CHECK(zb_test_state.set_fast_poll_interval_calls == 0);
    CHECK(zb_test_state.set_fast_poll_timeout_calls == 0);

    // A handler with both overloads must use the endpoint-aware overload.
    CHECK(dual_handler_t::endpoint_init_calls == 1);
    CHECK(dual_handler_t::fallback_init_calls == 0);
    CHECK(dual_handler_t::endpoint_at_init == 2);

    return failures == 0 ? 0 : 1;
}
