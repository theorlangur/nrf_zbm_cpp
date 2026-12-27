#include <meta>

#include <array>
#include <cstdio>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>

namespace
{
    int failures = 0;
    int known_calls = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-01 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    zbm::cmd_handling_result_t known_handler()
    {
        ++known_calls;
        return {RET_OK, true};
    }
}

struct [[=zbm::cluster_a{.id = 0xfc93}]] command_cluster_t
{
    [[=zbm::cmd_in_a{0x10}]]
    zbm::cmd_handling_result_t (*on_known)() = &known_handler;
};

static constinit command_cluster_t command_object{};
constexpr auto command_ref = std::meta::reflect_object(command_object);
using command_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(command_ref),
    std::meta::reflect_constant(^^command_cluster_t)
}):];
static constexpr command_desc_t command_desc{};
constexpr auto command_desc_ref = std::meta::reflect_object(command_desc);

namespace
{
    zb_bool_t dispatch(uint8_t command_id, zb_zcl_parsed_hdr_t &header)
    {
        std::array<uint8_t, 1> wire{};
        zb_test_buffer_state = {};
        zb_test_buffer_state.id = 1;
        zb_test_buffer_state.begin = wire.data();
        zb_test_buffer_state.len = 0;
        zb_test_buffer_state.param = &header;

        header = {};
        header.addr_data.common_data.dst_endpoint = 7;
        header.cluster_id = 0xfc93;
        header.cmd_id = command_id;
        header.disable_default_response = ZB_FALSE;
        return zbm::on_cluster_cmd_handling<command_desc_ref, 7, 0>(1);
    }

    void reset_counters()
    {
        known_calls = 0;
        zb_test_buffer_state = {};
    }
}

int main()
{
    zb_zcl_parsed_hdr_t header{};

    reset_counters();
    auto processed = dispatch(0x10, header);
    CHECK(processed == ZB_TRUE);
    CHECK(known_calls == 1);
    CHECK(zb_test_buffer_state.finish_calls == 1);
    CHECK(zb_test_buffer_state.finish_status == ZB_ZCL_STATUS_SUCCESS);
    CHECK(zb_test_buffer_state.finish_buf == 1);

    reset_counters();
    processed = dispatch(0x77, header);
    CHECK(processed == ZB_TRUE);
    CHECK(known_calls == 0);
    CHECK(zb_test_buffer_state.finish_calls == 1);
    CHECK(zb_test_buffer_state.finish_status == ZB_ZCL_STATUS_UNSUP_CMD);
    CHECK(zb_test_buffer_state.finish_buf == 1);

    return failures == 0 ? 0 : 1;
}
