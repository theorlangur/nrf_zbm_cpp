#include <meta>

#include <array>
#include <cstdio>
#include <type_traits>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_cluster.hpp>

namespace
{
    int failures = 0;
    int base_command_calls = 0;
    int additional_command_calls = 0;
    int checker_calls = 0;
    int write_calls = 0;

    zb_uint8_t additional_param = 0;
    zb_uint8_t additional_endpoint = 0;
    zb_uint16_t additional_cluster = 0;
    zb_uint8_t additional_command = 0;
    zb_uint16_t checker_attribute = 0;
    zb_uint8_t checker_endpoint = 0;
    zb_uint8_t *checker_value = nullptr;
    zb_uint8_t write_endpoint = 0;
    zb_uint16_t write_attribute = 0;
    zb_uint8_t *write_value = nullptr;
    zb_uint16_t write_manufacturer = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-03 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    zbm::cmd_handling_result_t base_command_handler()
    {
        ++base_command_calls;
        return {RET_OK, true};
    }

    zb_bool_t additional_command_handler(zb_uint8_t param)
    {
        ++additional_command_calls;
        additional_param = param;
        auto *header = ZB_BUF_GET_PARAM(param, zb_zcl_parsed_hdr_t);
        additional_endpoint = header->addr_data.common_data.dst_endpoint;
        additional_cluster = header->cluster_id;
        additional_command = header->cmd_id;
        return ZB_TRUE;
    }

    zb_ret_t additional_checker(zb_uint16_t attribute, zb_uint8_t endpoint, zb_uint8_t *value)
    {
        ++checker_calls;
        checker_attribute = attribute;
        checker_endpoint = endpoint;
        checker_value = value;
        return RET_OK;
    }

    void additional_write_hook(zb_uint8_t endpoint, zb_uint16_t attribute,
        zb_uint8_t *value, zb_uint16_t manufacturer)
    {
        ++write_calls;
        write_endpoint = endpoint;
        write_attribute = attribute;
        write_value = value;
        write_manufacturer = manufacturer;
    }
}

struct [[=zbm::cluster_a{.id = 0xfc94, .role = zbm::role_t::Server}]] slot_cluster_t
{
    [[=zbm::cmd_in_a{0x10}]]
    zbm::cmd_handling_result_t (*on_command)() = &base_command_handler;

    [[=zbm::attribute_a{.id = 0x40, .a = zbm::access_t::RW}]]
    uint16_t value{};
};

static constinit slot_cluster_t slot_object{};
constexpr auto slot_ref = std::meta::reflect_object(slot_object);
using slot_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(slot_ref),
    std::meta::reflect_constant(^^slot_cluster_t)
}):];
static constexpr slot_desc_t slot_desc{};
constexpr auto slot_desc_ref = std::meta::reflect_object(slot_desc);

namespace
{
    using additional_slots_t = zbm::reserved_array_additional_cluster_handlers_t<
        0xfc94, zbm::role_t::Server, 1>;
    using client_slots_t = zbm::reserved_array_additional_cluster_handlers_t<
        0xfc94, zbm::role_t::Client, 1>;
    using deeper_server_slots_t = zbm::reserved_array_additional_cluster_handlers_t<
        0xfc94, zbm::role_t::Server, 2>;
    static_assert(!std::is_same_v<additional_slots_t, client_slots_t>);
    static_assert(!std::is_same_v<additional_slots_t, deeper_server_slots_t>);

    void reset_slots()
    {
        for (auto &slot : zbm::g_AdditionalClusterHandlers<0xfc94, zbm::role_t::Server, 1>.slots)
        {
            slot.ep = 0xff;
            slot.checker = nullptr;
            slot.cmd_handler = nullptr;
            slot.write_hook = nullptr;
        }
    }

    additional_slots_t::storage_t *add_slot()
    {
        auto *slot = zbm::g_AdditionalClusterHandlers<0xfc94, zbm::role_t::Server, 1>.add();
        if (slot)
            slot->ep = 2;
        return slot;
    }

    void reset_recorders()
    {
        base_command_calls = 0;
        additional_command_calls = 0;
        checker_calls = 0;
        write_calls = 0;
        additional_param = 0;
        additional_endpoint = 0;
        additional_cluster = 0;
        additional_command = 0;
        checker_attribute = 0;
        checker_endpoint = 0;
        checker_value = nullptr;
        write_endpoint = 0;
        write_attribute = 0;
        write_value = nullptr;
        write_manufacturer = 0;
        zb_test_buffer_state = {};
    }

    zb_bool_t dispatch_additional(zb_zcl_parsed_hdr_t &header)
    {
        std::array<uint8_t, 1> wire{};
        zb_test_buffer_state = {};
        zb_test_buffer_state.id = 1;
        zb_test_buffer_state.begin = wire.data();
        zb_test_buffer_state.len = 0;
        zb_test_buffer_state.param = &header;

        header = {};
        header.addr_data.common_data.dst_endpoint = 2;
        header.cluster_id = 0xfc94;
        header.cmd_id = 0x10;
        header.disable_default_response = ZB_FALSE;
        return zbm::on_cluster_cmd_handling<slot_desc_ref, 1, 1>(1);
    }
}

int main()
{
    zb_zcl_parsed_hdr_t header{};
    uint8_t value[2]{0x33, 0x22};

    // A missing additional command slot is a clean ZBOSS fallback.
    reset_slots();
    reset_recorders();
    CHECK(dispatch_additional(header) == ZB_FALSE);
    CHECK(additional_command_calls == 0);
    CHECK(zb_test_buffer_state.finish_calls == 0);

    // A present slot with a null command handler is also a clean fallback.
    reset_slots();
    reset_recorders();
    auto *slot = add_slot();
    CHECK(slot != nullptr);
    if (slot)
        slot->cmd_handler = nullptr;
    CHECK(dispatch_additional(header) == ZB_FALSE);
    CHECK(additional_command_calls == 0);
    CHECK(zb_test_buffer_state.finish_calls == 0);

    // A valid command slot receives the original buffer and header values.
    reset_slots();
    reset_recorders();
    slot = add_slot();
    CHECK(slot != nullptr);
    if (slot)
        slot->cmd_handler = &additional_command_handler;
    CHECK(dispatch_additional(header) == ZB_TRUE);
    CHECK(additional_command_calls == 1);
    CHECK(additional_param == 1);
    CHECK(additional_endpoint == 2);
    CHECK(additional_cluster == 0xfc94);
    CHECK(additional_command == 0x10);
    CHECK(zb_test_buffer_state.finish_calls == 0);

    // Validator miss is an error; a present null checker allows the write.
    reset_slots();
    reset_recorders();
    CHECK(zbm::on_cluster_check_value<slot_desc_ref, 1, 1>(0x40, 2, value) == RET_ERROR);
    slot = add_slot();
    CHECK(slot != nullptr);
    if (slot)
    {
        slot->checker = nullptr;
        CHECK(zbm::on_cluster_check_value<slot_desc_ref, 1, 1>(0x40, 2, value) == RET_OK);
        slot->checker = &additional_checker;
        CHECK(zbm::on_cluster_check_value<slot_desc_ref, 1, 1>(0x40, 2, value) == RET_OK);
    }
    CHECK(checker_calls == 1);
    CHECK(checker_attribute == 0x40);
    CHECK(checker_endpoint == 2);
    CHECK(checker_value == value);

    // Missing and null write hooks are safe no-ops.
    reset_slots();
    reset_recorders();
    zbm::on_cluster_write_hook<slot_desc_ref, 1, 1>(2, 0x40, value, 0xabcd);
    CHECK(write_calls == 0);
    slot = add_slot();
    CHECK(slot != nullptr);
    if (slot)
        slot->write_hook = nullptr;
    zbm::on_cluster_write_hook<slot_desc_ref, 1, 1>(2, 0x40, value, 0xabcd);
    CHECK(write_calls == 0);

    // A valid write hook receives every original argument unchanged.
    reset_slots();
    reset_recorders();
    slot = add_slot();
    CHECK(slot != nullptr);
    if (slot)
        slot->write_hook = &additional_write_hook;
    zbm::on_cluster_write_hook<slot_desc_ref, 1, 1>(2, 0x40, value, 0xabcd);
    CHECK(write_calls == 1);
    CHECK(write_endpoint == 2);
    CHECK(write_attribute == 0x40);
    CHECK(write_value == value);
    CHECK(write_manufacturer == 0xabcd);

    return failures == 0 ? 0 : 1;
}
