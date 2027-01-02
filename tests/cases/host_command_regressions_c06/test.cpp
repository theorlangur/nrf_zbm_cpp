#include <meta>

#include <array>
#include <cstdio>
#include <span>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>

namespace
{
    int failures = 0;
    int handler_calls = 0;
    bool received_start = false;
    uint16_t received_timeout = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-06 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    zbm::cmd_handling_result_t handle_response(bool start, uint16_t timeout)
    {
        ++handler_calls;
        received_start = start;
        received_timeout = timeout;
        return {RET_OK, true};
    }

    struct alignas(1) LargeValue
    {
        char bytes[16];
    };

    enum class TestEnum : uint8_t
    {
        Zero = 0,
        One = 1
    };

    void test_direct_extraction()
    {
        for (uint8_t wire_value : {uint8_t{0}, uint8_t{1}})
        {
            uint8_t wire = wire_value;
            zbm::cmd_to_arg_t args(&wire, 1, false);
            bool value = args.extract<bool>();
            CHECK(!args.error);
            CHECK(args.pData == &wire + 1);
            CHECK(args.dataLeft == 0);
            CHECK(value == (wire_value != 0));
        }

        for (uint8_t wire_value : {uint8_t{2}, uint8_t{255}})
        {
            uint8_t wire = wire_value;
            zbm::cmd_to_arg_t args(&wire, 1, false);
            bool value = args.extract<bool>();
            CHECK(args.error);
            CHECK(args.pData == &wire);
            CHECK(args.dataLeft == 0);
            CHECK(!value);
        }

        uint8_t wire = 0;
        zbm::cmd_to_arg_t empty(&wire, 0, false);
        bool value = empty.extract<bool>();
        CHECK(empty.error);
        CHECK(empty.pData == &wire);
        CHECK(empty.dataLeft == 0);
        CHECK(!value);

        for (uint8_t wire_value : {uint8_t{0}, uint8_t{1}})
        {
            uint8_t wire = wire_value;
            zbm::cmd_to_arg_t args(&wire, 1, false);
            TestEnum value = args.extract<TestEnum>();
            CHECK(!args.error);
            CHECK(args.pData == &wire + 1);
            CHECK(value == static_cast<TestEnum>(wire_value));
        }

        for (uint8_t wire_value : {uint8_t{2}, uint8_t{255}})
        {
            uint8_t wire = wire_value;
            zbm::cmd_to_arg_t args(&wire, 1, false);
            TestEnum value = args.extract<TestEnum>();
            CHECK(args.error);
            CHECK(args.pData == &wire);
            CHECK(args.dataLeft == 0);
            CHECK(value == TestEnum::Zero);
        }

        std::array<uint8_t, sizeof(LargeValue)> large_wire{};
        for (size_t i = 0; i < large_wire.size(); ++i)
            large_wire[i] = static_cast<uint8_t>(i);

        zbm::cmd_to_arg_t large_args(large_wire.data(), large_wire.size(), false);
        const LargeValue &large_value = large_args.extract<LargeValue>();
        CHECK(!large_args.error);
        CHECK(large_args.pData == large_wire.data() + large_wire.size());
        CHECK(large_args.dataLeft == 0);
        CHECK(large_value.bytes[0] == 0);
        CHECK(large_value.bytes[15] == 15);

        zbm::cmd_to_arg_t truncated(large_wire.data(), large_wire.size() - 1, false);
        const LargeValue &dummy = truncated.extract<LargeValue>();
        CHECK(truncated.error);
        CHECK(truncated.pData == large_wire.data());
        CHECK(truncated.dataLeft == 0);
        CHECK(dummy.bytes[0] == 0);
    }
}

struct [[=zbm::cluster_a{.id = 0xfc94}]] command_cluster_t
{
    [[=zbm::cmd_in_a{0x44}]]
    zbm::cmd_handling_result_t (*on_response)(bool, uint16_t) = &handle_response;
};

static constinit command_cluster_t command_object{};
constexpr auto command_ref = std::meta::reflect_object(command_object);
using command_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(command_ref),
    std::meta::reflect_constant(^^command_cluster_t)
}):];
static constexpr command_desc_t command_desc{};
constexpr auto command_desc_ref = std::meta::reflect_object(command_desc);
constexpr auto command_info = command_desc_t::cmd_info_t::cmd_in_info[0];
static_assert(command_desc_t::cmd_info_t::cmd_in_info.size() == 1);

namespace
{
    zbm::cmd_handling_result_t dispatch(std::span<uint8_t> wire)
    {
        zb_zcl_parsed_hdr_t header{};
        return zbm::call_cmd<command_ref, command_info>(1, &header, wire);
    }

    void reset_handler()
    {
        handler_calls = 0;
        received_start = false;
        received_timeout = 0;
    }

    void test_dispatch()
    {
        std::array<uint8_t, 3> valid{1, 0x40, 0x00};
        reset_handler();
        auto result = dispatch(valid);
        CHECK(result.status == RET_OK);
        CHECK(handler_calls == 1);
        CHECK(received_start);
        CHECK(received_timeout == 0x0040);

        std::array<uint8_t, 3> invalid_bool{2, 0x40, 0x00};
        reset_handler();
        result = dispatch(invalid_bool);
        CHECK(result.status == RET_ILLEGAL_REQUEST);
        CHECK(handler_calls == 0);

        std::array<uint8_t, 1> truncated{1};
        reset_handler();
        result = dispatch(truncated);
        CHECK(result.status == RET_ILLEGAL_REQUEST);
        CHECK(handler_calls == 0);

        reset_handler();
        result = dispatch(std::span<uint8_t>{});
        CHECK(result.status == RET_ILLEGAL_REQUEST);
        CHECK(handler_calls == 0);
    }
}

int main()
{
    test_direct_extraction();
    test_dispatch();
    return failures == 0 ? 0 : 1;
}
