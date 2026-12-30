#ifndef ZB_META_CLUSTER_HPP_
#define ZB_META_CLUSTER_HPP_

#include "zbm_types.hpp"
#include "zbm_serialize.hpp"
#include "zbm_device_const_init.hpp"
#include "zbm_annotations.hpp"
#include "zbm_persist.hpp"
#include "zbm_cluster_impl.hpp"
#include "zbm_cmd.hpp"

namespace zbm
{
    template<std::meta::info cluster_r, std::meta::info ep_mem_decl>
    consteval bool cluster_needs_init()
    {
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_r)):];
        constexpr auto i = cluster_desc_t::g_ClusterA;
        return i.pre_init || (cluster_desc_t::template get_handling_needs_for_ep<ep_mem_decl>() != 0);
    }

    constexpr static  uint8_t kNeedsValueChecker = 0x01;
    constexpr static  uint8_t kNeedsCmdHandler = 0x02;
    constexpr static  uint8_t kNeedsWriteHook = 0x04;
    constexpr static  uint8_t kNeedsAll = kNeedsValueChecker | kNeedsCmdHandler | kNeedsWriteHook;

    template<uint16_t clusterId, role_t role, size_t kMaxEntries>
    struct reserved_array_additional_cluster_handlers_t
    {
        struct storage_t
        {
            zb_zcl_cluster_check_value_t checker;
            zb_zcl_cluster_handler_t cmd_handler;
            zb_zcl_cluster_write_attr_hook_t write_hook;
            uint8_t ep=0xff;
        };
        storage_t slots[kMaxEntries] = {};

        storage_t* add()
        {
            for(auto &s : slots)
                if (s.ep == 0xff)
                    return &s;
            return nullptr;
        }

        storage_t* find(uint8_t ep)
        {
            for(auto &s : slots)
            {
                if (s.ep == ep)
                    return &s;
                else if (s.ep == 0xff)
                    return nullptr;
            }
            return nullptr;
        }
    };

    template<uint16_t clusterId, role_t role, size_t N>
    constinit static inline reserved_array_additional_cluster_handlers_t<clusterId, role, N> g_AdditionalClusterHandlers;

    struct error{
        using global_error_handler_t = void(*)(zb_ret_t r);
        using global_error_handler_ext_t = void(*)(zb_ret_t r, std::optional<uint8_t> ep, std::optional<uint16_t> cluster_id, std::optional<uint16_t> attribute_id);

        void set_global_error_handler(global_error_handler_t h) { g_GlobalErrorHandler = h; }
        void set_global_error_handler(global_error_handler_ext_t h) { g_GlobalErrorHandlerExt = h; }

    private:
        constinit inline static global_error_handler_t g_GlobalErrorHandler = nullptr;
        constinit inline static global_error_handler_ext_t g_GlobalErrorHandlerExt = nullptr;

        friend void global_error(zb_ret_t r, std::optional<uint8_t> ep, std::optional<uint16_t> cluster_id, std::optional<uint16_t> attribute_id);
    };

    inline void global_error(zb_ret_t r, std::optional<uint8_t> ep={}, std::optional<uint16_t> cluster_id={}, std::optional<uint16_t> attribute_id={})
    {
        if (error::g_GlobalErrorHandlerExt)
            error::g_GlobalErrorHandlerExt(r, ep, cluster_id, attribute_id);
        else if (error::g_GlobalErrorHandler)
            error::g_GlobalErrorHandler(r);
    }


    template<size_t N_cmd_in, size_t N_cmd_out, bool materialize>
    struct cmd_list_info_t
    {
        zb_uint8_t received_commands[N_cmd_in];
        zb_uint8_t generated_commands[N_cmd_out];

        zb_discover_cmd_list_t cmd_list =
        {
          zb_uint8_t(N_cmd_in), received_commands,
          zb_uint8_t(N_cmd_out), generated_commands
        };
    };

    template<size_t N_cmd_in>
    struct cmd_list_info_t<N_cmd_in, 0, true>
    {
        zb_uint8_t received_commands[N_cmd_in];

        zb_discover_cmd_list_t cmd_list =
        {
          zb_uint8_t(N_cmd_in), received_commands,
          zb_uint8_t(0), received_commands//dummy
        };
    };

    template<size_t N_cmd_out>
    struct cmd_list_info_t<0, N_cmd_out, true>
    {
        zb_uint8_t generated_commands[N_cmd_out];

        zb_discover_cmd_list_t cmd_list =
        {
          zb_uint8_t(0), generated_commands,//dummy
          zb_uint8_t(N_cmd_out), generated_commands
        };
    };


    template<size_t N_cmd_in, size_t N_cmd_out>
    struct cmd_list_info_t<N_cmd_in, N_cmd_out, false>
    {
    };

    template<class cluster_data_type_t>
    struct cluster_cmd_info_t
    {
        static constexpr auto cmd_in_info = std::define_static_array(extract_incoming_commands_from_cluster(^^cluster_data_type_t));
        static constexpr size_t N_cmd_in = cmd_in_info.size();
        static constexpr auto cmd_out_info = std::define_static_array(extract_sending_commands_from_cluster(^^cluster_data_type_t));
        static constexpr size_t N_cmd_out = cmd_out_info.size();
        static constexpr bool materialize = (N_cmd_in > 0) || (N_cmd_out > 0);

        constexpr cluster_cmd_info_t()
        {
            /**********************************************************************/
            /* incoming commands                                                  */
            /**********************************************************************/
            if constexpr (N_cmd_in > 0)
            {
                size_t i = 0;
                template for(constexpr auto a : cmd_in_info)
                    cmd_info.received_commands[i++] = a.annotation.id; 
            }

            /**********************************************************************/
            /* outgoing commands                                                  */
            /**********************************************************************/
            if constexpr (N_cmd_out > 0)
            {
                size_t i = 0;
                template for(constexpr auto a : cmd_out_info)
                    cmd_info.generated_commands[i++] = a.annotation.id; 
            }
        }
        [[no_unique_address]] cmd_list_info_t<N_cmd_in, N_cmd_out, materialize> cmd_info;
    };


    //on per cluster type
    template<class cluster_data_type_t>
    constinit inline static cluster_cmd_info_t<cluster_data_type_t> cluster_cmd_info_v{};

    template<std::meta::info cluster_ref/*reflection of the cluster field reference (reference to an actual object)*/, std::meta::info cluster_mem>
    struct cluster_t
    {
        using cluster_data_type_t = [: []() consteval{ return std::meta::remove_cvref(std::meta::type_of(cluster_ref)); }() :];
        static constexpr cluster_a g_ClusterA = *get_cluster_annotation(^^cluster_data_type_t);
        static constexpr auto cluster_data_ref_refl = cluster_ref;/*reflection of the cluster field reference (reference to an actual object)*/
        static constexpr auto attributes_info = std::define_static_array(extract_attributes_from_cluster(cluster_ref));
        static constexpr size_t N = attributes_info.size();
        static constexpr auto persisted_attrs_info = std::define_static_array(extract_persisted_attributes(cluster_ref));
        static constexpr auto persist_check = check_persisted_attributes(cluster_ref);
        static_assert(persist_check.valid, persist_check.message);
        using cmd_info_t = cluster_cmd_info_t<cluster_data_type_t>;

        template<std::meta::info ep_mem_decl, typename Dummy=void>
        consteval static bool has_any_cmd_in_initialized()
        {
            if constexpr (has_const_device_initializer<Dummy>())
            {
                template for(constexpr auto ci : cmd_info_t::cmd_in_info)
                {
                    if (get_const_device_initializer<Dummy>().[:ep_mem_decl:].[:cluster_mem:].[:ci.cmd:])
                        return true;
                }
                return false;
            }else
                return cmd_info_t::N_cmd_in > 0;
        }

        consteval static  size_t attributes_want_check()
        {
            size_t count = 0;
            for(auto ai : attributes_info)
                if ((ai.annotation.a & access_t::Write) && ai.annotation.validator)
                    ++count;
            count += cluster_impl::check_handler_for_validator_type<g_ClusterA.handler>().validators;
            return count;
        }

        consteval static bool has_auto_saved_attributes()
        {
            for(auto pa : persisted_attrs_info)
                if (pa.persist.autosave)
                    return true;
            return false;
        }

        consteval static uint8_t get_mask_need_value_checker() { return (attributes_want_check() > 0) ? kNeedsValueChecker : 0; }
        consteval static uint8_t get_mask_need_write_hook() { return (cluster_impl::check_handler_for_hook_type<g_ClusterA.handler>().hooks > 0
                            || has_auto_saved_attributes()) ? kNeedsWriteHook : 0; }

        template<std::meta::info ep_mem_decl, typename Dummy = void>
        consteval static uint8_t get_handling_needs_for_ep()
        {
            return ((has_any_cmd_in_initialized<ep_mem_decl, Dummy>() || ((cmd_info_t::N_cmd_out > 0) && (g_ClusterA.pre_init == nullptr))) ? kNeedsCmdHandler : 0)
                + get_mask_need_value_checker()
                + get_mask_need_write_hook()
                ;
        }

        consteval static uint8_t get_handling_needs()
        {
            return ((cmd_info_t::N_cmd_in > 0) || (cmd_info_t::N_cmd_out > 0 && !g_ClusterA.pre_init)) * kNeedsCmdHandler
                + get_mask_need_value_checker()
                + get_mask_need_write_hook()
                ;
        }

        consteval static bool has_attribute(std::meta::info user_attr_mem)
        {
            for(auto a : attributes_info)
                if (a.attribute == user_attr_mem)
                    return true;
            return false;
        }

        consteval cluster_t():
            attributes{
                {
                    .id = ZB_ZCL_ATTR_GLOBAL_CLUSTER_REVISION_ID, 
                    .type = (zb_uint8_t)type_t::U16, 
                    .access = (zb_uint8_t)access_t::Read, 
                    .manuf_code = ZB_ZCL_NON_MANUFACTURER_SPECIFIC, 
                    .data_p = &rev
                }
            },
            rev(g_ClusterA.rev)
        {

            /**********************************************************************/
            /* attributes                                                         */
            /**********************************************************************/
            size_t i = 1;
            template for(constexpr auto a : attributes_info)
            {
                attributes[i++] = zb_zcl_attr_t{
                    .id = a.annotation.id, 
                        .type = (zb_uint8_t)a.annotation.type, 
                        .access = (zb_uint8_t)a.annotation.a, 
                        .manuf_code = ZB_ZCL_NON_MANUFACTURER_SPECIFIC, 
                        .data_p = &[:cluster_ref:].[:a.attribute:]
                };
            }
            attributes[N + 1] = g_LastAttribute;
        }

        alignas(4) zb_zcl_attr_t attributes[N + 2];
        zb_uint16_t rev;
    };

    template<std::meta::info ep_ref>
    struct cluster_list_factory_t
    {
        /*
         * struct cluster_list_t
         * {
         *   cluster_t cluster_server_abcd;//0xabcd - cluster ID
         *   cluster_t cluster_client_0012;//0x0012 - cluster ID
         *   ...
         *   cluster_t cluster_8321;
         * };
         * */
        struct cluster_list_t;
        consteval{
            std::vector<std::meta::info> mems;
            std::string server_prefix = "cluster_server_";
            std::string client_prefix = "cluster_client_";
            template for(constexpr auto ci : define_static_array(extract_clusters_from_ep(ep_ref)))
            {
                static_assert(verify_member_in_cluster<zbm::attribute_a>(std::meta::type_of(ci.cluster)) == std::meta::info{}, "Found duplicate attribute in cluster definition");
                static_assert(verify_member_in_cluster<zbm::cmd_in_a>(std::meta::type_of(ci.cluster)) == std::meta::info{}, "Found duplicate incomming command in cluster definition");
                static_assert(verify_member_in_cluster<zbm::cmd_out_a>(std::meta::type_of(ci.cluster)) == std::meta::info{}, "Found duplicate outgoing command in cluster definition");
                auto c_ref = std::meta::substitute(^^cluster_t, {std::meta::reflect_constant(std::meta::reflect_object([:ep_ref:].[:ci.cluster:])), std::meta::reflect_constant(ci.cluster)});
                const auto &field_prefix = ci.annotation.role == role_t::Server ? server_prefix : client_prefix;
                mems.push_back(std::meta::data_member_spec(
                                c_ref, 
                                std::meta::data_member_options{.name = refl::name_with_hex<4>(field_prefix, ci.annotation.id)}
                            )
                        );
            }
            std::meta::define_aggregate(^^cluster_list_t, mems);
        };
    };

    template<std::meta::info cmd_t_refl>
    consteval std::optional<std::meta::info> get_fitting_call_operator_overload()
    {
        for(auto m : std::meta::members_of(cmd_t_refl, std::meta::access_context::current()))
        {
            auto t = std::meta::type_of(m);
            if (std::meta::is_function_type(t))
            {
                if (std::meta::return_type_of(t) == ^^cmd_handling_result_t)
                    return t;
            }
        }
        return std::nullopt;
    }

    struct cmd_handler_info_t
    {
        std::meta::info functionType;
    };
    template<std::meta::info cmd_t_refl>
    consteval cmd_handler_info_t analyze_cmd_handler()
    {
        if constexpr (std::meta::is_pointer_type(cmd_t_refl))
        {
            constexpr auto no_ptr = std::meta::remove_pointer(cmd_t_refl);
            static_assert(std::meta::is_function_type(no_ptr), "A handler of pointer type shall only be a pointer to a function");
            static_assert(std::meta::return_type_of(no_ptr) == ^^cmd_handling_result_t, "Command handling must return cmd_handling_result_t");
            return {no_ptr};
        }else
        {
            static_assert(std::meta::is_object_type(cmd_t_refl), "If not a function pointer, than it shall be a functor");
            constexpr auto func_call_t_refl = get_fitting_call_operator_overload<cmd_t_refl>();
            static_assert(func_call_t_refl, "Could not find fitting operator() overload");
            return {*func_call_t_refl};
        }
    }

    template<std::meta::info cluster_data_ref, cmd_in_with_annotation ci>
    cmd_handling_result_t call_cmd(uint8_t param, zb_zcl_parsed_hdr_t *cmd_info, std::span<uint8_t> raw_data)
    {
        constexpr auto cmd_t_refl = std::meta::type_of(ci.cmd);//type of cmd how it's defined in the user data structure being reflected
        if constexpr (std::convertible_to<typename [:cmd_t_refl:], bool>)//can it be checked for validity?
            if (!([:cluster_data_ref:].[:ci.cmd:])) return {RET_OK, false};//if so - we shall check it

        constexpr cmd_handler_info_t handler_info = analyze_cmd_handler<cmd_t_refl>();
        static constexpr auto params = std::define_static_array(std::meta::parameters_of(handler_info.functionType));
        static constexpr bool acceptsRawCmdInfo = !params.empty() && (params[0] == ^^cmd_raw_t);

        if constexpr (acceptsRawCmdInfo)
        {
            //case when 1st argument is cmd_raw_t
            cmd_raw_t raw{cmd_info, param};
            return call_handler_method<ci.cmd, handler_info.functionType>([:cluster_data_ref:], raw_data, raw);
        }
        else
            return call_handler_method<ci.cmd, handler_info.functionType>([:cluster_data_ref:], raw_data);
    }

    template<std::meta::info cluster_ref, uint8_t ep, uint8_t addHandlingDepth>
    inline zb_bool_t on_cluster_cmd_discover_only(zb_uint8_t param)
    {
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_ref)):];
        constexpr cluster_rt_a i = cluster_desc_t::g_ClusterA;

        if ( ZB_ZCL_GENERAL_GET_CMD_LISTS_PARAM == param )
        {
            ZCL_CTX().zb_zcl_cluster_cmd_list = &cluster_cmd_info_v<typename cluster_desc_t::cluster_data_type_t>.cmd_info.cmd_list;
            return ZB_TRUE;
        }

        zb_zcl_parsed_hdr_t *cmd_info = ZB_BUF_GET_PARAM(param, zb_zcl_parsed_hdr_t);
        if (cmd_info->addr_data.common_data.dst_endpoint != ep)
        {
            ZB_ASSERT(i.id == cmd_info->cluster_id);
            if constexpr (addHandlingDepth > 0)
            {
                auto *pSlot = g_AdditionalClusterHandlers<i.id, i.role, addHandlingDepth>.find(cmd_info->addr_data.common_data.dst_endpoint);
                if (pSlot && pSlot->cmd_handler)
                    return pSlot->cmd_handler(param);
            }
        }
        return ZB_FALSE;
    }

    inline decltype(ZB_ZCL_STATUS_SUCCESS) status_to_zcl_status(zb_ret_t status)
    {
        switch(status)
        {
            case RET_OK: return ZB_ZCL_STATUS_SUCCESS;
            case RET_NOT_IMPLEMENTED: return ZB_ZCL_STATUS_UNSUP_CMD;
            case RET_INVALID_PARAMETER_1: 
            case RET_INVALID_PARAMETER_2: 
            case RET_INVALID_PARAMETER_3: 
            case RET_INVALID_PARAMETER_4: 
            //case RET_INVALID_PARAMETER_5: //weird, this one doesn't exist
            case RET_INVALID_PARAMETER_6: 
                      return ZB_ZCL_STATUS_INVALID_VALUE;
            default:
                return ZB_ZCL_STATUS_FAIL;
        }
    }

    template<std::meta::info cluster_ref, uint8_t ep, uint8_t addHandlingDepth>
    inline zb_bool_t on_cluster_cmd_handling(zb_uint8_t param)
    {
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_ref)):];
        constexpr cluster_rt_a i = cluster_desc_t::g_ClusterA;

        if ( ZB_ZCL_GENERAL_GET_CMD_LISTS_PARAM == param )
        {
            ZCL_CTX().zb_zcl_cluster_cmd_list = &cluster_cmd_info_v<typename cluster_desc_t::cluster_data_type_t>.cmd_info.cmd_list;
            return ZB_TRUE;
        }

        zb_zcl_parsed_hdr_t *cmd_info = ZB_BUF_GET_PARAM(param, zb_zcl_parsed_hdr_t);
        cmd_handling_result_t r{RET_NOT_IMPLEMENTED, true};
        if (cmd_info->addr_data.common_data.dst_endpoint != ep)
        {
            ZB_ASSERT(i.id == cmd_info->cluster_id);
            if constexpr (addHandlingDepth > 0)
            {
                auto *pSlot = g_AdditionalClusterHandlers<i.id, i.role, addHandlingDepth>.find(cmd_info->addr_data.common_data.dst_endpoint);
                if (!pSlot || !pSlot->cmd_handler)
                    return ZB_FALSE;//not processed, whatever default handling is should do the job
                else
                    return pSlot->cmd_handler(param);
            }else
            {
                //something is terribly wrong
                ZB_ASSERT(addHandlingDepth > 0);
                return ZB_FALSE;//not processed, whatever default handling is should do the job
            }
        }else
        {
            template for (constexpr auto cmdInfo : cluster_desc_t::cmd_info_t::cmd_in_info)
            {
                if (cmdInfo.annotation.id == cmd_info->cmd_id)
                {
                    //call that command
                    r = call_cmd<cluster_desc_t::cluster_data_ref_refl, cmdInfo>(param, cmd_info, std::span<uint8_t>{(uint8_t*)zb_buf_begin(param), zb_buf_len(param)});
                    break;
                }
            }
        }

        auto const& [status, processed] = r;

        if(processed)
        {
            if( cmd_info->disable_default_response && status == RET_OK)
            {
                zb_buf_free(param);
            }
            else if (status != RET_BUSY)
            {
                ZB_ZCL_PROCESS_COMMAND_FINISH(param, cmd_info, status_to_zcl_status(status));
            }
        }

        return processed;
    }

    template<std::meta::info cluster_ref, uint8_t ep, uint8_t addHandlingDepth>
    inline zb_ret_t on_cluster_check_value(zb_uint16_t attr_id, zb_uint8_t endpoint, zb_uint8_t *value)
    {
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_ref)):];
        constexpr auto i = cluster_desc_t::g_ClusterA;
        if (ep != endpoint)
        {
            if constexpr (addHandlingDepth > 0)
            {
                auto *pSlot = g_AdditionalClusterHandlers<i.id, i.role, addHandlingDepth>.find(endpoint);
                if (!pSlot)
                    return RET_ERROR;
                else if (!pSlot->checker)
                    return RET_OK;//no checker means 'fine'
                else
                    return pSlot->checker(attr_id, endpoint, value);
            }else
            {
                ZB_ASSERT(false);
                return RET_ERROR;
            }
        }

        template for (constexpr auto ai : cluster_desc_t::attributes_info)
        {
            constexpr auto f = cluster_impl::find_validate_to_run(cluster_desc_t::g_ClusterA.handler, ai.attribute);
            if constexpr ((ai.annotation.a & access_t::Write) && ai.annotation.validator)
            {
                if (ai.annotation.id == attr_id)
                {
                    //weird that I had to spell it out by declaring a local variable...
                    auto validator = ai.annotation.validator;
                    return validator(value);
                }
            }
            else if constexpr (f != std::meta::info{})
            {
                if (ai.annotation.id == attr_id)
                {
                    return [:f:](value);
                }
            }
        }
        return RET_OK;
    }

    template<std::meta::info cluster_ref, uint8_t ep, uint8_t addHandlingDepth>
    inline void on_cluster_write_hook(zb_uint8_t endpoint, zb_uint16_t attr_id, zb_uint8_t *new_value, zb_uint16_t manuf_code)
    {
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_ref)):];
        constexpr auto i = cluster_desc_t::g_ClusterA;
        if (ep != endpoint)
        {
            if constexpr (addHandlingDepth > 0)
            {
                auto *pSlot = g_AdditionalClusterHandlers<i.id, i.role, addHandlingDepth>.find(endpoint);
                if (!pSlot || !pSlot->write_hook)
                    return;
                else
                    return pSlot->write_hook(endpoint, attr_id, new_value, manuf_code);
            }else
            {
                ZB_ASSERT(false);
                return;
            }
        }

        if constexpr (cluster_desc_t::has_auto_saved_attributes())
        {
            //ZBOSS calls this hook BEFORE copying the new value into the attribute
            //storage: apply the write ourselves (the same way zb_zcl_set_attr_val
            //would) so that the dataset serialization triggered right afterwards
            //observes the new value; ZBOSS repeats the copy after the hook returns
            template for (constexpr auto pa : cluster_desc_t::persisted_attrs_info)
            {
                if constexpr (pa.persist.autosave)
                {
                    if (pa.annotation.id == attr_id)
                    {
                        //the hook's cluster_ref points to the cluster_t bookkeeping
                        //object; the attribute members live in the cluster data object
                        //exposed as cluster_data_ref_refl
                        apply_attr_write<cluster_desc_t::cluster_data_ref_refl, pa.attr, pa.annotation.type>(new_value);
                        //GCC 16 quirk: reading a template-for loop variable's member
                        //directly as a function argument is rejected as consteval-only;
                        //copy to a local first
                        nvram_dataset_t ds = pa.persist.dataset;
                        persist_impl::request_dataset_save(ds);
                    }
                }
            }
        }

        if constexpr (cluster_desc_t::g_ClusterA.handler != std::meta::info{} && (cluster_impl::check_handler_for_hook_type<cluster_desc_t::g_ClusterA.handler>().hooks > 0))
        {
            //find the fitting static hook_* member function
            template for (constexpr auto ai : cluster_desc_t::attributes_info)
            {
                //if constexpr (ai.annotation.a & access_t::Write)
                {
                    if (ai.annotation.id == attr_id)
                    {
                        //check if there's a hook for it
                        constexpr auto f = cluster_impl::find_hook_to_run(cluster_desc_t::g_ClusterA.handler, ai.attribute);
                        if constexpr (f != std::meta::info{})
                        {
                            using A = typename [:std::meta::type_of(ai.attribute):];
                            A ret;
                            if (auto res = serialize_from(ret, new_value, serialize_limit<A>()); res)
                                [:f:](ep, ret);
                        }
                    }
                }
            }
        }
    }

    struct unique_cluster_check_t
    {
        bool result = true;
        static_assert_str_t message;
    };

    consteval unique_cluster_check_t check_unique_cluster(std::meta::info cluster_data_type_refl, cluster_a a, uint8_t addHandlingDepth)
    {
        unique_cluster_check_t res;
        if (a.unique && addHandlingDepth)
        {
            res.result = false;
            res.message = "cluster '";
            res.message += std::meta::display_string_of(std::meta::dealias(cluster_data_type_refl));
            res.message += "' is marked 'unique' but appears more than once";
        }
        return res;
    }

    template<std::meta::info cluster_r, std::meta::info ep_mem_refl, uint8_t addHandlingDepth>
    void generic_cluster_init()
    {
        static constexpr uint8_t ep = (*try_get_ep_annotation(ep_mem_refl)).ep;
        using cluster_desc_t = [:std::meta::remove_cvref(std::meta::type_of(cluster_r)):];
        constexpr auto i = cluster_desc_t::g_ClusterA;
        constexpr auto unique_check = check_unique_cluster(^^typename cluster_desc_t::cluster_data_type_t, i, addHandlingDepth);
        static_assert(unique_check.result, unique_check.message);
        constexpr zb_uint16_t cluster_id = i.id;
        constexpr zb_uint8_t cluster_role = static_cast<zb_uint8_t>(i.role);

        zb_zcl_cluster_check_value_t check_val = nullptr;
        zb_zcl_cluster_write_attr_hook_t write_hook = nullptr;
        zb_zcl_cluster_handler_t cmd_handler = nullptr;
        if constexpr (cluster_desc_t::template has_any_cmd_in_initialized<ep_mem_refl>() > 0)
            cmd_handler = &on_cluster_cmd_handling<cluster_r, ep, addHandlingDepth>;
        else if constexpr (cluster_desc_t::cmd_info_t::N_cmd_out > 0)
            cmd_handler = &on_cluster_cmd_discover_only<cluster_r, ep, addHandlingDepth>;

        constexpr size_t attributes_want_check = cluster_desc_t::attributes_want_check();

        if constexpr (attributes_want_check > 0)
            check_val = &on_cluster_check_value<cluster_r, ep, addHandlingDepth>;

        if constexpr (cluster_desc_t::g_ClusterA.handler != std::meta::info{} || cluster_desc_t::has_auto_saved_attributes())
        {
            if constexpr (cluster_desc_t::g_ClusterA.handler != std::meta::info{})
            {
                if constexpr (std::meta::is_class_type(cluster_desc_t::g_ClusterA.handler))
                {
                    constexpr auto hook_check = cluster_impl::check_hook_type<typename [:cluster_desc_t::g_ClusterA.handler:]>();
                    static_assert(hook_check.valid, hook_check.message);
                }
            }
            write_hook = on_cluster_write_hook<cluster_r, ep, addHandlingDepth>;
        }

        if (check_val || write_hook || cmd_handler)
        {
            zb_ret_t ret = zb_zcl_add_cluster_handlers(cluster_id, cluster_role
                    , check_val /*cluster_check_value*/
                    , write_hook /*cluster_write_attr_hook*/
                    , cmd_handler /*cluster_handler*/
                    );
            if (ret == RET_ALREADY_EXISTS)
            {
                if constexpr (addHandlingDepth > 0)
                {
                    auto *pSlot = g_AdditionalClusterHandlers<cluster_id, i.role, addHandlingDepth>.add();
                    if (pSlot)
                    {
                        pSlot->ep = ep;
                        pSlot->checker = check_val;
                        pSlot->cmd_handler = cmd_handler;
                        pSlot->write_hook = write_hook;
                    }
                    else
                    {
                        global_error(RET_NO_MEMORY);
                    }
                }else
                {
                    global_error(RET_NO_MEMORY);
                }
            }
        }
    }
}

#endif
