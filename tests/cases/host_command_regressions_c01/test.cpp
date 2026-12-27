#include <meta>

#include <array>
#include <cstdio>
#include <span>
#include <tuple>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>

namespace
{
    int failures = 0;
    int handler_calls = 0;
    uint8_t received_u8 = 0;
    uint16_t received_u16 = 0;
    uint16_t received_u16_second = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-01 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    zbm::cmd_handling_result_t handle_values(uint8_t a, uint16_t b, uint16_t c)
    {
        ++handler_calls;
        received_u8 = a;
        received_u16 = b;
        received_u16_second = c;
        return {RET_OK, true};
    }
}

struct [[=zbm::cluster_a{.id = 0xfc90}]] command_cluster_t
{
    [[=zbm::cmd_in_a{0x42}]]
    zbm::cmd_handling_result_t (*on_values)(uint8_t, uint16_t, uint16_t) = &handle_values;
};

static constinit command_cluster_t command_object{};
constexpr auto command_ref = std::meta::reflect_object(command_object);
using command_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(command_ref),
    std::meta::reflect_constant(^^command_cluster_t)
}):];
static constexpr command_desc_t command_desc{};
constexpr auto command_desc_ref = std::meta::reflect_object(command_desc);
static constexpr auto command_info = command_desc_t::cmd_info_t::cmd_in_info[0];
static_assert(command_desc_t::cmd_info_t::cmd_in_info.size() == 1);
static_assert(command_info.annotation.id == 0x42);

int main()
{
    zb_zcl_parsed_hdr_t header{};
    // U8 followed by two little-endian U16 arguments: five wire bytes total.
    std::array<uint8_t, 5> wire{0x01, 0x33, 0x22, 0x55, 0x44};

    auto result = zbm::call_cmd<command_ref, command_info>(
        1, &header, std::span<uint8_t>{wire.data(), wire.size()});
    CHECK(result.status == RET_OK);
    CHECK(result.processed);
    CHECK(handler_calls == 1);
    CHECK(received_u8 == 1);
    CHECK(received_u16 == 0x2233);
    CHECK(received_u16_second == 0x4455);

    handler_calls = 0;
    received_u8 = 0;
    received_u16 = 0;
    received_u16_second = 0;
    std::array<uint8_t, 4> truncated{0x01, 0x33, 0x22, 0x55};
    result = zbm::call_cmd<command_ref, command_info>(
        1, &header, std::span<uint8_t>{truncated.data(), truncated.size()});
    CHECK(result.status == RET_ILLEGAL_REQUEST);
    CHECK(result.processed);
    CHECK(handler_calls == 0);

    return failures == 0 ? 0 : 1;
}
