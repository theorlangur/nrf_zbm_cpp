#include <meta>

#include <cstdio>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>
#include <nrfzbmcpp/impl/zbm_str.hpp>

enum class validator_enum_t : uint8_t
{
    zero = 0,
    one = 1,
};

struct [[=zbm::cluster_a{.id = 0xfc92}]] validator_cluster_t
{
    [[=zbm::attribute_a{.id = 0x30, .a = zbm::access_t::RW}]]
    zbm::str_t<4> str_value{};
    [[=zbm::attribute_a{.id = 0x31, .a = zbm::access_t::RW}]]
    zbm::bin_t<4> bin_value{};
    [[=zbm::attribute_a{.id = 0x32, .a = zbm::access_t::RW}]]
    zbm::str_buf_t<4> str_buf_value{};
    [[=zbm::attribute_a{.id = 0x33, .a = zbm::access_t::RW}]]
    zbm::octet_buf_t<4> octet_buf_value{};
    [[=zbm::attribute_a{.id = 0x34, .a = zbm::access_t::RW}]]
    zbm::bin_typed_t<uint32_t> bin_typed_value{};
    [[=zbm::attribute_a{.id = 0x35, .a = zbm::access_t::RW}]]
    zbm::bin_typed_array_t<uint16_t, 4> bin_typed_array_value{};
    [[=zbm::attribute_a{.id = 0x36, .a = zbm::access_t::RW}]]
    validator_enum_t enum_value{};
};

static validator_cluster_t validator_object{};
constexpr auto validator_ref = std::meta::reflect_object(validator_object);
using validator_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(validator_ref),
    std::meta::reflect_constant(^^validator_cluster_t)
}):];
static constexpr validator_desc_t validator_desc{};
constexpr auto validator_desc_ref = std::meta::reflect_object(validator_desc);

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "C-05 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    zb_ret_t validate(zb_uint16_t attribute, zb_uint8_t *value)
    {
        return zbm::on_cluster_check_value<validator_desc_ref, 1, 0>(attribute, 1, value);
    }

    void check_length_validator(zb_uint16_t attribute, uint8_t valid_max, uint8_t invalid)
    {
        uint8_t value[16]{};
        value[0] = 0;
        CHECK(validate(attribute, value) == RET_OK);
        value[0] = valid_max;
        CHECK(validate(attribute, value) == RET_OK);
        value[0] = invalid;
        CHECK(validate(attribute, value) == RET_ERROR);
    }

    void reset_additional_slots()
    {
        for (auto &slot : zbm::g_AdditionalClusterHandlers<0xfc92, zbm::role_t::Server, 1>.slots)
        {
            slot.ep = 0xff;
            slot.checker = nullptr;
            slot.cmd_handler = nullptr;
            slot.write_hook = nullptr;
        }
    }
}

int main()
{
    // str_t, bin_t, str_buf_t and octet_buf_t accept lengths below N and
    // reject the first length outside their validator boundary.
    check_length_validator(0x30, 3, 4);
    check_length_validator(0x31, 3, 4);
    check_length_validator(0x32, 3, 4);
    check_length_validator(0x33, 3, 4);

    uint8_t value[16]{};
    value[0] = 4;
    CHECK(validate(0x34, value) == RET_OK);
    value[0] = 3;
    CHECK(validate(0x34, value) == RET_ERROR);
    value[0] = 5;
    CHECK(validate(0x34, value) == RET_ERROR);

    // The typed array accepts whole uint16_t elements through its 8-byte
    // capacity, but rejects partial elements and over-capacity lengths.
    value[0] = 0;
    CHECK(validate(0x35, value) == RET_OK);
    value[0] = 8;
    CHECK(validate(0x35, value) == RET_OK);
    value[0] = 3;
    CHECK(validate(0x35, value) == RET_ERROR);
    value[0] = 9;
    CHECK(validate(0x35, value) == RET_ERROR);

    value[0] = 0;
    CHECK(validate(0x36, value) == RET_OK);
    value[0] = 1;
    CHECK(validate(0x36, value) == RET_OK);
    value[0] = 2;
    CHECK(validate(0x36, value) == RET_ERROR);
    value[0] = 0xff;
    CHECK(validate(0x36, value) == RET_ERROR);

    reset_additional_slots();
    value[0] = 0;
    // An endpoint without a dedicated checker is allowed.
    CHECK(zbm::on_cluster_check_value<validator_desc_ref, 1, 1>(0x30, 2, value) == RET_OK);

    auto *slot = zbm::g_AdditionalClusterHandlers<0xfc92, zbm::role_t::Server, 1>.add();
    CHECK(slot != nullptr);
    if (slot)
    {
        slot->ep = 2;
        slot->checker = nullptr;
        CHECK(zbm::on_cluster_check_value<validator_desc_ref, 1, 1>(0x30, 2, value) == RET_OK);
    }
    return failures == 0 ? 0 : 1;
}
