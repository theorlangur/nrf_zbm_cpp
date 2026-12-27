#include <meta>

struct expected_failure_t
{
    int value;
};

static_assert(
    std::meta::size_of(^^expected_failure_t) == 12345,
    "zbm_test_intentional_static_assert"
);
