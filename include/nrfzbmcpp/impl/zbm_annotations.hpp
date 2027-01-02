#ifndef ZB_META_ANNOTATIONS_HPP_
#define ZB_META_ANNOTATIONS_HPP_

#include "zbm_types.hpp"
#include "zbm_serialize.hpp"
#include <flat_set>
#include <algorithm>

namespace zbm
{
    struct attribute_a
    {
        using value_checker_t = zb_ret_t(*)(const zb_uint8_t *value);

        zb_uint16_t id;
        access_t a = access_t::Read;
        type_t type = type_t::Invalid;//infer from type
        value_checker_t validator = {};                     

        constexpr inline bool has_access(access_t _a) const { return a & _a; } 
        constexpr inline bool is_cvc() const { 
            if (a & access_t::Report)
            {
                switch(type)
                {
                    case type_t::S8:
                    case type_t::U8:
                    case type_t::S16:
                    case type_t::U16:
                    case type_t::S24:
                    case type_t::U24:
                    case type_t::S32:
                    case type_t::U32:
                    case type_t::Float:
                    case type_t::HalfFloat:
                    case type_t::Double:
                        return true;
                    default:
                        break;
                }
            }
            return false;
        } 
    };

    struct cmd_a
    {
        uint8_t id;
    };

    struct cmd_in_a: cmd_a
    {
    };

    static const constexpr uint32_t kCmdTimeoutDefault = uint32_t(-1);
    struct cmd_out_a: cmd_a
    {
        uint16_t manuf_code = ZB_ZCL_MANUF_CODE_INVALID;
        uint32_t timeout_ms = 0;
    };

    struct cluster_a
    {
        zb_uint16_t id;
        zb_uint16_t rev = 1;
        role_t        role = role_t::Server;
        zb_uint16_t manuf_code = ZB_ZCL_MANUF_CODE_INVALID;
        void (*pre_init)() = nullptr;
        std::meta::info handler{};//a type that can be constructed with a reference to a cluster type
        bool unique = false;//if true - cluster may appear only once across all endpoints

        consteval bool operator==(cluster_a const&) const = default;
        consteval bool operator<(cluster_a const& rhs) const { return role < rhs.role; }
        consteval bool operator<=(cluster_a const& rhs) const { return role <= rhs.role; }
        consteval bool operator>(cluster_a const& rhs) const { return role > rhs.role; }
        consteval bool operator>=(cluster_a const& rhs) const { return role >= rhs.role; }
    };

    //version of cluster_a available at runtime
    //cluster_a cannot be directly because of write_attr_hook_meta
    struct cluster_rt_a
    {
        consteval cluster_rt_a(cluster_a a):id(a.id), rev(a.rev), role(a.role), manuf_code(a.manuf_code){}
        zb_uint16_t id;
        zb_uint16_t rev;
        role_t        role;
        zb_uint16_t manuf_code;
    };

    struct cluster_overide_a
    {
        std::meta::info handler{};
    };

    struct ep_a
    {
        zb_uint8_t ep;
        zb_uint16_t dev_id;
        zb_uint8_t dev_ver;
        uint8_t cmd_queue_depth = 2;//0 - auto
        uint8_t read_attribute_support = 0;
        uint16_t profile_id = ZB_AF_HA_PROFILE_ID;
    };

    inline constexpr zb_zcl_attr_t g_LastAttribute{
        .id = ZB_ZCL_NULL_ID,
        .type = ZB_ZCL_ATTR_TYPE_NULL,
        .access = (zb_uint8_t)access_t::None,
        .manuf_code = ZB_ZCL_NON_MANUFACTURER_SPECIFIC,
        .data_p = nullptr
    };

    struct ep_base_cfg_t
    {
        size_t server_clusters = 0;
        size_t client_clusters = 0;
        size_t reporting_attributes = 0;
        size_t cvc_attributes = 0;

        constexpr ep_base_cfg_t& operator+=(ep_base_cfg_t r)
        {
            server_clusters += r.server_clusters;
            client_clusters += r.client_clusters;
            reporting_attributes += r.reporting_attributes;
            cvc_attributes += r.cvc_attributes;
            return *this;
        }
        constexpr bool operator==(const ep_base_cfg_t&) const = default;
    };

    struct ep_with_annotation
    {
        std::meta::info ep;
        ep_a annotation;
    };
    consteval std::vector<ep_with_annotation> extract_ep_from_device(std::meta::info device)
    {
        std::meta::info device_type = std::meta::remove_cvref(std::meta::type_of(device));
        auto mems = std::meta::nonstatic_data_members_of(device_type, std::meta::access_context::current());
        std::vector<ep_with_annotation> eps;
        for(auto mem_ep : mems)
        {
            auto ep_annotations = std::meta::annotations_of_with_type(mem_ep, ^^zbm::ep_a);
            if (!ep_annotations.empty())
                eps.emplace_back(mem_ep, std::meta::extract<ep_a>(ep_annotations[0]));
        }
        return eps;
    }

    consteval std::optional<ep_a> try_get_ep_annotation(std::meta::info ep_mem)
    {
        if (ep_mem != std::meta::info{})
        {
            auto ep_annotations = std::meta::annotations_of_with_type(ep_mem, ^^zbm::ep_a);
            if (!ep_annotations.empty())
                return std::meta::extract<ep_a>(ep_annotations[0]);
        }
        return std::nullopt;
    }

    template<class T>
    zb_ret_t enum_attribute_validator(const zb_uint8_t *value)
    {
        static_assert(std::is_enum_v<T>, "Only enum types are expected here");
        static_assert(sizeof(T) <= 2, "Not bigger than 16 bits");
        const T *v = reinterpret_cast<const T*>(value);
        //should check if value is one of the defined enum values
        template for(constexpr auto e : std::define_static_array(std::meta::enumerators_of(^^T)))
            if ([:e:] == *v) return RET_OK;
        return RET_ERROR;
    }

    inline zb_ret_t bool_attribute_validator(const zb_uint8_t *value)
    {
        switch(*value)
        {
            case 0:
            case 1:
                return RET_OK;
            default:
                return RET_ERROR;
        }
    }

    template<class T>
    consteval attribute_a::value_checker_t get_attribute_validator_for_type()
    {
        if constexpr (validatable_c<T>)
            return &T::validate_value;
        else if constexpr (std::is_enum_v<T>)
            return &enum_attribute_validator<T>;
        else if constexpr (std::is_same_v<T, bool>)
            return &bool_attribute_validator;
        else
            return {};
    }

    consteval attribute_a derive_member_annotation(std::meta::info mem, std::meta::info declared_a)
    {
        attribute_a res = std::meta::extract<attribute_a>(declared_a);
        if (res.type == type_t::Invalid)
        {
            //need to derive type
            auto mem_type = std::meta::type_of(mem);
            auto type_to_type_id_inst = std::meta::substitute(^^type_to_type_id, {mem_type});
            auto get_type = std::meta::extract<type_t(*)()>(type_to_type_id_inst);
            res.type = get_type();
        }

        if (!res.validator)
        {
            //try and provide the default
            auto mem_type = std::meta::type_of(mem);
            auto get_type_validator_inst = std::meta::substitute(^^get_attribute_validator_for_type, {mem_type});
            auto get_type_validator = std::meta::extract<attribute_a::value_checker_t(*)()>(get_type_validator_inst);
            res.validator = get_type_validator();
        }
        return res;
    }

    consteval attribute_a get_attribute_annotation(std::meta::info user_attr_mem)
    {
        auto attribute_annotations = std::meta::annotations_of_with_type(user_attr_mem, ^^zbm::attribute_a);
        if (!attribute_annotations.empty())
            return derive_member_annotation(user_attr_mem, attribute_annotations[0]);
        return {};
    }

    consteval std::optional<attribute_a> try_get_attribute_annotation(std::meta::info user_attr_mem)
    {
        if (user_attr_mem != std::meta::info{})
        {
            auto attribute_annotations = std::meta::annotations_of_with_type(user_attr_mem, ^^zbm::attribute_a);
            if (!attribute_annotations.empty())
                return derive_member_annotation(user_attr_mem, attribute_annotations[0]);
        }
        return std::nullopt;
    }

    consteval std::optional<cluster_a> get_cluster_annotation(std::meta::info r_cluster)
    {
        if (r_cluster == std::meta::info{})
            return std::nullopt;

        cluster_overide_a over;
        if (!std::meta::is_type(r_cluster))
        {
            auto override_annotation = std::meta::annotations_of_with_type(r_cluster, ^^cluster_overide_a);
            if (override_annotation.size())
                over = std::meta::extract<cluster_overide_a>(override_annotation[0]);
        }
        std::meta::info cluster_type = std::meta::dealias(r_cluster);
        if (!std::meta::is_type(cluster_type))
            cluster_type = std::meta::type_of(r_cluster);
        cluster_type = std::meta::remove_cvref(cluster_type);
        std::vector<std::meta::info> annotations;
        do
        {
            annotations = std::meta::annotations_of_with_type(cluster_type, ^^zbm::cluster_a);
            if (!annotations.empty())
                break;
            if (!std::meta::is_complete_type(cluster_type) || !std::meta::is_class_type(cluster_type))
                break;
            auto bases = std::meta::bases_of(cluster_type, std::meta::access_context::current());
            if (bases.empty())
                break;
            cluster_type = std::meta::type_of(bases[0]);
        }while(true);

        if (!annotations.empty())
        {
            auto a = annotations[0];
            cluster_a res = std::meta::extract<cluster_a>(a);
            if (over.handler != std::meta::info{})
                res.handler = over.handler;
            return res;
        }
        return std::nullopt;
    }

    consteval std::optional<cluster_a> get_parent_cluster_annotation(std::meta::info mem)
    {
        return get_cluster_annotation(std::meta::parent_of(mem));
    }

    consteval std::optional<cmd_out_a> get_sending_command_annotation(std::meta::info cmd_out_ref_refl)
    {
        auto cmd_annotations = std::meta::annotations_of_with_type(cmd_out_ref_refl, ^^zbm::cmd_out_a);
        if (!cmd_annotations.empty())
            return std::meta::extract<cmd_out_a>(cmd_annotations[0]);
        return std::nullopt;
    }

    struct cluster_with_annotation
    {
        std::meta::info cluster;
        cluster_a annotation;
    };
    consteval std::vector<cluster_with_annotation> extract_clusters_from_ep(std::meta::info ep)
    {
        std::meta::info ep_type = ep;
        if (!std::meta::is_type(ep_type))
            ep_type = std::meta::remove_cvref(std::meta::type_of(ep_type));
        auto mems = std::meta::nonstatic_data_members_of(ep_type, std::meta::access_context::current());
        std::vector<cluster_with_annotation> clusters;
        for(auto mem_cluster : mems)
        {
            auto cluster_annotations = get_cluster_annotation(mem_cluster);
            if (cluster_annotations)
                clusters.emplace_back(mem_cluster, *cluster_annotations);
        }
        //sort clusters: first server, then client. cluster_a knows how, see operator<
        std::ranges::sort(clusters, {}, &cluster_with_annotation::annotation);
        return clusters;
    }

    struct attribute_with_annotation
    {
        std::meta::info attribute;
        attribute_a annotation;
    };
    consteval std::vector<attribute_with_annotation> extract_attributes_from_cluster(std::meta::info cluster)
    {
        ep_base_cfg_t res;
        std::meta::info cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster));
        auto mems = refl::nsdms_with_parents(cluster_type);
        std::vector<attribute_with_annotation> attributes;
        for(auto mem_attr : mems)
        {
            auto attribute_annotations = std::meta::annotations_of_with_type(mem_attr, ^^zbm::attribute_a);
            if (!attribute_annotations.empty())
            {
                auto derived_a = derive_member_annotation(mem_attr, attribute_annotations[0]);
                attributes.emplace_back(mem_attr, derived_a);
            }
        }
        return attributes;
    }

    struct cmd_in_with_annotation
    {
        std::meta::info cmd;
        cmd_in_a annotation;
    };
    consteval std::vector<cmd_in_with_annotation> extract_incoming_commands_from_cluster(std::meta::info cluster)
    {
        ep_base_cfg_t res;
        std::meta::info cluster_type = cluster;
        if (!std::meta::is_type(cluster_type))
            cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster_type));
        auto mems = refl::nsdms_with_parents(cluster_type);
        std::vector<cmd_in_with_annotation> cmds;
        for(auto mem_attr : mems)
        {
            auto cmd_annotations = std::meta::annotations_of_with_type(mem_attr, ^^zbm::cmd_in_a);
            if (!cmd_annotations.empty())
                cmds.emplace_back(mem_attr, std::meta::extract<cmd_in_a>(cmd_annotations[0]));
        }
        return cmds;
    }

    struct cmd_out_with_annotation
    {
        std::meta::info cmd;
        cmd_out_a annotation;
    };
    consteval std::vector<cmd_out_with_annotation> extract_sending_commands_from_cluster(std::meta::info cluster)
    {
        ep_base_cfg_t res;
        std::meta::info cluster_type = cluster;
        if (!std::meta::is_type(cluster_type))
            cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster_type));
        auto mems = refl::nsdms_with_parents(cluster_type);
        std::vector<cmd_out_with_annotation> cmds;
        for(auto mem_attr : mems)
        {
            auto cmd_annotations = std::meta::annotations_of_with_type(mem_attr, ^^zbm::cmd_out_a);
            if (!cmd_annotations.empty())
                cmds.emplace_back(mem_attr, std::meta::extract<cmd_out_a>(cmd_annotations[0]));
        }
        return cmds;
    }

    consteval ep_base_cfg_t analyze_cluster(std::meta::info r_cluster)
    {
        ep_base_cfg_t res;
        auto mems = refl::nsdms_with_parents(r_cluster);
        for(auto m : mems)
        {
            auto annotations = std::meta::annotations_of_with_type(m, ^^zbm::attribute_a);
            if (!annotations.empty())
            {
                auto attr_desc = derive_member_annotation(m, annotations[0]);
                res.reporting_attributes += (attr_desc.a & access_t::Report) ? 1 : 0;
                res.cvc_attributes += attr_desc.is_cvc();
            }
        }
        auto cluster_annotation = get_cluster_annotation(r_cluster);
        if (cluster_annotation)
        {
            auto cluster_desc = *cluster_annotation;
            if (cluster_desc.role == role_t::Server)
                res.server_clusters += 1;
            else if (cluster_desc.role == role_t::Client)
                res.client_clusters += 1;
        }
        return res;
    }

    consteval ep_base_cfg_t analyze_clusters(std::vector<std::meta::info> r_clusters)
    {
        ep_base_cfg_t res;
        for(auto c : r_clusters)
            res += analyze_cluster(c);
        return res;
    }

    consteval std::meta::info verify_clusters_in_ep(std::meta::info ep_type)
    {
        struct cluster_id_t
        {
            unsigned id;
            role_t role;

            constexpr bool operator<(const cluster_id_t &rhs) const
            {
                if (id != rhs.id) return id < rhs.id;
                return role < rhs.role;
            }
        };
        auto mems = std::meta::nonstatic_data_members_of(ep_type, std::meta::access_context::current());
        std::flat_set<cluster_id_t> clusters;
        for(auto m : mems)
        {
            auto cluster_type_t = std::meta::type_of(m);
            auto cluster_annotations = get_cluster_annotation(cluster_type_t);
            if (cluster_annotations)
            {
                auto cluster_desc = *cluster_annotations;
                cluster_id_t t{cluster_desc.id, cluster_desc.role};
                if (clusters.contains(t))
                    return m;
                clusters.insert(t);
            }
        }
        return std::meta::info{};
    }

    template<class Annotation>
    consteval std::meta::info verify_member_in_cluster(std::meta::info cluster_type)
    {
        auto mems = refl::nsdms_with_parents(cluster_type);
        std::flat_set<unsigned> unique_mems;
        for(auto m : mems)
        {
            auto annotations = std::meta::annotations_of_with_type(m, ^^Annotation);
            if (!annotations.empty())
            {
                auto desc = std::meta::extract<Annotation>(annotations[0]);
                if (unique_mems.contains(desc.id))
                    return m;
                unique_mems.insert(desc.id);
            }
        }
        return std::meta::info{};
    }
}

#endif
