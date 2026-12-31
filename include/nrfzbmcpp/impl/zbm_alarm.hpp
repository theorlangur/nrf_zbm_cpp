#ifndef ZBM_TOOLS_ALARM_HPP_
#define ZBM_TOOLS_ALARM_HPP_

#include <optional>
#include <zephyr/sys/reboot.h>
#include <cstdint>
#include <bitset>
#include "../tools/zbm_function.hpp"
#include "../tools/zbm_misc_helpers.hpp"
#include "../tools/zbm_thread_lock.hpp"
#include "../tools/zbm_type_traits.hpp"
extern "C" {
#include <zboss_api.h>
}


namespace zbm
{
    using ALARM_LIST_LOCK_TYPE=thread::spin_lock_t;
    struct alarm_t
    {
        static constexpr uint8_t kCounterOfDeathInactive = 0xff;
        static constexpr uint8_t kCounterOfDeathValue = 6;
        static constexpr uint8_t kLowOnHandlesThreshold = 2;

        static bool g_RunningOutOfHandles;
        static uint8_t g_CounterOfDeath;

        struct timer_list_t
        {
            static constexpr uint8_t kFull = 9;
            static constexpr uint8_t kMaxSize = kFull - 1;

            using handle_t = uint8_t;
            static constexpr handle_t kInvalidHandle = kFull;

            struct timer_entry_t
            {
                alarm_t *pAlarm;
                void* cb;
                void *param;
            };

            struct handle_entry_t
            {
                timer_entry_t &entry;
                handle_t h;
            };

            std::optional<handle_entry_t> Allocate()
            {
                thread::lock_guard_t l(&g_AlarmLock);
                for(counter_t i = 0; i < kMaxSize; ++i)
                {
                    auto entry_index = (next_free_start + i) % kMaxSize;
                    if (!used_entries.test(entry_index))
                    {
                        used_entries.set(entry_index);
                        auto &e = entries[entry_index];
                        ++next_free_start;
                        return handle_entry_t{e, handle_t(entry_index)};
                    }
                }
                return std::nullopt;
            }

            void Free(handle_t h)
            {
                thread::lock_guard_t l(&g_AlarmLock);
                used_entries.reset(h);
            }

            void Block(handle_t h)
            {
                thread::lock_guard_t l(&g_AlarmLock);
                blocked_entries.set(h);
            }

            std::optional<timer_entry_t> GetEntry(handle_t h) {
                thread::lock_guard_t l(&g_AlarmLock);
                if (blocked_entries.test(h))
                {
                    //unblock
                    blocked_entries.reset(h);
                    used_entries.reset(h);
                    return std::nullopt;
                }

                auto &e = entries[h];
                if (e.pAlarm && e.pAlarm->h == h)
                    return e;
                return std::nullopt;
            }

            static constexpr timer_list_t Create()
            {
                return timer_list_t{};
            }

        private:
            using counter_t = tools::min_size_type_t<kMaxSize>::type_t;

            timer_entry_t entries[kMaxSize];
            counter_t next_free_start = 0;
            std::bitset<kMaxSize> used_entries;
            std::bitset<kMaxSize> blocked_entries;

            static ALARM_LIST_LOCK_TYPE g_AlarmLock;
        };
        constinit static timer_list_t g_TimerList;

        using callback_t = void(*)(void*);

        static void on_alarm(timer_list_t::timer_entry_t const& e)
        {
            ((callback_t)e.cb)(e.param);
        }

        template<auto CB = alarm_t::on_alarm>
        static void on_scheduled_alarm(uint8_t param)
        {
            auto _e = g_TimerList.GetEntry(param);
            if (!_e)
                return;

            auto &e = *_e;
            bool call = true;
            {
                thread::lock_guard_t l(&e.pAlarm->m_Lock);
                if ((e.pAlarm->h != timer_list_t::kInvalidHandle) && (e.pAlarm->h == param))
                {
                    g_TimerList.Free(e.pAlarm->h);
                    e.pAlarm->h = timer_list_t::kInvalidHandle;
                }else
                    call = false;
            }
            if (call)
                CB(e);
        }

        timer_list_t::handle_t h = timer_list_t::kInvalidHandle;

        alarm_t() = default;
        alarm_t(alarm_t const&) = delete;
        alarm_t(alarm_t &&) = delete;
        alarm_t& operator=(alarm_t const&) = delete;
        alarm_t& operator=(alarm_t &&) = delete;

        ~alarm_t() { Cancel(); }

        bool IsRunning() const { return h != timer_list_t::kInvalidHandle; }
        void Cancel() { Cancel<on_alarm>(); }
        zb_ret_t Setup(callback_t cb, void *param, uint32_t time) { return Setup<callback_t, on_alarm>(cb, param, time); }

    protected:

        template<auto CB>
        void Cancel()
        {
            thread::lock_guard_t l(&m_Lock);
            if (IsRunning())
            {
                auto r = zigbee_schedule_alarm_cancel(on_scheduled_alarm<CB>, h);
                if (r != RET_OVERFLOW)
                    g_TimerList.Free(h);
                else
                    g_TimerList.Block(h);//not releasing, it won't be allocated for anyone else, will be eventually released when callback will be invoked
                h = timer_list_t::kInvalidHandle;
            }
        }

        template<class callback_t, auto CB>
        zb_ret_t Setup(callback_t cb, void *param, uint32_t time)
        {
            Cancel<CB>();
            thread::lock_guard_t l(&m_Lock);
            if (h != timer_list_t::kInvalidHandle)
                return RET_ALREADY_EXISTS;

            if (auto r = g_TimerList.Allocate())
            {
                auto &v = *r;
                h = v.h;
                static_assert(sizeof(void*) == sizeof(callback_t));
                v.entry.cb = (void*)cb;
                v.entry.param = param;
                v.entry.pAlarm = this;

                if (h >= kLowOnHandlesThreshold)
                {
                    FMT_PRINT("Got back handle {:x} >= threshold of {:x}. Prepare to die\n", h, kLowOnHandlesThreshold);
                    //soon we'll be out of handles - let's restart at a convenient moment
                    g_RunningOutOfHandles = true;
                }
                auto ret = zigbee_schedule_alarm(on_scheduled_alarm<CB>, h, ZB_MILLISECONDS_TO_BEACON_INTERVAL(time));
                if (ret != RET_OK)
                {
                    //rollback
                    g_TimerList.Free(h);
                    h = timer_list_t::kInvalidHandle;
                }
                return ret;
            }else
                return RET_NO_MEMORY;
        }

        ALARM_LIST_LOCK_TYPE m_Lock;
    public:
        static void deactivate_counter_of_death()
        {
            FMT_PRINT("Low on handles: Counter of death deactivated\n");
            g_CounterOfDeath = kCounterOfDeathInactive;
        }

        static void check_counter_of_death()
        {
            if (g_RunningOutOfHandles)
            {
                g_CounterOfDeath = kCounterOfDeathValue;
                FMT_PRINT("Low on handles: Counter of death activated: {} iterations left\n", g_CounterOfDeath);
            }
        }

        static void check_death_count()
        {
            if (g_RunningOutOfHandles && g_CounterOfDeath != kCounterOfDeathInactive)
            {
                if (!(--g_CounterOfDeath))
                {
                    //boom
                    FMT_PRINT("Low on handles: time to die and reborn\n");

                    //TODO: global "low handles" handler
                    sys_reboot(SYS_REBOOT_WARM);
                    return;
                }
                FMT_PRINT("Low on handles: tick-tock: {} iterations left\n", alarm_t::g_CounterOfDeath);
            }
        }
    };

    inline bool alarm_t::g_RunningOutOfHandles = false;
    inline uint8_t alarm_t::g_CounterOfDeath = kCounterOfDeathInactive;
    inline ALARM_LIST_LOCK_TYPE alarm_t::timer_list_t::g_AlarmLock;
    inline constinit alarm_t::timer_list_t alarm_t::g_TimerList = alarm_t::timer_list_t::Create();

    struct timer_t: alarm_t
    {
        //return 'true' if timer should go on, false - if timer should stop
        using callback_t = bool (*)(void* param);

        uint32_t m_Interval = 0;

        ~timer_t() { Cancel(); }

        static void on_timer(timer_list_t::timer_entry_t const& e)
        {
            if (callback_t(e.cb)(e.param))
            {
                timer_t *pT = static_cast<timer_t*>(e.pAlarm);
                //re-schedule
                auto res = pT->Setup(callback_t(e.cb), e.param, pT->m_Interval);
                if (res != RET_OK)
                {
                    FMT_PRINT("Could not re-register timer with error {:x}\n", res);
                }
            }
        }

        void Cancel() { alarm_t::Cancel<on_timer>(); }

        zb_ret_t Setup(callback_t cb, void *param, uint32_t time)
        {
            auto ret = alarm_t::Setup<callback_t, on_timer>(cb, param, time);
            if (ret == RET_OK)
            {
                thread::lock_guard_t l(&m_Lock);
                m_Interval = time;
            }
            return ret;
        }
    };

    template<size_t FuncSZ = 16>
    struct timer_ext_t: timer_t
    {
        using generic_callback_t = tools::fixed_function_t<FuncSZ, bool()>;
        generic_callback_t m_Callback;

        static bool on_timer_ext(void *param) { return (*(generic_callback_t*)param)(); }

        template<class callback_t>
        zb_ret_t Setup(callback_t &&cb, uint32_t time)
        {
            {
                thread::lock_guard_t l(&m_Lock);
                m_Callback = std::forward<callback_t>(cb);
            }
            return timer_t::Setup(on_timer_ext, &m_Callback, time);
        }
    };
    using timer_ext_16_t = timer_ext_t<16>;

    template<size_t FuncSZ = 16>
    struct alarm_ext_t: alarm_t
    {
        using generic_callback_t = tools::fixed_function_t<FuncSZ, void()>;
        generic_callback_t m_Callback;

        static void on_timer_ext(void *param) { (*(generic_callback_t*)param)(); }

        template<class callback_t>
        zb_ret_t Setup(callback_t &&cb, uint32_t time)
        {
            {
                thread::lock_guard_t l(&m_Lock);
                m_Callback = std::forward<callback_t>(cb);
            }
            return alarm_t::Setup(on_timer_ext, &m_Callback, time);
        }
    };
    using alarm_ext_16_t = alarm_ext_t<16>;

 
}
#endif
