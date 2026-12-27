#include <meta>
#include <cstdint>
#include <cstdio>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_persist.hpp>

namespace
{
    int failures = 0;
    int fake_save_calls = 0;
    zb_ret_t fake_save_result = RET_OK;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-13 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    zb_ret_t fake_save(zbm::nvram_dataset_t)
    {
        ++fake_save_calls;
        return fake_save_result;
    }

    struct device_ctx_t
    {
        [[=zbm::persist_a{.dataset = zbm::nvram_dataset_t::App1}]]
        std::uint8_t value{};
    };

    static constinit device_ctx_t dev_ctx{};
    using persistence_t = zbm::nvram_persistence_t<^^dev_ctx>;

    void reset_state()
    {
        using namespace zbm::persist_impl;
        g_DirtyMask = 0;
        g_UsedDataSets = dataset_bit(zbm::nvram_dataset_t::App1);
        g_DebounceWindowMs = 100;
        g_DatasetSaveFn = &fake_save;

        fake_save_calls = 0;
        fake_save_result = RET_OK;
        zbm_test_schedule_alarm_result = RET_OK;
        zbm_test_schedule_alarm_cancel_result = RET_OK;
        zbm_test_nvram_write_dataset_result = RET_OK;
        zbm_test_schedule_alarm_calls = 0;
        zbm_test_schedule_alarm_cancel_calls = 0;
        zbm_test_nvram_write_dataset_calls = 0;
    }

    void check_unused_dataset_request()
    {
        reset_state();
        zbm::persist_impl::request_save_debounced(zbm::nvram_dataset_t::App2);
        CHECK(zbm::persist_impl::g_DirtyMask == 0);
        CHECK(zbm_test_schedule_alarm_calls == 0);
        CHECK(zbm_test_schedule_alarm_cancel_calls == 0);
    }

    void check_cancel_not_found()
    {
        reset_state();
        zbm_test_schedule_alarm_cancel_result = RET_NOT_FOUND;
        zbm::persist_impl::request_save_debounced(zbm::nvram_dataset_t::App1);
        CHECK(zbm::persist_impl::g_DirtyMask == zbm::persist_impl::dataset_bit(zbm::nvram_dataset_t::App1));
        CHECK(zbm_test_schedule_alarm_cancel_calls == 1);
        CHECK(zbm_test_schedule_alarm_calls == 1);
    }

    void check_schedule_failure_saves_immediately()
    {
        reset_state();
        zbm_test_schedule_alarm_cancel_result = RET_NOT_FOUND;
        zbm_test_schedule_alarm_result = RET_OVERFLOW;
        zbm::persist_impl::request_save_debounced(zbm::nvram_dataset_t::App1);
        CHECK(fake_save_calls == 1);
        CHECK(zbm::persist_impl::g_DirtyMask == 0);
        CHECK(zbm_test_schedule_alarm_calls == 1);
    }

    void check_timeout_failure_rearms()
    {
        reset_state();
        zbm::persist_impl::g_DirtyMask = zbm::persist_impl::dataset_bit(zbm::nvram_dataset_t::App1);
        fake_save_result = RET_ERROR;
        zbm::persist_impl::on_debounce_timeout(0);
        CHECK(fake_save_calls == 1);
        CHECK(zbm::persist_impl::g_DirtyMask == zbm::persist_impl::dataset_bit(zbm::nvram_dataset_t::App1));
        CHECK(zbm_test_schedule_alarm_cancel_calls == 1);
        CHECK(zbm_test_schedule_alarm_calls == 1);
    }

    void check_explicit_save_dirty_bits()
    {
        reset_state();
        zbm_test_nvram_write_dataset_result = RET_ERROR;
        CHECK(persistence_t::save(zbm::nvram_dataset_t::App1) == RET_ERROR);
        CHECK(zbm::persist_impl::g_DirtyMask == zbm::persist_impl::dataset_bit(zbm::nvram_dataset_t::App1));
        CHECK(zbm_test_nvram_write_dataset_calls == 1);

        reset_state();
        zbm_test_nvram_write_dataset_result = RET_ERROR;
        CHECK(persistence_t::save(zbm::nvram_dataset_t::App2) == RET_ERROR);
        CHECK(zbm::persist_impl::g_DirtyMask == 0);
        CHECK(zbm_test_nvram_write_dataset_calls == 0);
    }

    void check_mutable_deserialize()
    {
        reset_state();
        dev_ctx.value = 0;
        const std::uint8_t buffer[4]{0, 0x5a, 0, 0};
        persistence_t::deserialize<zbm::nvram_dataset_t::App1>(buffer, sizeof(buffer));
        CHECK(dev_ctx.value == 0x5a);
    }
}

int main()
{
    check_unused_dataset_request();
    check_cancel_not_found();
    check_schedule_failure_saves_immediately();
    check_timeout_failure_rearms();
    check_explicit_save_dirty_bits();
    check_mutable_deserialize();
    return failures == 0 ? 0 : 1;
}
