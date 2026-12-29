#include <cstdio>

#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-04 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    bool was_freed(zb_bufid_t buf)
    {
        for (unsigned i = 0; i < zb_test_state.free_count && i < 64; ++i)
            if (zb_test_state.freed[i] == buf)
                return true;
        return false;
    }

    zbm::zcl::poll_ctrl_auto_t cluster{};
    zbm::zcl::poll_ctrl_impl::handler handler{cluster};

    void run_stop(zb_ret_t no_response_result, zb_ret_t wait_result, zb_ret_t check_in_result)
    {
        zb_test_state = {};
        zb_test_state.cancel_results[0] = no_response_result;
        zb_test_state.cancel_params[0] = 1;
        zb_test_state.cancel_results[1] = wait_result;
        zb_test_state.cancel_params[1] = 0;
        zb_test_state.cancel_results[2] = check_in_result;
        zb_test_state.cancel_params[2] = 0x42;
        zb_test_state.cancel_override[0] = ZB_TRUE;
        zb_test_state.cancel_override[1] = ZB_TRUE;
        zb_test_state.cancel_override[2] = ZB_TRUE;

        handler.stop();

        CHECK(zb_test_state.cancel_calls == 3);
        CHECK(zb_test_state.cancel_callbacks[0] != nullptr);
        CHECK(zb_test_state.cancel_callbacks[1] != nullptr);
        CHECK(zb_test_state.cancel_callbacks[2] != nullptr);
        CHECK(zb_test_state.cancel_callbacks[0] != zb_test_state.cancel_callbacks[1]);
        CHECK(zb_test_state.cancel_callbacks[1] != zb_test_state.cancel_callbacks[2]);
        CHECK(zb_test_state.cancel_callbacks[0] != zb_test_state.cancel_callbacks[2]);
        // The first two cancellations reuse no_resp_param; the buffer output
        // for send_check_in must still have independent storage.
        CHECK(zb_test_state.cancel_param_ptrs[0] != zb_test_state.cancel_param_ptrs[2]);
        CHECK(!was_freed(1));
        CHECK(!was_freed(0));

        const unsigned expected_assertions =
            (no_response_result != RET_OK && no_response_result != RET_NOT_FOUND ? 1 : 0)
            + (wait_result != RET_OK && wait_result != RET_NOT_FOUND ? 1 : 0)
            + (check_in_result != RET_OK && check_in_result != RET_NOT_FOUND ? 1 : 0);
        CHECK(zb_test_state.assertion_failures == expected_assertions);

        if (check_in_result == RET_OK)
        {
            CHECK(zb_test_state.free_count == 1);
            CHECK(was_freed(0x42));
        }
        else
        {
            // RET_NOT_FOUND is accepted, but a failed cancellation owns no buffer.
            CHECK(zb_test_state.free_count == 0);
            CHECK(!was_freed(0x42));
        }
    }
}

int main()
{
    run_stop(RET_OK, RET_OK, RET_OK);
    run_stop(RET_NOT_FOUND, RET_NOT_FOUND, RET_NOT_FOUND);
    run_stop(RET_NOT_FOUND, RET_OK, RET_OK);
    run_stop(RET_OK, RET_NOT_FOUND, RET_NOT_FOUND);
    run_stop(RET_ERROR, RET_OK, RET_OK);
    run_stop(RET_OK, RET_ERROR, RET_ERROR);

    return failures == 0 ? 0 : 1;
}
