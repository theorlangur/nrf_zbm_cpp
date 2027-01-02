#include <meta>

#include <array>
#include <cstdio>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>
#include <nrfzbmcpp/impl/zbm_str.hpp>

namespace
{
    int failures = 0;
    int u16_hook_calls = 0;
    int typed_hook_calls = 0;
    uint8_t hook_endpoint = 0;
    uint16_t decoded_u16 = 0;
    uint16_t typed_decoded_u16 = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-02 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    struct write_handler_t
    {
        static void hook_value(uint8_t endpoint, uint16_t value)
        {
            ++u16_hook_calls;
            hook_endpoint = endpoint;
            decoded_u16 = value;
        }

        static void hook_typed_value(uint8_t endpoint, zbm::bin_typed_t<uint16_t> value)
        {
            ++typed_hook_calls;
            hook_endpoint = endpoint;
            typed_decoded_u16 = static_cast<uint16_t>(value);
        }
    };
}

struct [[=zbm::cluster_a{.id = 0xfc91, .handler = ^^write_handler_t}]] write_cluster_t
{
    [[=zbm::attribute_a{.id = 0x20, .a = zbm::access_t::RW}]]
    uint16_t value{};

    [[=zbm::attribute_a{.id = 0x21, .a = zbm::access_t::RW}]]
    zbm::bin_typed_t<uint16_t> typed_value{};
};

static constinit write_cluster_t write_object{};
constexpr auto write_ref = std::meta::reflect_object(write_object);
using write_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(write_ref),
    std::meta::reflect_constant(^^write_cluster_t)
}):];
static constexpr write_desc_t write_desc{};
constexpr auto write_desc_ref = std::meta::reflect_object(write_desc);

int main()
{
    std::array<uint8_t, 2> u16_wire{0x33, 0x22};
    zbm::on_cluster_write_hook<write_desc_ref, 1, 0>(1, 0x20, u16_wire.data(), 0xabcd);
    CHECK(u16_hook_calls == 1);
    CHECK(typed_hook_calls == 0);
    CHECK(hook_endpoint == 1);
    CHECK(decoded_u16 == 0x2233);

    // A typed U16 value needs a length byte plus two data bytes. This wire
    // declares one data byte and is rejected before any hook invocation.
    u16_hook_calls = 0;
    typed_hook_calls = 0;
    hook_endpoint = 0;
    decoded_u16 = 0;
    typed_decoded_u16 = 0;
    std::array<uint8_t, 2> short_typed_wire{0x01, 0x33};
    zbm::on_cluster_write_hook<write_desc_ref, 1, 0>(
        1, 0x21, short_typed_wire.data(), 0xabcd);
    CHECK(u16_hook_calls == 0);
    CHECK(typed_hook_calls == 0);

    // The corresponding complete typed-U16 wire must still reach its hook.
    std::array<uint8_t, 3> typed_wire{0x02, 0x33, 0x22};
    zbm::on_cluster_write_hook<write_desc_ref, 1, 0>(1, 0x21, typed_wire.data(), 0xabcd);
    CHECK(u16_hook_calls == 0);
    CHECK(typed_hook_calls == 1);
    CHECK(hook_endpoint == 1);
    CHECK(typed_decoded_u16 == 0x2233);

    return failures == 0 ? 0 : 1;
}
