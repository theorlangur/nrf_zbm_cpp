#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <type_traits>

#include <nrfzbmcpp/impl/zbm_serialize.hpp>
#include <nrfzbmcpp/impl/zbm_str.hpp>

namespace
{
    int failures = 0;

    void check(bool condition, int line)
    {
        if (!condition)
        {
            std::fprintf(stderr, "H-09 check failed at line %d\n", line);
            ++failures;
        }
    }

#define CHECK(expression) check((expression), __LINE__)

    struct alignas(1) large_implicit_lifetime_t
    {
        std::uint8_t bytes[32];
    };

    static_assert(alignof(large_implicit_lifetime_t) == 1);
    static_assert(sizeof(large_implicit_lifetime_t) > sizeof(void*));
    static_assert(std::is_implicit_lifetime_v<large_implicit_lifetime_t>);
    static_assert(zbm::bin_view_t<large_implicit_lifetime_t>::kRefOk);
    static_assert(!zbm::bin_view_t<std::uint32_t>::kRefOk);
    static_assert(std::is_convertible_v<zbm::bin_view_t<std::uint32_t>, std::uint32_t>);
    static_assert(!std::is_convertible_v<zbm::bin_view_t<std::uint32_t>, std::uint32_t&>);

    template<std::size_t Length>
    void check_string_length()
    {
        std::array<std::uint8_t, Length + 1> wire{};
        wire[0] = static_cast<std::uint8_t>(Length);
        for (std::size_t i = 0; i < Length; ++i)
            wire[i + 1] = static_cast<std::uint8_t>(i % 251);

        zbm::str_t<256> value;
        const auto end = value.serialize_from(wire.data(), wire.size());
        CHECK(end && *end == wire.data() + wire.size());
        CHECK(value.size() == Length);
        CHECK(value.sv().size() == Length);
        CHECK(std::memcmp(value.sv().data(), wire.data() + 1, Length) == 0);

        // Keep this buffer check enabled: it catches the signed-char length bug
        // in str_buf_t::serialize_from() at lengths >= 128.
        zbm::str_buf_t<256> buffer_value;
        const auto buffer_end = buffer_value.serialize_from(wire.data(), wire.size());
        CHECK(buffer_end && *buffer_end == wire.data() + wire.size());
        CHECK(buffer_value.size() == Length);
        CHECK(buffer_value.sv().size() == Length);
        CHECK(std::memcmp(buffer_value.sv().data(), wire.data() + 1, Length) == 0);

        // View the wire directly at 255: length-plus-one serialization wrap is M-12.
        const zbm::str_view_t view{reinterpret_cast<const char*>(wire.data())};
        CHECK(view.size() == Length);
        CHECK(view.sv().size() == Length);
        CHECK(std::memcmp(view.sv().data(), wire.data() + 1, Length) == 0);
    }

    template<std::size_t Length>
    void check_octet_length()
    {
        std::array<std::uint8_t, Length + 1> wire{};
        wire[0] = static_cast<std::uint8_t>(Length);
        for (std::size_t i = 0; i < Length; ++i)
            wire[i + 1] = static_cast<std::uint8_t>(i % 251);

        zbm::octet_buf_t<256> value;
        const auto end = value.serialize_from(wire.data(), wire.size());
        CHECK(end && *end == wire.data() + wire.size());
        CHECK(value.size() == Length);
        CHECK(value.sv().size() == Length);
        CHECK(std::memcmp(value.sv().data(), wire.data() + 1, Length) == 0);

        const zbm::octet_view_t view{wire.data()};
        CHECK(view.size() == Length);
        CHECK(view.data().size() == Length);
        CHECK(std::memcmp(view.data().data(), wire.data() + 1, Length) == 0);
    }

    void check_default_buffers()
    {
        zbm::str_buf_t<8> string;
        zbm::octet_buf_t<8> octets;

        CHECK(string.size() == 0);
        CHECK(string.sv().empty());
        CHECK(octets.size() == 0);
        CHECK(octets.sv().empty());
        CHECK(string.type_id() == zbm::type_t::CharStr);
        CHECK(octets.type_id() == zbm::type_t::OctetStr);
        CHECK(string.serialize_limit() == 8);
        CHECK(octets.serialize_limit() == 8);

        std::uint8_t empty_length = 0;
        CHECK(zbm::str_buf_t<8>::validate_value(&empty_length) == RET_OK);
        CHECK(zbm::octet_buf_t<8>::validate_value(&empty_length) == RET_OK);
        std::uint8_t boundary_length = 8;
        CHECK(zbm::str_buf_t<8>::validate_value(&boundary_length) == RET_ERROR);
        CHECK(zbm::octet_buf_t<8>::validate_value(&boundary_length) == RET_ERROR);

        std::array<std::uint8_t, 3> string_output{0xa5, 0xa5, 0xa5};
        const auto string_end = string.serialize_to(string_output.data(), string_output.size());
        CHECK(string_end && *string_end == string_output.data() + 1);
        CHECK(string_output[0] == 0);
        CHECK(string_output[1] == 0xa5 && string_output[2] == 0xa5);

        std::array<std::uint8_t, 3> octet_output{0xa5, 0xa5, 0xa5};
        const auto octet_end = octets.serialize_to(octet_output.data(), octet_output.size());
        CHECK(octet_end && *octet_end == octet_output.data() + 1);
        CHECK(octet_output[0] == 0);
        CHECK(octet_output[1] == 0xa5 && octet_output[2] == 0xa5);

        std::array<std::uint8_t, 1> no_space{0xa5};
        CHECK(!string.serialize_to(no_space.data(), 0).has_value());
        CHECK(!octets.serialize_to(no_space.data(), 0).has_value());
        CHECK(no_space[0] == 0xa5);

        const std::array<std::uint8_t, 1> empty_wire{0};
        const auto string_decoded_end = string.serialize_from(empty_wire.data(), empty_wire.size());
        const auto octet_decoded_end = octets.serialize_from(empty_wire.data(), empty_wire.size());
        CHECK(string_decoded_end && *string_decoded_end == empty_wire.data() + 1);
        CHECK(octet_decoded_end && *octet_decoded_end == empty_wire.data() + 1);
        CHECK(string.size() == 0 && string.sv().empty());
        CHECK(octets.size() == 0 && octets.sv().empty());
    }

    void check_typed_values()
    {
        using scalar_type = zbm::bin_typed_t<std::uint32_t>;
        using array_type = zbm::bin_typed_array_t<std::uint32_t, 4>;
        static_assert(alignof(scalar_type) == 1);
        static_assert(alignof(array_type) == 1);
        static_assert(sizeof(scalar_type) == 1 + sizeof(std::uint32_t));
        static_assert(sizeof(array_type) == 1 + 4 * sizeof(std::uint32_t));
        static_assert(offsetof(scalar_type, data) == 1);
        static_assert(offsetof(array_type, data) == 1);

        const std::uint32_t scalar_value = 0x11223344u;
        scalar_type scalar{scalar_value};
        std::array<std::uint8_t, 1 + sizeof(std::uint32_t)> scalar_wire{};
        const auto scalar_end = scalar.serialize_to(scalar_wire.data(), scalar_wire.size());
        CHECK(scalar_end && *scalar_end == scalar_wire.data() + scalar_wire.size());
        CHECK(scalar_wire[0] == sizeof(std::uint32_t));
        CHECK(std::memcmp(scalar_wire.data() + 1, &scalar_value, sizeof(scalar_value)) == 0);

        scalar_type scalar_decoded;
        const auto scalar_decoded_end = scalar_decoded.serialize_from(scalar_wire.data(), scalar_wire.size());
        CHECK(scalar_decoded_end && *scalar_decoded_end == scalar_wire.data() + scalar_wire.size());
        CHECK(scalar_decoded.len_bytes == sizeof(std::uint32_t));
        CHECK(static_cast<std::uint32_t>(scalar_decoded) == scalar_value);

        const std::array<std::uint32_t, 3> values{0x01020304u, 0x11121314u, 0x21222324u};
        array_type array{values};
        CHECK(array.raw_size() == values.size() * sizeof(std::uint32_t));
        CHECK(array.size() == values.size());
        CHECK(array[0] == values[0] && array[1] == values[1] && array[2] == values[2]);

        std::array<std::uint8_t, 1 + values.size() * sizeof(std::uint32_t)> array_wire{};
        const auto array_end = array.serialize_to(array_wire.data(), array_wire.size());
        CHECK(array_end && *array_end == array_wire.data() + array_wire.size());
        CHECK(array_wire[0] == values.size() * sizeof(std::uint32_t));
        CHECK(std::memcmp(array_wire.data() + 1, values.data(), values.size() * sizeof(std::uint32_t)) == 0);

        array_type array_decoded;
        const auto array_decoded_end = array_decoded.serialize_from(array_wire.data(), array_wire.size());
        CHECK(array_decoded_end && *array_decoded_end == array_wire.data() + array_wire.size());
        CHECK(array_decoded.raw_size() == values.size() * sizeof(std::uint32_t));
        CHECK(array_decoded.size() == values.size());
        CHECK(array_decoded[0] == values[0] && array_decoded[1] == values[1] && array_decoded[2] == values[2]);

        // ZBOSS copies OctetString attributes directly into data_p. The
        // in-memory object must therefore have the same [length][payload]
        // layout as the wire, without alignment padding.
        scalar_type raw_scalar{};
        std::memcpy(static_cast<void*>(&raw_scalar), scalar_wire.data(), scalar_wire.size());
        CHECK(raw_scalar.len_bytes == sizeof(std::uint32_t));
        CHECK(static_cast<std::uint32_t>(raw_scalar) == scalar_value);

        array_type raw_array{};
        std::memcpy(static_cast<void*>(&raw_array), array_wire.data(), array_wire.size());
        CHECK(raw_array.size() == values.size());
        CHECK(raw_array[0] == values[0] && raw_array[1] == values[1] && raw_array[2] == values[2]);

        std::uint8_t scalar_length = sizeof(std::uint32_t);
        CHECK(scalar_type::validate_value(&scalar_length) == RET_OK);
        for (const std::uint8_t invalid : {std::uint8_t{0}, std::uint8_t{3}, std::uint8_t{5}})
        {
            scalar_length = invalid;
            CHECK(scalar_type::validate_value(&scalar_length) == RET_ERROR);
        }

        std::uint8_t array_length = 0;
        for (const std::uint8_t valid : {std::uint8_t{0}, std::uint8_t{4}, std::uint8_t{8}, std::uint8_t{12}, std::uint8_t{16}})
        {
            array_length = valid;
            CHECK(array_type::validate_value(&array_length) == RET_OK);
        }
        for (const std::uint8_t invalid : {std::uint8_t{1}, std::uint8_t{3}, std::uint8_t{7}, std::uint8_t{17}})
        {
            array_length = invalid;
            CHECK(array_type::validate_value(&array_length) == RET_ERROR);
        }

        const std::array<std::uint8_t, 2> invalid_scalar_wire{3, 0};
        CHECK(!scalar_decoded.serialize_from(invalid_scalar_wire.data(), invalid_scalar_wire.size()).has_value());
        const std::array<std::uint8_t, 2> invalid_array_wire{3, 0};
        CHECK(!array_decoded.serialize_from(invalid_array_wire.data(), invalid_array_wire.size()).has_value());
    }

    void check_bin_views()
    {
        const std::uint32_t expected = 0xa1b2c3d4u;
        std::array<std::uint8_t, 1 + sizeof(expected)> misaligned_wire{};
        misaligned_wire[0] = sizeof(expected);
        std::memcpy(misaligned_wire.data() + 1, &expected, sizeof(expected));

        const zbm::bin_view_t<std::uint32_t> view{misaligned_wire.data()};
        const std::uint32_t actual = view;
        CHECK(actual == expected);

        std::array<std::uint8_t, 1 + sizeof(large_implicit_lifetime_t)> large_wire{};
        large_wire[0] = sizeof(large_implicit_lifetime_t);
        auto* payload = reinterpret_cast<large_implicit_lifetime_t*>(large_wire.data() + 1);
        ::new (static_cast<void*>(payload)) large_implicit_lifetime_t{};
        for (std::size_t i = 0; i < sizeof(payload->bytes); ++i)
            payload->bytes[i] = static_cast<std::uint8_t>(i + 1);

        zbm::bin_view_t<large_implicit_lifetime_t> large_view{large_wire.data()};
        large_implicit_lifetime_t& reference = large_view;
        CHECK(&reference == payload);
        CHECK(large_view->bytes[0] == 1);
        CHECK(large_view->bytes[sizeof(payload->bytes) - 1] == sizeof(payload->bytes));

        const auto& const_large_view = large_view;
        const large_implicit_lifetime_t& const_reference = const_large_view;
        CHECK(&const_reference == payload);
        CHECK(const_reference.bytes[7] == 8);
    }
}

int main()
{
    // Run independent coverage before the known signed-length failure so one
    // ASan abort does not hide the typed-view and default-buffer checks.
    check_octet_length<128>();
    check_octet_length<255>();
    check_default_buffers();
    check_typed_values();
    check_bin_views();
    check_string_length<128>();
    check_string_length<255>();
    return failures == 0 ? 0 : 1;
}
