#ifndef ZBM_STR_HPP
#define ZBM_STR_HPP

#include "zbm_types.hpp"
#include <cstring>
#include <string_view>
#include <span>

namespace zbm
{
    struct str_view_t
    {
        const char *pStr;

        //operator void*() { return pStr; }
        uint8_t size() const { return pStr[0]; }
        std::string_view sv() const { return {pStr + 1, (uint8_t)pStr[0]}; }
        operator std::string_view() const { return sv(); }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, pStr, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len) return std::nullopt;
            pStr = (const char*)pSrc;
            size_t serialize_size = pSrc[0] + 1;
            pSrc += serialize_size;
            return pSrc;
        }
    };
    static_assert(serializable_c<str_view_t>);

    struct octet_view_t
    {
        const uint8_t *pData;

        uint8_t size() const { return pData[0]; }
        std::span<const uint8_t> data() const { return {pData + 1, pData[0]}; }
        operator std::span<const uint8_t>() const { return data(); }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, pData, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len) return std::nullopt;
            pData = pSrc;
            size_t serialize_size = pSrc[0] + 1;
            pSrc += serialize_size;
            return pSrc;
        }
    };
    static_assert(serializable_c<octet_view_t>);

    struct str_ref_t
    {
    protected:
        char sz = 0;

        static_assert(sizeof(char) == sizeof(uint8_t));
        static_assert(alignof(char) == alignof(uint8_t));

    public:
        uint8_t size() const { return sz; }
        std::string_view sv() const { return {&sz + 1, size()}; }
    };
    static_assert(sizeof(str_ref_t) == 1, "Some fundamental assumptions are failing");

    template<size_t N>
    struct str_buf_t: str_ref_t
    {
    private:
        char data[N];
    public:

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, this, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > N) return std::nullopt;
            sz = pSrc[0];
            std::memcpy(data, pSrc + 1, size());
            pSrc += size() + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit() { return N; }
        static constexpr type_t type_id() { return type_t::CharStr; }
        static zb_ret_t validate_value(const uint8_t *value) { return *value < N ? RET_OK : RET_ERROR; }

        template<size_t M> friend consteval bool valid_str_buf_layout();
    };

    struct octet_ref_t
    {
    protected:
        uint8_t sz = 0;

    public:
        uint8_t size() const { return sz; }
        std::span<const uint8_t> sv() const { return {&sz + 1, sz}; }
    };

    template<size_t N>
    struct octet_buf_t: octet_ref_t
    {
    private:
        uint8_t data[N];

    public:
        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, this, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > N) return std::nullopt;
            sz = pSrc[0];
            std::memcpy(data, pSrc + 1, sz);
            pSrc += sz + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit() { return N; }
        static constexpr type_t type_id() { return type_t::OctetStr; }
        static zb_ret_t validate_value(const uint8_t *value) { return *value < N ? RET_OK : RET_ERROR; }

        template<size_t M> friend consteval bool valid_octet_buf_layout();
    };

    template<size_t N>
    consteval bool valid_str_buf_layout()
    {
        return std::meta::offset_of(^^str_buf_t<N>::data).bytes == sizeof(str_ref_t)
            && sizeof(str_buf_t<N>) == sizeof(str_ref_t) + N;
    }
    static_assert(valid_str_buf_layout<4>(), "Some fundamental assumptions are failing");

    template<size_t N>
    consteval bool valid_octet_buf_layout()
    {
        return std::meta::offset_of(^^octet_buf_t<N>::data).bytes == sizeof(octet_ref_t)
            && sizeof(octet_buf_t<N>) == sizeof(octet_ref_t) + N;
    }
    static_assert(valid_octet_buf_layout<4>(), "Some fundamental assumptions are failing");

    template<size_t N>
    struct str_t
    {
        char name[N];
        static_assert(sizeof(char) == sizeof(uint8_t));
        static_assert(alignof(char) == alignof(uint8_t));

        template<size_t M, size_t...idx>
        constexpr str_t(std::index_sequence<idx...>, const char (&n)[M]):
            name{ M-1, n[idx]... }
        {
        }

        template<size_t M>
        constexpr str_t(const char (&n)[M]):
            str_t(std::make_index_sequence<M-1>(), n)
        {
        }

        constexpr str_t():
            name{0}
        {
        }

        size_t capacity() const { return N - 1; }
        size_t size() const { return uint8_t(*name); }
        std::string_view sv() const { return {name + 1, size()}; }
        str_view_t zsv() const { return {name}; }

        template<size_t M>
        str_t<N>& operator=(const char (&n)[M])
        {
            static_assert(M <= N, "String literal is too big");
            name[0] = M - 1;
            std::memcpy(name + 1, n, M - 1);
            return *this;
        }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, this, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > (N - 1)) return std::nullopt;
            uint8_t sz = pSrc[0];
            std::memcpy(name, pSrc, sz + 1);
            pSrc += sz + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit()
        {
            return N;
        }

        static constexpr type_t type_id() { return type_t::CharStr; }
        static zb_ret_t validate_value(const uint8_t *value) { return *value < N ? RET_OK : RET_ERROR; }
    };

    template<char... c>
    constexpr str_t<sizeof...(c) + 1> operator ""_zstr()
    {
        constexpr uint8_t N = sizeof...(c) + 1;
        static_assert(N < 255, "String too long");
        return str_t<N>{.name={N - 1, c...}};
    }

    template<size_t N>
    struct bin_t
    {
        uint8_t data[N];

        template<class T, size_t M, size_t...idx>
        constexpr bin_t(std::index_sequence<idx...>, std::array<T, M> const &n):
            data{ M, n[idx]... }
        {
            static_assert(M < N, "Binary data is too big");
        }

        template<class T, size_t M>
        constexpr bin_t(std::array<T, M> const& n):
            bin_t(std::make_index_sequence<M>(), n)
        {
        }

        constexpr bin_t():
            data{0}
        {
        }

        size_t size() const { return data[0]; }
        std::span<const uint8_t> sv() const { return {data + 1, size()}; }

        template<size_t M>
        bin_t<N>& operator=(std::array<uint8_t, M> const& n)
        {
            static_assert(M < N, "String literal is too big");
            data[0] = M;
            std::memcpy(data + 1, n.data(), M);
            return *this;
        }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = size() + 1;
            if (len >= serialize_size)
            {
                std::memcpy(pDst, this, serialize_size);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > (N - 1)) return std::nullopt;
            uint8_t sz = pSrc[0];
            std::memcpy(data, pSrc, sz + 1);
            pSrc += sz + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit()
        {
            return N;
        }

        static constexpr type_t type_id() { return type_t::OctetStr; }
        static zb_ret_t validate_value(const uint8_t *value) { return *value < N ? RET_OK : RET_ERROR; }
    };

    template<class T, size_t N> requires (std::is_trivially_copyable_v<T>
            && std::is_trivially_constructible_v<T>)
    struct bin_typed_array_t
    {
        using raw_obj_t = std::array<uint8_t, sizeof(T)>;
        using raw_t = std::array<uint8_t, N*sizeof(T)>;
        uint8_t len_bytes;
        raw_t data;

        template<size_t M, size_t... idx>
            constexpr bin_typed_array_t(
                    std::index_sequence<idx...>,
                    const std::array<T, M>& values):
                len_bytes{sizeof(T) * M},
            data{}
        {
            static_assert(sizeof(T) * M <= 255);

            auto copy_element = [this]<size_t I>(const T& value)
            {
                constexpr size_t offset = I * sizeof(T);
                const auto bytes =
                    std::bit_cast<std::array<uint8_t, sizeof(T)>>(value);

                for (size_t i = 0; i < bytes.size(); ++i)
                    data[offset + i] = bytes[i];
            };

            (copy_element.template operator()<idx>(values[idx]), ...);
        }

        template<size_t M>
        constexpr bin_typed_array_t(std::array<T, M> const& n):
            bin_typed_array_t(std::make_index_sequence<M>(), n)
        {
        }

        constexpr bin_typed_array_t():
            len_bytes{0}
            , data{}
        {
        }

        operator void*() { return this; }
        bool valid() const { return len_bytes <= size_bytes() && (len_bytes % sizeof(T)) == 0; }
        size_t size() const { return len_bytes / sizeof(T); }
        size_t raw_size() const { return len_bytes; }
        static constexpr size_t max_size() { return N; }
        static constexpr size_t size_bytes() { return N * sizeof(T); }

        template<class Me> requires (alignof(T) > 1)
        T operator[](this Me const& t, size_t i) { 
            T res;
            std::memcpy(&res, t.data.data() + i*sizeof(T), sizeof(T));
            return res; 
        }

        template<class Me> requires (alignof(T) == 1)
        auto& operator[](this Me const& t, size_t i) { 
            auto *pRaw = t.data.data() + i*sizeof(T);
            return *std::start_lifetime_as<T>(pRaw);
        }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = raw_size() + 1;
            if (valid() && len >= serialize_size)
            {
                *pDst = len_bytes;
                std::memcpy(pDst + 1, data.data(), len_bytes);
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > size_bytes()) return std::nullopt;
            if ((pSrc[0] % sizeof(T)) != 0) return std::nullopt;
            len_bytes = pSrc[0];
            std::memcpy(data.data(), pSrc + 1, len_bytes);
            pSrc += len_bytes + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit()
        {
            return size_bytes() + 1;
        }

        static constexpr type_t type_id() { return type_t::OctetStr; }
        static zb_ret_t validate_value(const uint8_t *value)
        {
            if (*value > size_bytes())
                return RET_ERROR;
            if (*value % sizeof(T) != 0)
                return RET_ERROR;
            return RET_OK;
        }
    };

    template<class T> requires (std::is_trivially_copyable_v<T>
            && sizeof(T) <= 255)
    struct bin_typed_t
    {
        using raw_t = std::array<uint8_t, sizeof(T)>;
        uint8_t len_bytes;
        raw_t data;

        constexpr bin_typed_t(T d = {}):
            len_bytes{sizeof(T)},
            data{std::bit_cast<raw_t>(d)}
        {
        }

        T* operator->() requires (alignof(T) == 1) { return std::start_lifetime_as<T>(data); }
        operator T&() requires (alignof(T) == 1) { return *std::start_lifetime_as<T>(data); }
        operator const T&() const requires (alignof(T) == 1) { return *std::start_lifetime_as<T>(data); }

        operator T() requires (alignof(T) > 1) { 
            return std::bit_cast<T>(data);
        }

        std::optional<uint8_t*> serialize_to(uint8_t *pDst, size_t len) const
        {
            size_t serialize_size = sizeof(T) + 1;
            if (len >= serialize_size)
            {
                *pDst = sizeof(T);
                std::memcpy(pDst + 1, data.data(), sizeof(T));
                pDst += serialize_size;
                return pDst;
            }
            return std::nullopt;
        }

        std::optional<const uint8_t*> serialize_from(const uint8_t *pSrc, size_t len)
        {
            if (len < 1) return std::nullopt;
            if (pSrc[0] >= len || pSrc[0] > sizeof(T)) return std::nullopt;
            if (pSrc[0] != sizeof(T)) return std::nullopt;
            len_bytes = sizeof(T);
            std::memcpy(data.data(), pSrc + 1, sizeof(T));
            pSrc += len_bytes + 1;
            return pSrc;
        }

        static constexpr size_t serialize_limit()
        {
            return sizeof(T) + 1;
        }

        static constexpr type_t type_id() { return type_t::OctetStr; }
        static zb_ret_t validate_value(const uint8_t *value)
        {
            if (*value != sizeof(T))
                return RET_ERROR;

            if constexpr (validatable_c<T>)
                return T::validate_value(value + 1);
            else
                return RET_OK;
        }
    };

    //NOTE: user of bin_view_t is responsible for making sure pData + 1 points to an object of type T within its lifetime
    template<class T>
    struct bin_view_t
    {
        const uint8_t *pData;

        static constexpr bool kRefOk = (alignof(T) == 1) && (sizeof(T) > sizeof(T*)) && std::is_implicit_lifetime_v<T>;

        static constexpr type_t type_id() { return type_t::OctetStr; }

        T* operator->() requires (kRefOk) { return (T*)(pData + 1); }
        operator T&() requires (kRefOk) { return *(T*)(pData + 1); }
        operator const T&() const requires (kRefOk) { return *(T*)(pData + 1); }

        operator T() const requires (!kRefOk)
        {
            static_assert(sizeof(T) <= 8, "Too big of a type to pass by value");
            static_assert(std::is_default_constructible_v<T>);
            static_assert(std::is_trivially_copyable_v<T>);
            T v;
            std::memcpy(&v, pData + 1, sizeof(T));
            return v;
        }
    };
}
#endif
