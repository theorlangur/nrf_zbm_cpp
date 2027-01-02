#include <meta>
#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>

#ifndef ZB_ZCL_POWER_CONFIG_CLUSTER_REVISION_DEFAULT
#define ZB_ZCL_POWER_CONFIG_CLUSTER_REVISION_DEFAULT 1
#endif

#include <nrfzbmcpp/zcl/zbm_zcl_power_config_tools.hpp>

#include <array>
#include <atomic>
#include <cstdio>
#include <type_traits>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "battery check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(...) check((__VA_ARGS__), __LINE__)

    struct test_ep_t
    {
        std::array<uint8_t, 2> values{};
        int set_calls = 0;

        template<std::meta::info Attr, class T>
        void set(T value)
        {
            if (set_calls < 2)
                values[set_calls] = static_cast<uint8_t>(value);
            ++set_calls;
        }
    };

    constexpr auto sync_cfg = zbm::zcl::battery_cfg_t{
        .battery_adc_channel = 0,
        .maxBatteryVoltage = 3600,
        .minBatteryVoltage = 1700,
        .with_regulators = false,
        .disconnect_adc = false,
        .different_thread = false
    };
    constexpr auto async_cfg = zbm::zcl::battery_cfg_t{
        .battery_adc_channel = 0,
        .maxBatteryVoltage = 3600,
        .minBatteryVoltage = 1700,
        .with_regulators = false,
        .disconnect_adc = false,
        .different_thread = true
    };

    using sync_block_t = zbm::zcl::battery_measurements_block_t<sync_cfg, test_ep_t>;
    using async_block_t = zbm::zcl::battery_measurements_block_t<async_cfg, test_ep_t>;
    static_assert(std::is_same_v<sync_block_t::measure_voltage_t, int32_t>);
    static_assert(std::is_same_v<async_block_t::measure_voltage_t, std::atomic<int32_t>>);

    device dev{"test"};
    adc_dt_spec channels[1]{{&dev}};

    void reset_mocks()
    {
        test_zephyr::sequence_init_result = RET_OK;
        test_zephyr::read_result = RET_OK;
        test_zephyr::convert_result = RET_OK;
        test_zephyr::setup_result = RET_OK;
        test_zephyr::ready_result = 1;
        test_zephyr::raw_value = 0;
        test_zephyr::converted_value = 0;
        test_zephyr::conversion_calls = 0;
        zb_test_state = {};
    }

    void reset_ep(test_ep_t &ep)
    {
        ep.values = {};
        ep.set_calls = 0;
    }

    void check_error(const std::expected<int32_t, int> &result, int expected_error)
    {
        CHECK(!result.has_value());
        if (!result)
            CHECK(result.error() == expected_error);
    }

    void test_setup(sync_block_t &block)
    {
        sync_block_t::g_Battery = nullptr;

        reset_mocks();
        test_zephyr::ready_result = 0;
        CHECK(block.setup() == -1);
        CHECK(sync_block_t::g_Battery == nullptr);

        reset_mocks();
        test_zephyr::setup_result = -5;
        CHECK(block.setup() == -5);
        CHECK(sync_block_t::g_Battery == nullptr);

        reset_mocks();
        CHECK(block.setup() == 0);
        CHECK(sync_block_t::g_Battery == &block);
        CHECK(block.setup() == -1);
        sync_block_t::g_Battery = nullptr;
    }

    void test_sync_updates(sync_block_t &block, test_ep_t &ep)
    {
        block.last_measured_voltage = 0;

        reset_mocks();
        reset_ep(ep);
        test_zephyr::sequence_init_result = RET_ERROR;
        check_error(block.update(), RET_ERROR);
        CHECK(ep.set_calls == 0);
        CHECK(block.last_measured_voltage == 0);

        reset_mocks();
        reset_ep(ep);
        test_zephyr::read_result = RET_ERROR;
        check_error(block.update(), RET_ERROR);
        CHECK(ep.set_calls == 0);
        CHECK(test_zephyr::conversion_calls == 0);

        reset_mocks();
        reset_ep(ep);
        test_zephyr::raw_value = 123;
        test_zephyr::converted_value = 2500;
        auto baseline = block.update();
        CHECK(baseline.has_value());
        if (baseline)
            CHECK(*baseline == 2500);
        CHECK(block.last_measured_voltage == 2500);
        CHECK(ep.set_calls == 2);
        CHECK(ep.values[0] == 25);
        CHECK(ep.values[1] == 84);

        reset_mocks();
        reset_ep(ep);
        test_zephyr::convert_result = RET_ERROR;
        check_error(block.update(), RET_ERROR);
        CHECK(block.last_measured_voltage == 2500);
        CHECK(ep.set_calls == 0);

        reset_mocks();
        reset_ep(ep);
        test_zephyr::raw_value = 123;
        test_zephyr::converted_value = 4000;
        auto clamped = block.update();
        CHECK(clamped.has_value());
        if (clamped)
            CHECK(*clamped == 3600);
        CHECK(block.last_measured_voltage == 3600);
        CHECK(ep.set_calls == 2);
        CHECK(ep.values[0] == 36);
        CHECK(ep.values[1] == 200);
    }

    void test_async_updates(async_block_t &block, test_ep_t &ep)
    {
        block.g_Battery = &block;
        block.last_measured_voltage = 0;
        reset_mocks();
        reset_ep(ep);
        test_zephyr::raw_value = 123;
        test_zephyr::converted_value = 2500;

        auto result = block.update();
        CHECK(result.has_value());
        if (result)
            CHECK(*result == 2500);
        CHECK(block.last_measured_voltage.load() == 2500);
        CHECK(zb_test_state.schedule_callback_calls == 1);
        CHECK(zb_test_state.scheduled_callback != nullptr);
        CHECK(ep.set_calls == 0);

        if (zb_test_state.scheduled_callback)
            zb_test_state.scheduled_callback(zb_test_state.scheduled_param);
        CHECK(ep.set_calls == 2);
        CHECK(ep.values[0] == 25);
        CHECK(ep.values[1] == 84);

        reset_mocks();
        reset_ep(ep);
        test_zephyr::converted_value = 2500;
        zb_test_state.schedule_callback_result = RET_OVERFLOW;
        auto overflow_result = block.update();
        CHECK(overflow_result.has_value());
        if (overflow_result)
            CHECK(*overflow_result == 2500);
        CHECK(block.last_measured_voltage.load() == 2500);
        CHECK(zb_test_state.schedule_callback_calls == 1);
        CHECK(zb_test_state.scheduled_callback == nullptr);
        CHECK(ep.set_calls == 0);
    }
}

int main()
{
    test_ep_t sync_ep;
    test_ep_t async_ep;
    sync_block_t sync{sync_ep, channels, nullptr, nullptr, 0};
    async_block_t async{async_ep, channels, nullptr, nullptr, 0};

    test_setup(sync);
    test_sync_updates(sync, sync_ep);
    test_async_updates(async, async_ep);
    return failures == 0 ? 0 : 1;
}
