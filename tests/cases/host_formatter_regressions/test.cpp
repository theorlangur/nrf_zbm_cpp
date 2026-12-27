#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include <nrfzbmcpp/tools/zbm_formatter.hpp>

namespace
{
    struct StringSink
    {
        std::string output;

        void operator()(char c)
        {
            output.push_back(c);
        }

        void operator()(std::string_view text)
        {
            output.append(text);
        }

        void operator()()
        {
        }
    };

    template<class... Args>
    bool check_format(std::string_view format, std::string_view expected, Args&&...args)
    {
        StringSink sink;
        auto result = zbm::tools::format_to(sink, format, std::forward<Args>(args)...);
        if (!result)
        {
            std::fprintf(stderr, "unexpected formatter error\n");
            return false;
        }
        if (*result != expected.size() || std::string_view(sink.output) != expected)
        {
            std::fprintf(stderr, "formatted output or size mismatch\n");
            return false;
        }
        return true;
    }

    template<class... Args>
    bool check_error(std::string_view format, zbm::tools::FormatError expected, Args&&...args)
    {
        StringSink sink;
        auto result = zbm::tools::format_to(sink, format, std::forward<Args>(args)...);
        if (result || result.error() != expected)
        {
            std::fprintf(stderr, "unexpected formatter error result\n");
            return false;
        }
        return true;
    }

    template<class T>
    bool check_integer(T value, std::string_view expected)
    {
        StringSink sink;
        auto result = zbm::tools::format_to(sink, "{}", value);
        if (!result || *result != expected.size() || std::string_view(sink.output) != expected)
        {
            std::fprintf(stderr, "integer formatting mismatch\n");
            return false;
        }
        return true;
    }

    bool check_no_argument_error()
    {
        StringSink sink;
        auto result = zbm::tools::format_to(sink, "{}");
        return !result && result.error() == zbm::tools::FormatError::NotEnoughFormatArguments;
    }
}

int main()
{
    bool ok = true;
    auto record = [&ok](bool result) { ok = result && ok; };

    // H-04: both the format and value are exact-sized views without a NUL.
    char format_data[] = {'r', 'a', 'w', '=', '{', '}'};
    char value_data[] = {'v', 'a', 'l', 'u', 'e'};
    record(check_format(std::string_view(format_data, sizeof format_data),
                        "raw=value",
                        std::string_view(value_data, sizeof value_data)));

    char literal_data[] = {'l', 'i', 't', 'e', 'r', 'a', 'l'};
    record(check_format(std::string_view(literal_data, sizeof literal_data), "literal", 0));

    // Consecutive placeholders must each consume the intended argument.
    char consecutive_data[] = {'{', '}', '{', '}'};
    char second_value_data[] = {'x', 'y'};
    record(check_format(std::string_view(consecutive_data, sizeof consecutive_data),
                        "12xy",
                        12,
                        std::string_view(second_value_data, sizeof second_value_data)));

    // Truncated and malformed formats must be rejected without reading past the view.
    char open_data[] = {'{'};
    record(check_error(std::string_view(open_data, sizeof open_data),
                       zbm::tools::FormatError::InvalidFormatString,
                       7));

    char indexed_open_data[] = {'{', '0'};
    record(check_error(std::string_view(indexed_open_data, sizeof indexed_open_data),
                       zbm::tools::FormatError::InvalidFormatString,
                       7));

    char colon_open_data[] = {'{', ':'};
    record(check_error(std::string_view(colon_open_data, sizeof colon_open_data),
                       zbm::tools::FormatError::InvalidFormatString,
                       7));

    char spec_open_data[] = {'{', '0', ':', 'x'};
    record(check_error(std::string_view(spec_open_data, sizeof spec_open_data),
                       zbm::tools::FormatError::InvalidFormatString,
                       7));

    char implicit_spec_open_data[] = {'{', 'x'};
    record(check_error(std::string_view(implicit_spec_open_data, sizeof implicit_spec_open_data),
                       zbm::tools::FormatError::InvalidFormatString,
                       7));

    // Argument count and explicit argument-index errors are distinct.
    record(check_no_argument_error());
    record(check_error(std::string_view("{}{}"), zbm::tools::FormatError::NotEnoughFormatArguments, 9));
    record(check_error(std::string_view("{1}"), zbm::tools::FormatError::InvalidFormatArgumentNumber, 9));
    record(check_error(std::string_view("{2}"), zbm::tools::FormatError::InvalidFormatArgumentNumber, 9, 10));

    // H-05: signed and unsigned integer minima, maxima, and ordinary values.
    record(check_integer(std::numeric_limits<std::int8_t>::min(), "-128"));
    record(check_integer(std::numeric_limits<std::int8_t>::max(), "127"));
    record(check_integer(std::int8_t(-12), "-12"));
    record(check_integer(std::numeric_limits<std::uint8_t>::min(), "0"));
    record(check_integer(std::numeric_limits<std::uint8_t>::max(), "255"));
    record(check_integer(std::uint8_t(42), "42"));

    record(check_integer(std::numeric_limits<std::int16_t>::min(), "-32768"));
    record(check_integer(std::numeric_limits<std::int16_t>::max(), "32767"));
    record(check_integer(std::int16_t(-1234), "-1234"));
    record(check_integer(std::numeric_limits<std::uint16_t>::min(), "0"));
    record(check_integer(std::numeric_limits<std::uint16_t>::max(), "65535"));
    record(check_integer(std::uint16_t(4242), "4242"));

    record(check_integer(std::numeric_limits<std::int32_t>::min(), "-2147483648"));
    record(check_integer(std::numeric_limits<std::int32_t>::max(), "2147483647"));
    record(check_integer(std::int32_t(-123456), "-123456"));
    record(check_integer(std::numeric_limits<std::uint32_t>::min(), "0"));
    record(check_integer(std::numeric_limits<std::uint32_t>::max(), "4294967295"));
    record(check_integer(std::uint32_t(123456789), "123456789"));

    record(check_integer(std::numeric_limits<std::int64_t>::min(), "-9223372036854775808"));
    record(check_integer(std::numeric_limits<std::int64_t>::max(), "9223372036854775807"));
    record(check_integer(std::int64_t(-1234567890123LL), "-1234567890123"));
    record(check_integer(std::numeric_limits<std::uint64_t>::min(), "0"));
    record(check_integer(std::numeric_limits<std::uint64_t>::max(), "18446744073709551615"));
    record(check_integer(std::uint64_t(1234567890123ULL), "1234567890123"));

    return ok ? 0 : 1;
}
