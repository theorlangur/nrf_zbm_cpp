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
            std::fprintf(stderr, "M-12 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    using wire_255_t = std::array<std::uint8_t, 256>;

    wire_255_t make_wire_255()
    {
        wire_255_t wire{};
        wire[0] = 255;
        for (std::size_t i = 0; i < 255; ++i)
            wire[i + 1] = static_cast<std::uint8_t>(i);
        return wire;
    }

    template<class T>
    void check_wire_roundtrip(T& value, const wire_255_t& wire)
    {
        const auto decoded_end = value.serialize_from(wire.data(), wire.size());
        CHECK(decoded_end && *decoded_end == wire.data() + wire.size());

        wire_255_t output{};
        output.fill(0xa5);
        const auto output_end = value.serialize_to(output.data(), output.size());
        CHECK(output_end && *output_end == output.data() + output.size());
        CHECK(output == wire);

        const auto before_short_write = output;
        CHECK(!value.serialize_to(output.data(), output.size() - 1).has_value());
        CHECK(output == before_short_write);
    }

    void check_typed_array_255()
    {
        std::array<std::uint8_t, 255> payload{};
        for (std::size_t i = 0; i < payload.size(); ++i)
            payload[i] = static_cast<std::uint8_t>(i);

        zbm::bin_typed_array_t<std::uint8_t, 255> value{payload};
        CHECK(value.valid());
        CHECK(value.sv().size() == payload.size());

        wire_255_t output{};
        output.fill(0xa5);
        const auto output_end = value.serialize_to(output.data(), output.size());
        CHECK(output_end && *output_end == output.data() + output.size());
        CHECK(output[0] == 255);
        CHECK(std::equal(payload.begin(), payload.end(), output.begin() + 1));

        const auto before_short_write = output;
        CHECK(!value.serialize_to(output.data(), output.size() - 1).has_value());
        CHECK(output == before_short_write);
    }

    void check_typed_scalar_255()
    {
        using payload_t = std::array<std::uint8_t, 255>;
        zbm::bin_typed_t<payload_t> value{};

        wire_255_t output{};
        output.fill(0xa5);
        const auto output_end = value.serialize_to(output.data(), output.size());
        CHECK(output_end && *output_end == output.data() + output.size());
        CHECK(output[0] == 255);
        CHECK(std::equal(value.data.begin(), value.data.end(), output.begin() + 1));

        const auto before_short_write = output;
        CHECK(!value.serialize_to(output.data(), output.size() - 1).has_value());
        CHECK(output == before_short_write);
    }

    void check_typed_views_and_invalid_lengths()
    {
        using array_type = zbm::bin_typed_array_t<std::uint32_t, 4>;
        const std::array<std::uint32_t, 3> values{1, 2, 3};
        array_type value{values};

        CHECK(value.valid());
        CHECK(value.sv().size() == values.size());
        CHECK(value.sv().data() == value.data);
        CHECK(std::equal(values.begin(), values.end(), value.sv().begin()));

        array_type empty;
        CHECK(empty.sv().empty());

        const auto check_invalid = [](array_type& invalid, std::uint8_t length)
        {
            invalid.len_bytes = length;
            CHECK(!invalid.valid());
            CHECK(invalid.sv().empty());

            std::array<std::uint8_t, 64> output{};
            output.fill(0xa5);
            const auto before = output;
            CHECK(!invalid.serialize_to(output.data(), output.size()).has_value());
            CHECK(output == before);
        };

        check_invalid(value, 20); // Aligned, but larger than the 16-byte capacity.
        check_invalid(value, 3);  // Misaligned for uint32_t.
    }
}

int main()
{
    const auto wire = make_wire_255();

    zbm::str_view_t str_view{reinterpret_cast<const char*>(wire.data())};
    check_wire_roundtrip(str_view, wire);

    zbm::octet_view_t octet_view{wire.data()};
    check_wire_roundtrip(octet_view, wire);

    zbm::str_buf_t<256> str_buf;
    check_wire_roundtrip(str_buf, wire);

    zbm::octet_buf_t<256> octet_buf;
    check_wire_roundtrip(octet_buf, wire);

    zbm::str_t<256> str;
    check_wire_roundtrip(str, wire);

    zbm::bin_t<256> bin;
    check_wire_roundtrip(bin, wire);

    check_typed_array_255();
    check_typed_scalar_255();
    check_typed_views_and_invalid_lengths();

    return failures == 0 ? 0 : 1;
}
