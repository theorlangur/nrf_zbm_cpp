#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <nrfzbmcpp/impl/zbm_serialize.hpp>
#include <nrfzbmcpp/impl/zbm_str.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "H-07 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    template<std::size_t M>
    bool has_payload(const zbm::bin_t<4>& value, const std::array<std::uint8_t, M>& expected)
    {
        return value.size() == expected.size()
            && value.sv().size() == expected.size()
            && std::equal(expected.begin(), expected.end(), value.sv().begin());
    }
}

int main()
{
    const std::array<std::uint8_t, 3> source{0x12, 0x34, 0x56};

    zbm::bin_t<4> constructed(source);
    CHECK(has_payload(constructed, source));

    std::array<std::uint8_t, 8> output;
    output.fill(0xa5);
    const auto output_end = constructed.serialize_to(output.data(), output.size());
    CHECK(output_end && *output_end == output.data() + 4);
    CHECK(output[0] == source.size());
    CHECK(std::equal(source.begin(), source.end(), output.begin() + 1));
    for (std::size_t i = 4; i < output.size(); ++i)
        CHECK(output[i] == 0xa5);

    zbm::bin_t<4> assigned;
    assigned = source;
    CHECK(has_payload(assigned, source));

    const std::array<std::uint8_t, 2> shorter{0xab, 0xcd};
    assigned = shorter;
    CHECK(has_payload(assigned, shorter));
    output.fill(0xa5);
    const auto shorter_end = assigned.serialize_to(output.data(), output.size());
    CHECK(shorter_end && *shorter_end == output.data() + 3);
    CHECK(output[0] == shorter.size());
    CHECK(std::equal(shorter.begin(), shorter.end(), output.begin() + 1));
    CHECK(output[3] == 0xa5);

    const std::array<std::uint8_t, 6> wire{3, 0x12, 0x34, 0x56, 0xaa, 0xbb};
    zbm::bin_t<4> decoded;
    const auto decoded_end = decoded.serialize_from(wire.data(), 4);
    CHECK(decoded_end && *decoded_end == wire.data() + 4);
    CHECK(has_payload(decoded, source));
    CHECK(wire[4] == 0xaa && wire[5] == 0xbb);

    zbm::bin_t<4> rejected;
    for (const std::size_t length : {std::size_t{0}, std::size_t{1}, std::size_t{3}})
        CHECK(!rejected.serialize_from(wire.data(), length).has_value());

    std::array<std::uint8_t, 3> short_output{};
    CHECK(!constructed.serialize_to(short_output.data(), short_output.size()).has_value());

    zbm::bin_t<4> empty;
    CHECK(empty.size() == 0);
    CHECK(empty.sv().empty());

    std::array<std::uint8_t, 2> empty_output{0xa5, 0xa5};
    const auto empty_end = empty.serialize_to(empty_output.data(), empty_output.size());
    CHECK(empty_end && *empty_end == empty_output.data() + 1);
    CHECK(empty_output[0] == 0);
    CHECK(empty_output[1] == 0xa5);

    const std::array<std::uint8_t, 1> empty_wire{0};
    zbm::bin_t<4> empty_decoded;
    const auto empty_decoded_end = empty_decoded.serialize_from(empty_wire.data(), empty_wire.size());
    CHECK(empty_decoded_end && *empty_decoded_end == empty_wire.data() + 1);
    CHECK(empty_decoded.size() == 0);
    CHECK(empty_decoded.sv().empty());

    return failures == 0 ? 0 : 1;
}
