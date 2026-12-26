#ifndef ZB_META_DEVICE_HPP_
#define ZB_META_DEVICE_HPP_

#include "zbm_ep.hpp"

namespace zbm
{
    template<std::meta::info cluster_ref, std::meta::info cluster_mem, std::meta::info ep_mem_decl>
    consteval uint8_t get_cluster_handling_needs()
    {
        using cluster_desc_t = typename [:std::meta::substitute(^^cluster_t, {
                std::meta::reflect_constant(cluster_ref),
                std::meta::reflect_constant(cluster_mem)
                }):];
        return cluster_desc_t::template get_handling_needs_for_ep<ep_mem_decl>();
    }

    template<std::meta::info cluster_ref, std::meta::info cluster_mem, std::meta::info ep_mem_decl>
    consteval bool has_cluster_pre_init()
    {
        using cluster_desc_t = typename [:std::meta::substitute(^^cluster_t, {
                std::meta::reflect_constant(cluster_ref),
                std::meta::reflect_constant(cluster_mem)
                }):];
        constexpr auto i = cluster_desc_t::g_ClusterA;
        return i.pre_init != nullptr;
    }

    template<std::meta::info dev_data_ref>
    consteval std::vector<cluster_global_info_t> analyze_global_cluster_info(auto ep_info_list)
    {
        std::vector<cluster_global_info_t> res;
        auto find_entry = [&](uint16_t cluster_id, role_t role)
        {
            for(auto i = res.begin(); i != res.end(); ++i)
            {
                if (i->id == cluster_id && i->role == role)
                    return i;
            }
            return res.end();
        };
        static constexpr auto ep_list = std::define_static_array(extract_ep_from_device(dev_data_ref));
        template for(constexpr auto ei : ep_list)
        {
            constexpr auto ep_type_refl = std::meta::remove_cvref(std::meta::type_of(ei.ep));
            static constexpr auto cluster_list = std::define_static_array(extract_clusters_from_ep(ep_type_refl));
            template for(constexpr auto ci : cluster_list)
            {
                constexpr auto cluster_ref = std::meta::reflect_object([:dev_data_ref:].[:ei.ep:].[:ci.cluster:]);
                constexpr auto needs = get_cluster_handling_needs<cluster_ref, ci.cluster, ei.ep>();

                bool needs_add_handler = needs != 0;

                if (needs_add_handler)
                {
                    auto cluster_global_info_entry = find_entry(ci.annotation.id, ci.annotation.role);
                    if (cluster_global_info_entry == res.end())
                        res.emplace_back(ci.annotation.id, ci.annotation.role, 0);
                    else
                        ++cluster_global_info_entry->addHandlerDepth;
                }
            }
        }
        auto part_it = std::partition(res.begin(), res.end(), [](auto &i){ return i.addHandlerDepth > 0; });
        res.resize(std::distance(res.begin(), part_it));
        return res;
    }

    // Keep this separate from the duplicate-handler list: that list is filtered to
    // entries with additional handlers and therefore cannot represent pre-init-only clusters.
    template<std::meta::info dev_data_ref>
    consteval bool has_pre_init_custom_handling_conflict(auto ep_info_list)
    {
        std::vector<cluster_global_info_t> pre_init_clusters;
        std::vector<cluster_global_info_t> custom_clusters;
        auto add_cluster = [](auto& clusters, uint16_t id, role_t role)
        {
            for (auto const& cluster : clusters)
                if (cluster.id == id && cluster.role == role)
                    return;
            clusters.push_back({id, role, 0});
        };

        static constexpr auto ep_list = std::define_static_array(extract_ep_from_device(dev_data_ref));
        template for(constexpr auto ei : ep_list)
        {
            constexpr auto ep_type_refl = std::meta::remove_cvref(std::meta::type_of(ei.ep));
            static constexpr auto cluster_list = std::define_static_array(extract_clusters_from_ep(ep_type_refl));
            template for(constexpr auto ci : cluster_list)
            {
                constexpr auto cluster_ref = std::meta::reflect_object([:dev_data_ref:].[:ei.ep:].[:ci.cluster:]);
                constexpr auto needs = get_cluster_handling_needs<cluster_ref, ci.cluster, ei.ep>();
                constexpr auto pre_init = has_cluster_pre_init<cluster_ref, ci.cluster, ei.ep>();
                if (pre_init)
                    add_cluster(pre_init_clusters, ci.annotation.id, ci.annotation.role);
                if (needs != 0)
                    add_cluster(custom_clusters, ci.annotation.id, ci.annotation.role);
            }
        }

        for (auto const& pre_init_cluster : pre_init_clusters)
            for (auto const& custom_cluster : custom_clusters)
                if (pre_init_cluster.id == custom_cluster.id && pre_init_cluster.role == custom_cluster.role)
                    return true;
        return false;
    }

    template<std::meta::info dev_data_ref, size_t N>
    consteval cluster_global_info_list_t<N> get_global_cluster_info_as_array(auto ep_info_list)
    {
        cluster_global_info_list_t<N> res;
        auto global_info_list = analyze_global_cluster_info<dev_data_ref>(ep_info_list);
        for(size_t i = 0; i < global_info_list.size(); ++i)
            res[i] = global_info_list[i];
        return res;
    }

    struct ep_refl_info
    {
        std::meta::info mem_decl;
        std::meta::info obj_ref;
    };

    template<std::meta::info dev_data_ref>
    consteval auto get_all_ep_ref()
    {
        std::vector<ep_refl_info> refs;
        template for(constexpr auto ei : define_static_array(extract_ep_from_device(dev_data_ref)))
            refs.emplace_back(ei.ep, std::meta::reflect_object([:dev_data_ref:].[:ei.ep:]));
        return define_static_array(refs);
    }

    template<std::meta::info dev_data_ref>
    struct device_full_t
    {
        static constexpr auto ep_info_list = define_static_array(extract_ep_from_device(dev_data_ref));
        static constexpr bool pre_init_custom_handling_conflict = has_pre_init_custom_handling_conflict<dev_data_ref>(ep_info_list);
        static_assert(!pre_init_custom_handling_conflict,
                "ZBOSS pre_init and custom cluster handling are mutually exclusive (commands, validators, write hooks/autosave)");
        static constexpr auto global_info_list = define_static_array(analyze_global_cluster_info<dev_data_ref>(ep_info_list));
        static constexpr auto global_info_list_array = get_global_cluster_info_as_array<dev_data_ref, global_info_list.size()>(ep_info_list);
        static constexpr auto ep_list = get_all_ep_ref<dev_data_ref>();

        template<size_t I>
        using ep_storage_t = ep_create_t<ep_list[I].mem_decl, ep_list[I].obj_ref, global_info_list_array>;

        constexpr device_full_t():
            device_full_t(std::make_index_sequence<ep_list.size()>{})
        {
        }

        zb_af_device_ctx_t* device_context() { return &ctx; }

        void init()
        {
            template for(constexpr size_t i : std::ranges::views::indices(ep_list.size()))
            {
                constexpr auto ep_a = try_get_ep_annotation(ep_list[i].mem_decl);
                if constexpr (ep_a)
                    ep_storage_t<i>::value.init();
            }
        }

        template<uint8_t EP>
        constexpr auto& ep()
        {
            template for(constexpr size_t i : std::ranges::views::indices(ep_list.size()))
            {
                constexpr auto ep_a = try_get_ep_annotation(ep_list[i].mem_decl);
                if constexpr (ep_a)
                {
                    if constexpr (ep_a->ep == EP)
                        return ep_storage_t<i>::value;
                }
            }
        }

        template<uint8_t EP>
        constexpr auto& clusters()
        {
            template for(constexpr size_t i : std::ranges::views::indices(ep_list.size()))
            {
                constexpr auto ep_a = try_get_ep_annotation(ep_list[i].mem_decl);
                if constexpr (ep_a)
                {
                    if constexpr (ep_a->ep == EP)
                        return ep_storage_t<i>::clusters;
                }
            }
        }
    protected:
        template<size_t... I>
        constexpr device_full_t(std::index_sequence<I...>):
            endpoints{
                &ep_storage_t<I>::value.ep_data.ep...
            },
            ctx{
                .ep_count = ep_list.size(),
                .ep_desc_list = endpoints
            }
        {}

        zb_af_endpoint_desc_t *endpoints[ep_list.size()];
        zb_af_device_ctx_t ctx;
    };
}

#endif
