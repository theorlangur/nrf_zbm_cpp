#ifndef ZB_META_CMD_HPP_
#define ZB_META_CMD_HPP_

#include "lib_object_pool.hpp"
#include "zbm_annotations.hpp"
#include <format>

namespace zbm
{
    static constexpr size_t kMaxAllowedArgumentSize = 100;

    template<class Func> requires std::is_function_v<Func>
    struct cmd_out_t
    {
        //std::meta::info -> parameter types
        static constexpr auto g_Params = []() consteval{
            auto params = std::meta::parameters_of(^^Func);
            return std::define_static_array(params);
        }();
        static constexpr size_t g_ParamsTotalSize = []() consteval -> size_t{
            size_t r = 0;
            for(auto p : g_Params)
                r += std::meta::size_of(p);
            return r;
        }();

        static_assert(g_Params.size() <= 10, "Too many arguments. Max 10 is supported");
    };

    struct short_addr_t
    {
        using addr_tag = void;
        uint16_t short_addr;
        uint8_t ep;
    };
    struct long_addr_t
    {
        using addr_tag = void;
        long_addr_t(zb_ieee_addr_t a, uint8_t e):
            ep(e)
        {
            memcpy(long_addr, a, sizeof(zb_ieee_addr_t));
        }
        zb_ieee_addr_t long_addr;
        uint8_t ep;
    };
    struct group_addr_t
    {
        using addr_tag = void;
        uint16_t group;
    };
    struct bind_id_addr_t
    {
        using addr_tag = void;
        uint8_t bind_table_id;
    };

    inline short_addr_t to_short(uint16_t _short, uint8_t ep) { return {_short, ep}; }
    inline long_addr_t to_long(zb_ieee_addr_t addr, uint8_t ep) { return {addr, ep}; }
    inline group_addr_t to_group(uint16_t group) { return {group}; }
    inline bind_id_addr_t to_bind_id(uint8_t id) { return {id}; }

    template<class C>
    concept is_zb_addr_type_c = requires{ typename C::addr_tag; };


    struct send_cmd_raw_config_t
    {
        bool default_response = true;
        bool aps_ack = true;
        bool cluster_specific = true;
        uint8_t *tsn = nullptr;
    };

    template<class... Args>
    [[nodiscard]] zb_ret_t send_cmd_raw(zb_bufid_t b, zb_callback_t cb, cmd_out_a cmd_a, cluster_rt_a clust_a, const zb_addr_u &addr, addr_mode_t mode, uint8_t dst_ep, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
#ifdef ZB_ZCL_SUPPORT_CLUSTER_SUBGHZ
        static_assert(false, "SubGHz is not supported by this command sender");
#endif
        uint16_t manu_code = clust_a.manuf_code != ZB_ZCL_MANUF_CODE_INVALID ? clust_a.manuf_code : cmd_a.manuf_code;
        frame_ctl_t f{.f{
            .cluster_specific = cfg.cluster_specific, 
                .manufacture_specific = manu_code != ZB_ZCL_MANUF_CODE_INVALID
                    , .direction = clust_a.role == role_t::Client ? frame_direction_t::ToServer : frame_direction_t::ToClient
                    , .disable_default_response = !cfg.default_response
        }};
        uint8_t* ptr = (uint8_t*)zb_zcl_start_command_header(b, f.u8, manu_code, cmd_a.id, cfg.tsn);
        uint8_t* init = ptr;
        template for(constexpr size_t i : std::ranges::views::indices(sizeof...(Args)))
        {
            auto serialize_result = serialize_to(args...[i], ptr, kMaxAllowedArgumentSize - (ptr - init));
            if (!serialize_result)
            {
                if (!cb)
                {
                    // No callback will take ownership of b on this error path.
                    zb_buf_free(b);
                }
                return RET_INVALID_PARAMETER;
            }
            ptr = *serialize_result;
        }

        auto res = zb_zcl_finish_and_send_packet_new(b, ptr, &addr, (uint8_t)mode/*addr mode*/, dst_ep, src_ep, ZB_AF_HA_PROFILE_ID, clust_a.id, cb, ZB_FALSE, !cfg.aps_ack, 0);
        // With SubGHz disabled, RET_CANCELLED is the device-disabled path where
        // ZBOSS has already freed b. Other errors leave it allocated.
        if (!cb && res != RET_OK && res != RET_CANCELLED)
        {
            zb_buf_free(b);
        }
        return res;
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster(zb_bufid_t b, zb_callback_t cb, const zb_addr_u &addr, addr_mode_t mode, uint8_t dst_ep, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        return send_cmd_raw<Args...>(b, cb, cmd_a, clust_a, addr, mode, dst_ep, src_ep, cfg, args...);
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster_to(zb_bufid_t b, zb_callback_t cb, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        return send_cmd_raw_cluster<cmd_a, clust_a, Args...>(b, cb, {.addr_short = 0}, addr_mode_t::NoAddr_NoEP, 0, src_ep, cfg, args...);
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster_to_short(short_addr_t a, zb_bufid_t b, zb_callback_t cb, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        return send_cmd_raw_cluster<cmd_a, clust_a, Args...>(b, cb, {.addr_short = a.short_addr}, addr_mode_t::Dst16EP, a.ep, src_ep, cfg, args...);
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster_to_long(long_addr_t a, zb_bufid_t b, zb_callback_t cb, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        zb_addr_u addr;
        std::memcpy(addr.addr_long, a.long_addr, sizeof(a.long_addr));
        return send_cmd_raw_cluster<cmd_a, clust_a, Args...>(b, cb, addr, addr_mode_t::Dst64EP, a.ep, src_ep, cfg, args...);
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster_to_group(group_addr_t a, zb_bufid_t b, zb_callback_t cb, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        return send_cmd_raw_cluster<cmd_a, clust_a, Args...>(b, cb, {.addr_short = a.group}, addr_mode_t::Group_NoEP, 0, src_ep, cfg, args...);
    }

    template<cmd_out_a cmd_a, cluster_rt_a clust_a, class... Args>
    zb_ret_t send_cmd_raw_cluster_to_bind_id(bind_id_addr_t a, zb_bufid_t b, zb_callback_t cb, uint8_t src_ep, send_cmd_raw_config_t cfg, Args const&...args)
    {
        return send_cmd_raw_cluster<cmd_a, clust_a, Args...>(b, cb, {.addr_short = 0}, addr_mode_t::EPAsBindTableId, a.bind_table_id, src_ep, cfg, args...);
    }

    template<std::meta::info cmd_mem>
    struct send_cmd_mem
    {
        using cmd_t = typename [:std::meta::type_of(cmd_mem):];
        static constexpr auto cmd_a = *get_sending_command_annotation(cmd_mem);
        static constexpr cluster_rt_a cluster_a = cluster_rt_a{*get_parent_cluster_annotation(cmd_mem)};
        static constexpr auto substitue_args = []() consteval{
            std::vector<std::meta::info> args;
            args.reserve(cmd_t::g_Params.size() + 2);
            args.push_back(std::meta::reflect_constant(cmd_a));
            args.push_back(std::meta::reflect_constant(cluster_a));
            args.insert(args.end(), cmd_t::g_Params.begin(), cmd_t::g_Params.end());
            return std::define_static_array(args);
        }();

        static_assert(cmd_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
        static constexpr auto to = []() consteval { constexpr auto f = std::meta::substitute(^^send_cmd_raw_cluster_to, substitue_args); return &[:f:]; }();
        static constexpr auto to_short = []() consteval { constexpr auto f = std::meta::substitute(^^send_cmd_raw_cluster_to_short, substitue_args); return &[:f:]; }();
        static constexpr auto to_long = []() consteval { constexpr auto f = std::meta::substitute(^^send_cmd_raw_cluster_to_long, substitue_args); return &[:f:]; }();
        static constexpr auto to_group = []() consteval { constexpr auto f = std::meta::substitute(^^send_cmd_raw_cluster_to_group, substitue_args); return &[:f:]; }();
        static constexpr auto to_bind_id = []() consteval { constexpr auto f = std::meta::substitute(^^send_cmd_raw_cluster_to_bind_id, substitue_args); return &[:f:]; }();
    };

    struct cmd_to_arg_t
    {
        const uint8_t *pData;
        size_t dataLeft;
        bool error = false;
        template<class A> requires ((alignof(A) == 1) && !serializable_c<A> && (sizeof(A) > sizeof(void*)))
        const A& extract()
        {
            const A *p = (const A*)pData;
            bool size_ok = dataLeft >= sizeof(A);
            bool value_ok = true;
            constexpr auto validator = get_attribute_validator_for_type<A>();
            if constexpr (validator)
                value_ok = size_ok && (validator(pData) == RET_OK);
            if (!size_ok || !value_ok)
            {
                static A g_Dummy;
                error = true;
                dataLeft = 0;
                return g_Dummy;
            }
            else
            {
                dataLeft -= sizeof(A);
            }
            pData += sizeof(A);
            return *p;
        }

        template<class A> requires (((alignof(A) > 1) || (sizeof(A) <= sizeof(void*))) && !serializable_c<A>)
        A extract()
        {
            static_assert(sizeof(A) <= 4, "type_t is too big");
            const A *p = (const A*)pData;
            bool size_ok = dataLeft >= sizeof(A);
            bool value_ok = true;
            constexpr auto validator = get_attribute_validator_for_type<A>();
            if constexpr (validator)
                value_ok = size_ok && (validator(pData) == RET_OK);
            if (!size_ok || !value_ok)
            {
                error = true;
                dataLeft = 0;
                return {};
            }
            else
                dataLeft -= sizeof(A);
            pData += sizeof(A);
            A ret;
            memcpy(&ret, p, sizeof(A));
            return ret;
        }

        template<serializable_c A>
        A extract()
        {
            A ret;
            if (auto res = ret.serialize_from(pData, dataLeft); !res)
            {
                error = true;
                dataLeft = 0;
                return {};
            }else
            {
                constexpr auto validator = get_attribute_validator_for_type<A>();
                if constexpr (validator)
                {
                    if (validator(pData) != RET_OK)
                    {
                        error = true;
                        dataLeft = 0;
                        return {};
                    }
                }
                size_t sz = *res - pData;
                dataLeft -= sz;
                pData = *res;
            }
            return ret;
        }
    };

    struct cmd_handling_result_t
    {
        zb_ret_t status = RET_OK;
        bool processed = true;
    };

    template<std::meta::info method, std::meta::info call_type, class T, class... FixedArgs>
    cmd_handling_result_t call_handler_method(T &o, std::span<uint8_t> raw_data, FixedArgs... fixedArgs)
    {
        static constexpr auto params = std::define_static_array(std::meta::parameters_of(call_type));
        return [&]<size_t... I>(std::index_sequence<I...>)//need to generate actual arguments
        {
            cmd_to_arg_t args(raw_data.data(), raw_data.size(), false);
            using extracted_tuple_t = std::tuple<decltype(args.extract<typename [:params[I + sizeof...(FixedArgs)]:]>())...>;
            extracted_tuple_t extracted_args{args.extract<typename [:params[I + sizeof...(FixedArgs)]:]>()...};

            //additional layer of calling is needed to be able to check for error during extracting arguments in 'args'
            return [&]<class... Args>(Args&&... extracted_args)->cmd_handling_result_t
            {
                if (args.error)
                    return {RET_ILLEGAL_REQUEST, true};
                else
                    return (o.[:method:])(fixedArgs..., std::forward<Args>(extracted_args)...);
            }(std::get<I>(extracted_args)...);
        }(std::make_index_sequence<params.size() - sizeof...(FixedArgs)>());
    }
}

#endif
