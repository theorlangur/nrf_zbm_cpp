#include <meta>
#include <cstddef>
#include <cstdint>

struct reflection_probe_t
{
    std::uint32_t value;
};

static_assert(sizeof(reflection_probe_t) == 4);
static_assert(std::meta::size_of(^^reflection_probe_t) == sizeof(reflection_probe_t));

extern "C" std::size_t zbm_test_reflection_size()
{
    return std::meta::size_of(^^reflection_probe_t);
}
