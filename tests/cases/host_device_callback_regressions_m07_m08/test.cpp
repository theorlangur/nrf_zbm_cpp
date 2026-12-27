#include <array>
#include <cstdint>
#include <cstdio>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_annotations.hpp>
#include <nrfzbmcpp/impl/zbm_handlers.hpp>

extern "C"
{
    void *zb_test_buffer_param = nullptr;
}

namespace
{
    constexpr zb_zcl_device_callback_id_e callback_id(unsigned value)
    {
        return static_cast<zb_zcl_device_callback_id_e>(value);
    }

    int failures = 0;
    int first_calls = 0;
    int second_calls = 0;
    int third_calls = 0;
    int filter_calls = 0;
    zb_ret_t first_status_at_entry = -1;
    zb_ret_t second_status_at_entry = -1;
    zb_ret_t third_status_at_entry = -1;
    zb_ret_t filter_status_at_entry = -1;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-07/M-08 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    void first_callback(zb_zcl_device_callback_param_t *param)
    {
        ++first_calls;
        first_status_at_entry = param->status;
    }

    void second_callback(zb_zcl_device_callback_param_t *param)
    {
        ++second_calls;
        second_status_at_entry = param->status;
    }

    void third_callback(zb_zcl_device_callback_param_t *param)
    {
        ++third_calls;
        third_status_at_entry = param->status;
    }

    void filter_callback(zb_zcl_device_callback_param_t *param)
    {
        ++filter_calls;
        filter_status_at_entry = param->status;
    }

    struct test_cluster_t;

    struct [[=zbm::cluster_a{.id = 0x1234}]] test_cluster_t
    {
        [[=zbm::attribute_a{.id = 1, .type = zbm::type_t::U16}]]
        std::uint16_t value;
    };

    struct test_ep_t
    {
        test_cluster_t cluster;
    };

    struct device_ctx_t
    {
        [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
        test_ep_t ep1;
    };

    constexpr auto filter_handler = zbm::on_set_attribute_value<&filter_callback>(
        ^^device_ctx_t::ep1, ^^test_cluster_t::value);

    // Deliberately sparse IDs with a nonzero minimum exercise rng.min indexing.
    constexpr zbm::cb_handler_t first_handler{
        .id = callback_id(10),
        .ep = std::meta::info{},
        .target = std::meta::info{},
        .handler = ^^first_callback,
    };
    constexpr zbm::cb_handler_t second_handler{
        .id = callback_id(12),
        .ep = std::meta::info{},
        .target = std::meta::info{},
        .handler = ^^second_callback,
    };
    constexpr zbm::cb_handler_t third_handler{
        .id = callback_id(14),
        .ep = std::meta::info{},
        .target = std::meta::info{},
        .handler = ^^third_callback,
    };

    static constexpr auto handlers = std::array{first_handler, second_handler, third_handler};
    static constexpr auto range_opt = zbm::details::get_cb_id_range(
        std::initializer_list<zbm::cb_handler_t>{first_handler, second_handler, third_handler});
    static_assert(range_opt.has_value());
    static constexpr auto range = *range_opt;
    static_assert(range.min == 10 && range.max == 14);
    static constexpr auto lookup = zbm::details::organize_cb_into_lookup<range, handlers>();
    static_assert(lookup.size() == 5);
    static_assert(lookup[1] == nullptr);
    static_assert(lookup[3] == nullptr);

    void reset_calls()
    {
        first_calls = 0;
        second_calls = 0;
        third_calls = 0;
        filter_calls = 0;
        first_status_at_entry = -1;
        second_status_at_entry = -1;
        third_status_at_entry = -1;
        filter_status_at_entry = -1;
    }

    zb_zcl_device_callback_param_t dispatch(unsigned id, zb_ret_t incoming_status)
    {
        zb_zcl_device_callback_param_t param{};
        param.device_cb_id = callback_id(id);
        param.endpoint = 1;
        param.status = incoming_status;
        zb_test_buffer_param = &param;
        zbm::tpl_device_cb<zbm::dev_cb_handlers_desc_t{},
            first_handler, second_handler, third_handler>(1);
        zb_test_buffer_param = nullptr;
        return param;
    }

    void check_no_dispatch(zb_zcl_device_callback_param_t const& param, zb_ret_t incoming_status)
    {
        CHECK(param.status == incoming_status);
        CHECK(first_calls == 0);
        CHECK(second_calls == 0);
        CHECK(third_calls == 0);
    }

    zb_zcl_device_callback_param_t dispatch_filtered(
        std::uint8_t endpoint, std::uint16_t cluster, std::uint16_t attribute,
        zb_ret_t incoming_status)
    {
        zb_zcl_device_callback_param_t param{};
        param.device_cb_id = ZB_ZCL_SET_ATTR_VALUE_CB_ID;
        param.endpoint = endpoint;
        param.status = incoming_status;
        param.cb_param.set_attr_value_param.cluster_id = cluster;
        param.cb_param.set_attr_value_param.attr_id = attribute;
        zb_test_buffer_param = &param;
        zbm::tpl_device_cb<zbm::dev_cb_handlers_desc_t{}, filter_handler>(1);
        zb_test_buffer_param = nullptr;
        return param;
    }
}

int main()
{
    // M-07: IDs outside the registered range retain the incoming status.
    reset_calls();
    check_no_dispatch(dispatch(9, 41), 41);
    check_no_dispatch(dispatch(15, 42), 42);

    // A registered ID is marked successful before its handler is invoked.
    reset_calls();
    auto matched = dispatch(10, 43);
    CHECK(matched.status == RET_OK);
    CHECK(first_calls == 1);
    CHECK(second_calls == 0);
    CHECK(third_calls == 0);
    CHECK(first_status_at_entry == RET_OK);

    // M-07: only a handler matching all filters may change the status.
    reset_calls();
    auto filtered = dispatch_filtered(1, 0x1234, 1, 51);
    CHECK(filtered.status == RET_OK);
    CHECK(filter_calls == 1);
    CHECK(filter_status_at_entry == RET_OK);

    reset_calls();
    auto wrong_endpoint = dispatch_filtered(2, 0x1234, 1, 52);
    CHECK(wrong_endpoint.status == 52);
    CHECK(filter_calls == 0);

    reset_calls();
    auto wrong_cluster = dispatch_filtered(1, 0x9999, 1, 53);
    CHECK(wrong_cluster.status == 53);
    CHECK(filter_calls == 0);

    reset_calls();
    auto wrong_attribute = dispatch_filtered(1, 0x1234, 2, 54);
    CHECK(wrong_attribute.status == 54);
    CHECK(filter_calls == 0);

    // M-08: gaps in the sparse lookup are null and do not dispatch.
    static_assert(lookup[1] == nullptr && lookup[3] == nullptr);
    reset_calls();
    check_no_dispatch(dispatch(11, 44), 44);
    check_no_dispatch(dispatch(13, 45), 45);

    // Both valid sparse entries dispatch to their own handlers.
    reset_calls();
    auto second = dispatch(12, 46);
    CHECK(second.status == RET_OK);
    CHECK(first_calls == 0);
    CHECK(second_calls == 1);
    CHECK(third_calls == 0);
    CHECK(second_status_at_entry == RET_OK);

    reset_calls();
    auto third = dispatch(14, 47);
    CHECK(third.status == RET_OK);
    CHECK(first_calls == 0);
    CHECK(second_calls == 0);
    CHECK(third_calls == 1);
    CHECK(third_status_at_entry == RET_OK);

    return failures == 0 ? 0 : 1;
}
