#include <nrfzbmcpp/impl/zbm_buf.hpp>
#include <nrfzbmcpp/tools/zbm_misc_helpers.hpp>
#include <nrfzbmcpp/tools/zbm_thread_lock.hpp>

#include <cstdio>
#include <type_traits>
#include <utility>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "M-22 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using scope_t = zbm::tools::scope_exit_t<void (*)()>;
    using guard_t = zbm::thread::lock_guard_t<zbm::thread::spin_lock_t>;

    static_assert(!std::is_copy_constructible_v<zbm::buf_ptr_base_t>);
    static_assert(!std::is_copy_assignable_v<zbm::buf_ptr_base_t>);
    static_assert(!std::is_copy_constructible_v<zbm::buf_ptr_t>);
    static_assert(!std::is_copy_assignable_v<zbm::buf_ptr_t>);
    static_assert(!std::is_copy_constructible_v<zbm::buf_view_ptr_t>);
    static_assert(!std::is_copy_assignable_v<zbm::buf_view_ptr_t>);
    static_assert(!std::is_copy_constructible_v<scope_t>);
    static_assert(!std::is_copy_assignable_v<scope_t>);
    static_assert(!std::is_move_constructible_v<scope_t>);
    static_assert(!std::is_move_assignable_v<scope_t>);
    static_assert(!std::is_copy_constructible_v<guard_t>);
    static_assert(!std::is_copy_assignable_v<guard_t>);
    static_assert(!std::is_move_constructible_v<guard_t>);
    static_assert(!std::is_move_assignable_v<guard_t>);
    static_assert(std::is_move_constructible_v<zbm::buf_view_ptr_t>);
    static_assert(std::is_move_assignable_v<zbm::buf_view_ptr_t>);

    struct counting_lock_t
    {
        k_spinlock_key_t lock()
        {
            ++lock_calls;
            return 0;
        }

        void unlock(k_spinlock_key_t)
        {
            ++unlock_calls;
        }

        int lock_calls = 0;
        int unlock_calls = 0;
    };

    void test_buf_ptr_ownership()
    {
        zb_test_state = {};
        {
            zbm::buf_ptr_t ptr{7};
            CHECK(ptr.bufid == 7);
            ptr.reset(8);
            CHECK(zb_test_state.free_count == 1);
            CHECK(zb_test_state.freed[0] == 7);
            CHECK(ptr.bufid == 8);
            ptr.reset();
            CHECK(zb_test_state.free_count == 2);
            CHECK(zb_test_state.freed[1] == 8);
            CHECK(ptr.bufid == 0);
        }
        CHECK(zb_test_state.free_count == 2);
    }

    void test_scope_exit_runs_once()
    {
        int calls = 0;
        {
            zbm::tools::scope_exit_t cleanup = [&] { ++calls; };
            CHECK(calls == 0);
        }
        CHECK(calls == 1);
    }

    void test_lock_guard_unlocks_once()
    {
        counting_lock_t lock;
        {
            zbm::thread::lock_guard_t guard{lock};
            CHECK(lock.lock_calls == 1);
            CHECK(lock.unlock_calls == 0);
        }
        CHECK(lock.lock_calls == 1);
        CHECK(lock.unlock_calls == 1);
    }

    void test_view_move_transfers_id()
    {
        zbm::buf_view_ptr_t source{11};
        zbm::buf_view_ptr_t destination{12};
        destination = std::move(source);
        CHECK(destination.bufid == 11);
        CHECK(source.bufid == 0);

        zbm::buf_view_ptr_t constructed{std::move(destination)};
        CHECK(constructed.bufid == 11);
        CHECK(destination.bufid == 0);
    }
}

int main()
{
    test_buf_ptr_ownership();
    test_scope_exit_runs_once();
    test_lock_guard_unlocks_once();
    test_view_move_transfers_id();
    return failures == 0 ? 0 : 1;
}
