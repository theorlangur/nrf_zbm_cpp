#include <algorithm>
#include <concepts>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>
#include <type_traits>
#include <utility>

#include <nrfzbmcpp/tools/zbm_formatter.hpp>

int main()
{
    char buffer[32]{};
    const auto text = zbm::tools::format_to_sv(buffer, "value={}", 42);
    return text == "value=42" ? 0 : 1;
}
