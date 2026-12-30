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
            std::fprintf(stderr, "PC-03 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using handler_t = zbm::zcl::poll_ctrl_impl::handler;

    struct fixture
    {
        zbm::zcl::poll_ctrl_auto_t cluster{};
        handler_t handler{cluster};
        alignas(8) uint8_t buffer_storage[512]{};
        alignas(8) uint8_t tail_storage[512]{};

        fixture()
        {
            handler.init(1);
            zb_test_state = {};
            cluster.check_in_interval = 100;
            cluster.long_poll_interval = 20;
            cluster.short_poll_interval = 2;
            cluster.fast_poll_timeout = 40;
        }

        void prepare_command()
        {
            std::memset(buffer_storage, 0, sizeof(buffer_storage));
            std::memset(tail_storage, 0, sizeof(tail_storage));
            zb_test_state.buffer_id = 1;
            zb_test_state.buffer_begin = buffer_storage;
            zb_test_state.buffer_allocation_begin = buffer_storage;
            zb_test_state.buffer_param = tail_storage;
            zb_test_state.buffer_len = 0;
            zb_test_state.buffer_capacity = sizeof(buffer_storage);
            zb_test_state.buffer_data_offset = 0;
            zb_test_state.binding_exists = ZB_TRUE;

            zb_zcl_parsed_hdr_t header{};
            header.addr_data.common_data.src_endpoint = 7;
            header.addr_data.common_data.dst_endpoint = 1;
            header.cluster_id = ZB_ZCL_CLUSTER_ID_POLL_CONTROL;
            header.cmd_id = ZB_ZCL_CMD_POLL_CONTROL_FAST_POLL_STOP_ID;
            header.seq_number = 0x42;
            header.disable_default_response = ZB_FALSE;
            std::memcpy(tail_storage, &header, sizeof(header));
        }

        zbm::cmd_handling_result_t stop(zb_bool_t bound = ZB_TRUE)
        {
            prepare_command();
            zb_test_state.binding_exists = bound;
            return cluster.on_fast_poll_stop(
                {reinterpret_cast<zb_zcl_parsed_hdr_t *>(tail_storage), zb_test_state.buffer_id});
        }

        void set_fast_poll(unsigned refcount)
        {
            handler.fast_poll_active = refcount != 0;
            zb_test_state.pim_fast_poll_refcount = refcount;
            zb_test_state.pim_in_fast_poll = refcount != 0;
        }

        void check_dispatch(zbm::cmd_handling_result_t result)
        {
            CHECK(result.status == RET_BUSY);
            CHECK(result.processed);
            CHECK(zb_test_state.finish_calls == 1);
            CHECK(zb_test_state.assertion_failures == 0);
        }
    };

    void test_not_started_is_failure()
    {
        fixture f;
        f.set_fast_poll(0);

        auto result = f.stop();
        f.check_dispatch(result);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_FAIL);
    }

    void test_other_client_keeps_fast_poll_is_failure()
    {
        fixture f;
        f.set_fast_poll(2);

        auto result = f.stop();
        f.check_dispatch(result);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_FAIL);
        CHECK(zb_test_state.pim_in_fast_poll == ZB_TRUE);
        CHECK(zb_test_state.pim_fast_poll_refcount == 1);
    }

    void test_stopped_is_success()
    {
        fixture f;
        f.set_fast_poll(1);

        auto result = f.stop();
        f.check_dispatch(result);
        CHECK(zb_test_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
        CHECK(zb_test_state.pim_fast_poll_refcount == 0);
    }

    void test_unbound_is_non_success()
    {
        fixture f;
        f.set_fast_poll(1);

        auto result = f.stop(ZB_FALSE);
        f.check_dispatch(result);
        CHECK(zb_test_state.finish_status != ZB_ZCL_STATUS_SUCCESS);
        CHECK(zb_test_state.stop_fast_poll_calls == 0);
    }
}

int main()
{
    test_not_started_is_failure();
    test_other_client_keeps_fast_poll_is_failure();
    test_stopped_is_success();
    test_unbound_is_non_success();
    return failures == 0 ? 0 : 1;
}
