#include <cstdio>
#include <optional>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>
#include <zcl/zb_zcl_poll_control.h>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "PC-10 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    unsigned error_calls = 0;
    zb_ret_t error_status = RET_OK;
    std::optional<uint8_t> error_ep;
    std::optional<uint16_t> error_cluster;
    std::optional<uint16_t> error_attribute;

    void on_error(zb_ret_t status, std::optional<uint8_t> ep,
                  std::optional<uint16_t> cluster, std::optional<uint16_t> attribute)
    {
        ++error_calls;
        error_status = status;
        error_ep = ep;
        error_cluster = cluster;
        error_attribute = attribute;
    }

    struct fixture
    {
        zbm::zcl::poll_ctrl_auto_t cluster{};
        zbm::zcl::poll_ctrl_impl::handler handler{cluster};

        fixture()
        {
            handler.init(1);
            zb_test_state = {};
            error_calls = 0;
            error_status = RET_OK;
            error_ep.reset();
            error_cluster.reset();
            error_attribute.reset();
            cluster.check_in_interval = 100;
            cluster.long_poll_interval = 20;
            cluster.short_poll_interval = 2;
            cluster.fast_poll_timeout = 40;
        }
    };

    void check_error_context()
    {
        CHECK(error_calls == 1);
        CHECK(error_ep && *error_ep == 1);
        CHECK(error_cluster && *error_cluster == ZB_ZCL_CLUSTER_ID_POLL_CONTROL);
        CHECK(error_attribute &&
              *error_attribute == ZB_ZCL_ATTR_POLL_CONTROL_CHECKIN_INTERVAL_ID);
    }
}

int main()
{
    zbm::error error_api{};
    error_api.set_global_error_handler(&on_error);

    // A delayed output-buffer allocation failure is reported and is not
    // retried or hidden by the library.
    {
        fixture f;
        zb_test_state.next_out_buf = 0xfe;
        f.handler.start();

        CHECK(error_status == RET_NO_MEMORY);
        check_error_context();
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(zb_test_state.delayed_callback == nullptr);
        CHECK(zb_test_state.next_out_buf == 0xfe);
        CHECK(f.handler.active);
        f.handler.stop();
    }

    // Failure to schedule the next Check-in is also reported. There is no
    // automatic second scheduling attempt.
    {
        fixture f;
        zb_test_state.schedule_alarm_result = RET_OVERFLOW;
        f.handler.start(true);

        CHECK(error_status == RET_OVERFLOW);
        check_error_context();
        CHECK(zb_test_state.schedule_alarm_calls == 1);
        CHECK(f.handler.in_flight_check_in == 0);
        CHECK(f.handler.active);
        zb_test_fire_due_alarms();
        CHECK(zb_test_state.schedule_alarm_calls == 1);
        CHECK(error_calls == 1);
        f.handler.stop();
    }

    error_api.set_global_error_handler(zbm::error::global_error_handler_ext_t{});
    return failures == 0 ? 0 : 1;
}
