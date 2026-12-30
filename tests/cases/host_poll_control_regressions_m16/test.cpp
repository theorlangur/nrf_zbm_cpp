#include <cstdio>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-16 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    zbm::zcl::poll_ctrl_auto_t cluster{};
    handler_t handler{cluster};
    alignas(8) uint8_t buffer_storage[128]{};
    alignas(8) uint8_t send_status_storage[sizeof(zb_zcl_command_send_status_t)]{};

    void complete_send()
    {
        CHECK(zb_test_state.send_status_callback != nullptr);
        if (!zb_test_state.send_status_callback)
            return;

        auto callback = zb_test_state.send_status_callback;
        const auto param = zb_test_state.send_status_param;
        zb_test_state.send_status_callback = nullptr;
        zb_test_state.buffer_id = param;
        zb_test_state.buffer_param = send_status_storage;
        auto *status = reinterpret_cast<zb_zcl_command_send_status_t *>(send_status_storage);
        status->status = RET_OK;
        callback(param);
    }

    void run_validated_check_in()
    {
        // Start a fresh cycle only after the previous send has completed.
        handler.stop();
        zb_test_state.delayed_callback = nullptr;
        zb_test_state.send_status_callback = nullptr;
        zb_test_state.buffer_id = 1;
        zb_test_state.buffer_begin = buffer_storage;
        zb_test_state.buffer_param = buffer_storage;
        zb_test_state.buffer_len = sizeof(buffer_storage);
        zb_test_state.binding_exists = ZB_TRUE;

        handler.start();
        CHECK(zb_test_state.delayed_callback != nullptr);
        if (zb_test_state.delayed_callback)
        {
            auto callback = zb_test_state.delayed_callback;
            zb_test_state.delayed_callback = nullptr;
            callback(zb_test_state.buffer_id);
        }
        complete_send();
    }
}

int main()
{
    handler.init(1);

    // A failed synchronous check-in save remains dirty and is retried by the
    // next successful binding/check-in path.
    zb_test_state = {};
    zb_test_state.nvram_write_result = RET_ERROR;
    handler.hook_check_in_interval(1, ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE);
    CHECK(cluster.check_in_interval == ZB_ZCL_POLL_CONTROL_CHECKIN_INTERVAL_NO_CHECK_IN_VALUE);
    CHECK(zb_test_state.nvram_write_calls == 1);

    // Re-enable a nonzero interval for the persistence retry path.
    cluster.check_in_interval = 100;
    zb_test_state.nvram_write_result = RET_OK;
    run_validated_check_in();
    CHECK(zb_test_state.nvram_write_calls == 2);

    // A successful retry cleared the dirty flag, so no write is requested by
    // the following check-in.
    zb_test_state.nvram_write_result = RET_ERROR;
    run_validated_check_in();
    CHECK(zb_test_state.nvram_write_calls == 2);

    // Scheduler failure marks the dataset dirty and reports the error through
    // the existing assertion path; the next check-in retries the save.
    zb_test_state = {};
    zb_test_state.schedule_callback_result = RET_OVERFLOW;
    handler.hook_fast_poll_timeout(1, 10);
    CHECK(zb_test_state.schedule_callback_calls == 1);
    CHECK(zb_test_state.assertion_failures == 1);
    CHECK(zb_test_state.nvram_write_calls == 0);

    zb_test_state.schedule_callback_result = RET_OK;
    zb_test_state.nvram_write_result = RET_OK;
    run_validated_check_in();
    CHECK(zb_test_state.nvram_write_calls == 1);

    // A successfully scheduled save is deferred. If that save fails, the
    // dirty flag is restored and the next check-in retries it.
    zb_test_state = {};
    handler.hook_fast_poll_timeout(1, 10);
    CHECK(zb_test_state.schedule_callback_calls == 1);
    CHECK(zb_test_state.scheduled_callback != nullptr);
    CHECK(zb_test_state.nvram_write_calls == 0);

    zb_test_state.nvram_write_result = RET_ERROR;
    zb_test_state.scheduled_callback(zb_test_state.scheduled_param);
    CHECK(zb_test_state.nvram_write_calls == 1);

    zb_test_state.nvram_write_result = RET_OK;
    run_validated_check_in();
    CHECK(zb_test_state.nvram_write_calls == 2);

    return failures == 0 ? 0 : 1;
}
