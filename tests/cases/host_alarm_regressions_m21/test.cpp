#include <nrfzbmcpp/impl/zbm_alarm.hpp>

#include <array>
#include <cstdio>
#include <type_traits>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-21 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    static_assert(!std::is_copy_constructible_v<zbm::alarm_t>);
    static_assert(!std::is_move_constructible_v<zbm::alarm_t>);
    static_assert(!std::is_copy_assignable_v<zbm::alarm_t>);
    static_assert(!std::is_move_assignable_v<zbm::alarm_t>);
    static_assert(!std::is_copy_constructible_v<zbm::timer_t>);
    static_assert(!std::is_move_constructible_v<zbm::timer_t>);
    static_assert(!std::is_copy_assignable_v<zbm::timer_t>);
    static_assert(!std::is_move_assignable_v<zbm::timer_t>);
    static_assert(!std::is_copy_constructible_v<zbm::timer_ext_t<>>);
    static_assert(!std::is_move_constructible_v<zbm::timer_ext_t<>>);
    static_assert(!std::is_copy_assignable_v<zbm::timer_ext_t<>>);
    static_assert(!std::is_move_assignable_v<zbm::timer_ext_t<>>);
    static_assert(!std::is_copy_constructible_v<zbm::alarm_ext_t<>>);
    static_assert(!std::is_move_constructible_v<zbm::alarm_ext_t<>>);
    static_assert(!std::is_copy_assignable_v<zbm::alarm_ext_t<>>);
    static_assert(!std::is_move_assignable_v<zbm::alarm_ext_t<>>);

    void reset_fixture()
    {
        // Each test runs with no live alarm objects. Reset both the scheduler
        // model and the intrusive freelist so handle reuse is deterministic.
        zb_test_state = {};
        zbm::alarm_t::g_TimerList = zbm::alarm_t::timer_list_t::Create();
    }

    void count_alarm(void *param)
    {
        ++*static_cast<int *>(param);
    }

    bool all_handles_available()
    {
        using list_t = zbm::alarm_t::timer_list_t;
        std::array<list_t::handle_t, list_t::kMaxSize> handles{};
        size_t count = 0;

        // Keep allocations until every handle has been observed. Freeing each
        // handle immediately would let the round-robin allocator reuse it and
        // would not test conservation.
        while (count < handles.size())
        {
            auto entry = zbm::alarm_t::g_TimerList.Allocate();
            if (!entry)
                break;
            handles[count++] = entry->h;
        }
        for (size_t i = 0; i < count; ++i)
            zbm::alarm_t::g_TimerList.Free(handles[i]);
        return count == handles.size();
    }

    void test_schedule_failure_rolls_back_handle()
    {
        reset_fixture();
        int calls = 0;
        zbm::alarm_t alarm;

        zb_test_state.schedule_alarm_result = RET_OVERFLOW;
        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OVERFLOW);
        CHECK(!alarm.IsRunning());

        // The failed allocation must have been returned to the freelist.
        CHECK(all_handles_available());

        zb_test_state.schedule_alarm_result = RET_OK;
        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OK);
        CHECK(alarm.IsRunning());
        alarm.Cancel();
        CHECK(calls == 0);
    }

    void test_expiry_releases_handle_and_runs_callback_once()
    {
        reset_fixture();
        int calls = 0;
        zbm::alarm_t alarm;

        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OK);
        const auto callback = zb_test_state.last_scheduled_callback;
        CHECK(callback != nullptr);

        zb_test_advance_time(1000);
        zb_test_fire_due_alarms();
        CHECK(calls == 1);
        CHECK(!alarm.IsRunning());

        // Expiry must release the handle for subsequent use.
        CHECK(all_handles_available());
        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OK);
        alarm.Cancel();
        zb_test_fire_due_alarms();
        CHECK(calls == 1);
    }

    void test_cancel_prevents_expiry_and_releases_handle()
    {
        reset_fixture();
        int calls = 0;
        zbm::alarm_t alarm;

        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OK);
        alarm.Cancel();
        CHECK(!alarm.IsRunning());
        CHECK(zb_test_state.zigbee_cancel_calls == 1);
        CHECK(all_handles_available());

        zb_test_advance_time(1000);
        zb_test_fire_due_alarms();
        CHECK(calls == 0);

        CHECK(alarm.Setup(count_alarm, &calls, 100) == RET_OK);
        alarm.Cancel();
    }
}

int main()
{
    test_schedule_failure_rolls_back_handle();
    test_expiry_releases_handle_and_runs_callback_once();
    test_cancel_prevents_expiry_and_releases_handle();
    return failures == 0 ? 0 : 1;
}
