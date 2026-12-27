#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <new>

#include <nrfzbmcpp/tools/zbm_ring_buffer.hpp>

// H-06: the allocation is the next power of two, leaving one slot for full/empty detection.
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 1>::kBufSize == 2);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 1>::kMask == 1);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 127>::kBufSize == 128);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 127>::kMask == 127);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 128>::kBufSize == 256);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 128>::kMask == 255);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 200>::kBufSize == 256);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 200>::kMask == 255);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 255>::kBufSize == 256);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 255>::kMask == 255);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 256>::kBufSize == 512);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 256>::kMask == 511);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 32767>::kBufSize == 32768);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 32767>::kMask == 32767);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 32768>::kBufSize == 65536);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 32768>::kMask == 65535);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 65535>::kBufSize == 65536);
static_assert(zbm::tools::ring_buffer_t<std::uint32_t, 65535>::kMask == 65535);

namespace
{
    template<std::size_t N>
    bool exercise_ring_buffer()
    {
        using buffer_t = zbm::tools::ring_buffer_t<std::uint32_t, N>;
        buffer_t buffer;
        constexpr std::size_t capacity = buffer_t::kBufSize - 1;

        // Fill to the actual capacity, including the implementation's reserved slot.
        for (std::size_t i = 0; i < capacity; ++i)
        {
            auto pushed = buffer.push(static_cast<std::uint32_t>(i));
            if (!pushed || *pushed != i + 1 || buffer.size() != i + 1)
            {
                std::fprintf(stderr, "ring fill failed at N=%zu, i=%zu\n", N, i);
                return false;
            }
        }
        if (buffer.push(std::uint32_t{999}) || buffer.size() != capacity)
        {
            std::fprintf(stderr, "ring overflow failed at N=%zu\n", N);
            return false;
        }

        // Drain in FIFO order and verify the empty state.
        for (std::size_t i = 0; i < capacity; ++i)
        {
            auto popped = buffer.pop();
            if (!popped || *popped != i || buffer.size() != capacity - i - 1)
            {
                std::fprintf(stderr, "ring drain failed at N=%zu, i=%zu\n", N, i);
                return false;
            }
        }
        if (buffer.pop() || buffer.peek() != nullptr || buffer.size() != 0)
        {
            std::fprintf(stderr, "ring empty state failed at N=%zu\n", N);
            return false;
        }

        // Reuse the buffer after both indices have wrapped, then drain again.
        constexpr std::uint32_t base = 1000;
        for (std::size_t i = 0; i < capacity; ++i)
        {
            auto pushed = buffer.push(base + static_cast<std::uint32_t>(i));
            if (!pushed || *pushed != i + 1 || buffer.size() != i + 1)
            {
                std::fprintf(stderr, "ring reuse fill failed at N=%zu, i=%zu\n", N, i);
                return false;
            }
        }
        for (std::size_t i = 0; i < capacity; ++i)
        {
            auto popped = buffer.pop();
            if (!popped || *popped != base + static_cast<std::uint32_t>(i)
                || buffer.size() != capacity - i - 1)
            {
                std::fprintf(stderr, "ring reuse drain failed at N=%zu, i=%zu\n", N, i);
                return false;
            }
        }
        if (buffer.pop() || buffer.size() != 0)
        {
            std::fprintf(stderr, "ring final empty state failed at N=%zu\n", N);
            return false;
        }
        return true;
    }
}

int main()
{
    bool ok = true;
    ok = exercise_ring_buffer<1>() && ok;
    ok = exercise_ring_buffer<127>() && ok;
    ok = exercise_ring_buffer<128>() && ok;
    ok = exercise_ring_buffer<200>() && ok;
    ok = exercise_ring_buffer<255>() && ok;
    ok = exercise_ring_buffer<256>() && ok;
    ok = exercise_ring_buffer<32767>() && ok;
    ok = exercise_ring_buffer<32768>() && ok;
    ok = exercise_ring_buffer<65535>() && ok;
    return ok ? 0 : 1;
}
