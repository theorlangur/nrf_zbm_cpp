#ifndef ZB_META_EP_HPP_
#define ZB_META_EP_HPP_

#include "zbm_alarm.hpp"
#include "zbm_types.hpp"
#include "zbm_buf.hpp"
#include "zbm_annotations.hpp"
#include "zbm_cluster.hpp"
#include "zbm_cmd.hpp"
#include <bitset>


namespace zbm
{
    template<size_t ServerCount, size_t ClientCount>
    struct ZB_PACKED_PRE simple_desc_t: zb_af_simple_desc_1_1_t
    {
        zb_uint16_t app_cluster_list_ext[(ServerCount + ClientCount) - 2];
    } ZB_PACKED_STRUCT;

    template<size_t ServerCount, size_t ClientCount> requires ((ServerCount + ClientCount) < 2)
    struct ZB_PACKED_PRE simple_desc_t<ServerCount, ClientCount>: zb_af_simple_desc_1_1_t
    {
    } ZB_PACKED_STRUCT;

    template<std::meta::info local_clusters_r>
    struct meta_ctr_param_t{};

    struct cluster_global_info_t
    {
        uint16_t id;
        role_t role;
        uint8_t addHandlerDepth;
    };
    template<size_t N>
    using cluster_global_info_list_t = std::array<cluster_global_info_t, N>;

    template<class T>
    concept is_cluster_global_info_list_c = (std::meta::template_of(std::meta::dealias(^^T)) == ^^std::array) 
                && std::same_as<typename T::value_type, cluster_global_info_t>;
    template<is_cluster_global_info_list_c auto info>
    struct meta_ctr_add_handler_param_t{};

    template<size_t N>
    consteval static uint8_t get_add_depth_for_cluster(cluster_global_info_list_t<N> info, uint16_t cluster_id, role_t role, uint8_t default_depth = 0) 
    {
        for(auto i : info)
            if (i.id == cluster_id && i.role == role)
                return i.addHandlerDepth;
        return default_depth;
    }

    template<std::meta::info attribute_refl>
    consteval uint16_t get_attribute_id()
    {
        return get_attribute_annotation(attribute_refl).id;
    }

    struct pre_init_vs_custom_cluster_handling_res_t
    {
        bool valid = true;
        static_assert_str_t message;
    };
    consteval pre_init_vs_custom_cluster_handling_res_t check_pre_init_vs_custom_cluster_handling(std::meta::info cluster, bool pre_init, bool custom_handling)
    {
        pre_init_vs_custom_cluster_handling_res_t res;
        res.valid = !(pre_init && custom_handling);
        std::meta::info cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster));
        res.message = "Cluster ";
        res.message += std::meta::display_string_of(cluster_type);
        res.message += " has both: pre-init and a custom handling need. Not allowed";
        return res;
    }

    template<ep_base_cfg_t cfg, uint8_t ep_id, std::meta::info ep_mem_decl>
    struct ep_base_t
    {
        using SimpleDesc = simple_desc_t<cfg.server_clusters, cfg.client_clusters>;

        consteval ep_base_t(ep_base_t const&) = delete;
        consteval ep_base_t(ep_base_t &&) = delete;
        template<size_t N, std::meta::info local_clusters_r, cluster_global_info_list_t<N> add_handlers_per_cluster>
        consteval ep_base_t(ep_a epa, zb_device_handler_t dev_handler, auto clusters, meta_ctr_param_t<local_clusters_r> dummy, meta_ctr_add_handler_param_t<add_handlers_per_cluster> dummy2):
            simple_desc{ 
                /*base struct*/{
                    .endpoint = epa.ep,
                        .app_profile_id = ZB_AF_HA_PROFILE_ID, 
                        .app_device_id = epa.dev_id,
                        .app_device_version = epa.dev_ver,
                        .reserved = 0,
                        .app_input_cluster_count = (uint8_t)cfg.server_clusters,
                        .app_output_cluster_count = (uint8_t)cfg.client_clusters,
                        .app_cluster_list = {}
                } 
            },
            rep_ctx{},
            cvc_alarm_ctx{},
            clusters_descriptions{},
            ep{
                .ep_id = epa.ep,
                .profile_id = ZB_AF_HA_PROFILE_ID,
                .device_handler = dev_handler,
                .identify_handler = nullptr,
                .reserved_size = 0,
                .reserved_ptr = nullptr,
                .cluster_count = uint8_t(cfg.server_clusters + cfg.client_clusters),
                .cluster_desc_list = clusters_descriptions,
                .simple_desc = &simple_desc,
                .rep_info_count = (uint8_t)cfg.reporting_attributes,
                .reporting_info = rep_ctx,
                .cvc_alarm_count = (uint8_t)cfg.cvc_attributes,
                .cvc_alarm_info = cvc_alarm_ctx
            }
        {
            static constexpr auto local_cluster_r = std::meta::remove_cvref(std::meta::type_of(local_clusters_r));
            static constexpr auto local_cluster_mems = std::define_static_array(std::meta::nonstatic_data_members_of(local_cluster_r, std::meta::access_context::current()));

            for(size_t i = 0, n = clusters.size(); i < n; ++i)
            {
                auto const& ca = clusters[i];
                if (i < 2)
                    simple_desc.app_cluster_list[i] = ca.annotation.id;
                else
                {
                    if constexpr (local_cluster_mems.size() > 2)
                        simple_desc.app_cluster_list_ext[i - 2] = ca.annotation.id;
                }
            }

            int i = 0;
            template for(constexpr auto m : local_cluster_mems)
            {
                auto const& ca = clusters[i];
                static constexpr auto cluster_refl = std::meta::reflect_object([:local_clusters_r:].[:m:]);//cluster_t &
                static constexpr auto cluster_desc_refl = std::meta::remove_cvref(std::meta::type_of(cluster_refl));
                using cluster_desc_t = typename [:cluster_desc_refl:];

                static constexpr auto pre_init = cluster_desc_t::g_ClusterA.pre_init != nullptr;
                static constexpr auto needs_handling = cluster_desc_t::template get_handling_needs_for_ep<ep_mem_decl>() != 0;
                static constexpr auto pre_init_vs_custom_handling = check_pre_init_vs_custom_cluster_handling(cluster_refl, pre_init, needs_handling);
                static_assert(pre_init_vs_custom_handling.valid, pre_init_vs_custom_handling.message);

                static constexpr auto cluster_init_func = cluster_needs_init<cluster_refl, ep_mem_decl>() ? 
                    &generic_cluster_init<cluster_refl, ep_mem_decl, get_add_depth_for_cluster(add_handlers_per_cluster, cluster_desc_t::g_ClusterA.id, cluster_desc_t::g_ClusterA.role, 0)>
                    : nullptr;

                if constexpr (pre_init)//either-or
                {
                    clusters_descriptions[i] = zb_zcl_cluster_desc_t{
                        .cluster_id = ca.annotation.id,
                            .attr_count = std::size([:local_clusters_r:].[:m:].attributes),
                            .attr_desc_list = [:local_clusters_r:].[:m:].attributes,
                            .role_mask = (zb_uint8_t)ca.annotation.role,
                            .manuf_code = ca.annotation.manuf_code,
                            .cluster_init = cluster_desc_t::g_ClusterA.pre_init
                    };
                }else
                {
                    clusters_descriptions[i] = zb_zcl_cluster_desc_t{
                        .cluster_id = ca.annotation.id,
                            .attr_count = std::size([:local_clusters_r:].[:m:].attributes),
                            .attr_desc_list = [:local_clusters_r:].[:m:].attributes,
                            .role_mask = (zb_uint8_t)ca.annotation.role,
                            .manuf_code = ca.annotation.manuf_code,
                            .cluster_init = cluster_init_func
                    };
                }
                ++i;
            }
        }

        alignas(4) SimpleDesc simple_desc;
        alignas(4) zb_zcl_reporting_info_t rep_ctx[cfg.reporting_attributes];
        alignas(4) zb_zcl_cvc_alarm_variables_t cvc_alarm_ctx[cfg.cvc_attributes];
        alignas(4) zb_zcl_cluster_desc_t clusters_descriptions[cfg.server_clusters + cfg.client_clusters];
        alignas(4) zb_af_endpoint_desc_t ep;
    };

    consteval ep_a get_ep_annotations(std::meta::info ep_ref)
    {
        auto ep_annotations = std::meta::annotations_of_with_type(ep_ref, ^^zbm::ep_a);
        return std::meta::extract<zbm::ep_a>(ep_annotations[0]);
    } 

    template<std::meta::info ep_mem_decl, std::meta::info epm>
    struct ep_factory_t
    {
        /*
         * struct ep_t
         * {
         *   ep_base_t<cfg, ep_a> ep_data;
         * };
         * */
        struct ep_t;//it's important this is a first declaration
        static constexpr ep_a g_Annotation = get_ep_annotations(ep_mem_decl);//source of constexpr template-capable ep_id
        consteval
        {
            constexpr std::meta::info ep_type = std::meta::remove_cvref(std::meta::type_of(epm));
            static_assert(verify_clusters_in_ep(ep_type) == std::meta::info{}, "Duplicate cluster found");
            auto mems = std::meta::nonstatic_data_members_of(ep_type, std::meta::access_context::current());
            std::vector<std::meta::info> cluster_types;
            for(auto m : mems)
                cluster_types.push_back(std::meta::type_of(m));
            if (!cluster_types.empty())
            {
                ep_base_cfg_t cfg = analyze_clusters(cluster_types);
                auto ep_data_type = std::meta::substitute(^^ep_base_t, {std::meta::reflect_constant(cfg), std::meta::reflect_constant(g_Annotation.ep), std::meta::reflect_constant(ep_mem_decl)});
                std::meta::define_aggregate(^^ep_t, {
                        std::meta::data_member_spec(ep_data_type, std::meta::data_member_options{"ep_data"})
                        });
            }
        };
    };

    consteval std::meta::info get_ep_type_from_factory(std::meta::info ep_mem_decl, std::meta::info ep_ref)
    {
        auto ep_fact_inst = std::meta::substitute(^^ep_factory_t, {std::meta::reflect_constant(ep_mem_decl), std::meta::reflect_constant(ep_ref)});
        return std::define_static_array(std::meta::members_of(ep_fact_inst, std::meta::access_context::current()))[0];//struct ep_t;
    } 

    template<class H>
    concept cluster_handler_can_init = requires(H h){
        { h.init() };
    };

    template<class H>
    concept cluster_handler_can_init_with_ep = requires(H h, uint8_t ep){
        { h.init(ep) };
    };

    template<class EP>
    concept is_ep_front = requires(){
        typename EP::ep_front_tag_t;
    };

    template<class H, class EP>
    concept cluster_handler_can_init_with_ep_front = requires(H h, EP &ep){
        { is_ep_front<EP> };
        { h.init(ep) };
    };

    consteval std::string generate_cluster_handler_name(std::string prefix, uint16_t cluster_id, role_t role)
    {
        auto mem_name = refl::name_with_hex<4>(prefix, cluster_id);
        if (role == role_t::Client)
            mem_name += "_c";
        else if (role == role_t::Server)
            mem_name += "_s";
        return mem_name;
    }

    template<std::meta::info ep_ref>
    struct cluster_handler_factory_t
    {
        static constexpr auto cluster_list = define_static_array(extract_clusters_from_ep(ep_ref) 
                                                    | std::views::filter([](const auto &c){ return c.annotation.handler != std::meta::info{}; })
                                            );
        static constexpr std::array<std::meta::info, cluster_list.size()> cluster_mems_list = []() consteval{
            std::array<std::meta::info, cluster_list.size()> res;
            std::ranges::copy(
                    cluster_list | std::views::transform([](const auto &c){ return c.cluster; })
                    , res.begin());
            return res;
        }();
        static constexpr auto handler_list = define_static_array(cluster_list | std::views::transform([](const auto &c){ return c.annotation.handler; }));

        struct handlers_t;
        consteval{
            std::string prefix = "handler_";
            std::vector<std::meta::info> mems;
            size_t i = 0;
            template for(constexpr auto ci : cluster_list)
            {
                auto mem_name = generate_cluster_handler_name(prefix, ci.annotation.id, ci.annotation.role);
                mems.push_back(std::meta::data_member_spec(handler_list[i], std::meta::data_member_options{.name = mem_name}));
                ++i;
            }
            std::meta::define_aggregate(^^handlers_t, mems);
        };
    };


    template<std::meta::info ep_mem_decl, std::meta::info ep_ref, is_cluster_global_info_list_c auto global_cluster_info> requires (!std::meta::annotations_of_with_type(ep_mem_decl, ^^zbm::ep_a).empty())
    struct ep_create_t
    {
        using ep_type_t = [:get_ep_type_from_factory(ep_mem_decl, ep_ref):];
        static constexpr auto epa = get_ep_annotations(ep_mem_decl);
        static constexpr auto cluster_list = define_static_array(extract_clusters_from_ep(ep_ref));

        static consteval std::optional<cluster_with_annotation> find_cluster(std::meta::info needle)
        {
            auto ca = get_cluster_annotation(needle);
            for(auto c : cluster_list)
            {
                if (c.annotation == ca)
                    return c;
            }
            return std::nullopt;
        }

        static consteval size_t get_cmd_queue_size(uint8_t provided)
        {
            if (provided != 0)
                return provided;

            //counting all clusters that have at least 1 command to send and reserving 1 slot for that.
            return std::ranges::distance(
                    cluster_list 
                    | std::views::transform([](const auto &c){ return c.cluster; }) 
                    | std::views::filter([](const auto &c){ return extract_sending_commands_from_cluster(c).size() > 0; })
                    );
        }

        struct ep_front_t: ep_type_t
        {
            using ep_front_tag_t = void;
            static constexpr auto kEP = epa.ep;

            /**********************************************************************/
            /* Various types and declarations and statics                         */
            /**********************************************************************/
            static constexpr size_t kCmdQueueSize = get_cmd_queue_size(epa.cmd_queue_depth);
            using cmd_id_t = uint8_t;
            using cmd_send_status_cb_t = void(*)(cmd_id_t, zb_zcl_command_send_status_t *);
            using send_request_func_t = bool (*)(uint16_t argsPoolIdx);
            using cancel_func_t = void (*)(uint16_t argsPoolIdx);
            inline static cmd_id_t g_cmd_num = 0;
            static constexpr size_t kPreAllocatedOutBuffersCount = kCmdQueueSize + (size_t)epa.read_attribute_support/*1 additional reserved for reading attribute requests*/;
            static constexpr size_t kMaxReadAttributeRequests = (size_t)epa.read_attribute_support;
            static constexpr size_t kUserReadAttributeCallbackSize = sizeof(void*) * 2;
            static constexpr size_t kInternalReadAttributeCallbackSize = kUserReadAttributeCallbackSize + sizeof(void*) * 2;

            static_assert(kMaxReadAttributeRequests <= 16, "Don't support more than 16 simulatneous reads");
            //static_assert(kCmdMaxArgsSize <= kMaxAllowedArgumentSize, "Too much data for command arguments");

            struct issued_cmd_t
            {
                cmd_send_status_cb_t cb = nullptr;
                zb_bufid_t buf = ZB_BUF_INVALID;
                cmd_id_t cmd_id;
            };
            inline static pre_alloc_zb_bufs_out<kPreAllocatedOutBuffersCount> g_PreAllocBufs;
            inline static std::array<issued_cmd_t, kCmdQueueSize> g_IssuedCmds;

            static issued_cmd_t* find_free_issued_cmd_entry()
            {
                for(auto &cmd : g_IssuedCmds)
                {
                    if (cmd.buf == ZB_BUF_INVALID)
                        return &cmd;
                }
                return nullptr;
            }

            static void on_send_cmd_timeout(zb_bufid_t buf)
            {
                for(auto &cmd : g_IssuedCmds)
                {
                    if (cmd.buf == buf)
                    {
                        //g_PreAllocBufs.deallocate(cmd.buf);
                        cmd.buf = ZB_BUF_INVALID;
                        cmd.cb(cmd.cmd_id, nullptr);
                        return;
                    }
                }
                ZB_ASSERT(false);
            }

            static void on_send_cmd_cb(zb_uint8_t buf)
            {
                for(auto &cmd : g_IssuedCmds)
                {
                    if (cmd.buf == buf)
                    {
                        zigbee_schedule_alarm_cancel(on_send_cmd_timeout, buf);
                        zb_zcl_command_send_status_t status;
                        if (buf != ZB_BUF_INVALID)
                            status = *(ZB_BUF_GET_PARAM(buf, zb_zcl_command_send_status_t));
                        zb_zcl_command_send_status_t *cmd_send_status = &status;
                        g_PreAllocBufs.deallocate(cmd.buf);
                        cmd.buf = ZB_BUF_INVALID;
                        cmd.cb(cmd.cmd_id, cmd_send_status);
                        return;
                    }
                }
                g_PreAllocBufs.deallocate(buf);
            }

            /**********************************************************************/
            /* Attribute Set                                                      */
            /**********************************************************************/
            template<std::meta::info attribute_refl, bool checked>
            consteval static std::meta::info inject_attribute_type()
            {
                using attribute_type_t = typename [:std::meta::type_of(attribute_refl):];
                return ^^set_raw<attribute_refl, checked, attribute_type_t>;
            }

            template<std::meta::info attribute_refl, bool checked, class A>
            zb_zcl_status_t set_raw(const A &arg)
            {
                static constexpr auto user_cluster_ref = std::meta::parent_of(attribute_refl);
                static constexpr auto attribute_a = get_attribute_annotation(attribute_refl);
                using attribute_type_t = typename [:std::meta::type_of(attribute_refl):];

                static_assert(attribute_a.type != type_t::Invalid, "Undefined or incorrectly defined attribute!");
                //static_assert(attribute_a.a & access_t::Write, "Attribute is not writable!");
                static_assert(std::is_convertible_v<A, attribute_type_t>, "Cannot convert to attribute type");

                static constexpr auto local_cluster_r = ^^typename cluster_list_factory_t<ep_ref>::cluster_list_t;
                static constexpr auto local_cluster_mems = std::define_static_array(refl::nsdms_with_parents(local_cluster_r));
                static constexpr std::optional<std::meta::info> zbm_cluster_refl_opt = []()consteval -> std::optional<std::meta::info>
                {
                    template for(constexpr auto m : local_cluster_mems)
                    {
                        constexpr auto zbm_cluster_refl = std::meta::type_of(m);
                        using zbm_cluster_t = typename [:zbm_cluster_refl:];
                        constexpr auto zbm_cluster_type = std::meta::type_of(zbm_cluster_t::cluster_data_ref_refl);
                        if constexpr ((zbm_cluster_type == user_cluster_ref) || std::meta::is_base_of_type(user_cluster_ref, zbm_cluster_type))
                        {
                            static_assert(zbm_cluster_t::has_attribute(attribute_refl), "Attribute unknown to the framework");
                            return zbm_cluster_refl;
                        }
                    }
                    return std::nullopt;
                }();
                static_assert(zbm_cluster_refl_opt, "Attribute not found!");

                static constexpr auto zbm_cluster_refl = *zbm_cluster_refl_opt;
                using zbm_cluster_t = typename [:zbm_cluster_refl:];

                constexpr auto ca = cluster_rt_a(zbm_cluster_t::g_ClusterA);
                //ZBOSS API call
                return zb_zcl_set_attr_val(epa.ep, ca.id, (zb_uint8_t)ca.role, attribute_a.id, (zb_uint8_t*)&arg, checked);
            }

            template<std::meta::info attribute_refl, class A>
            zb_zcl_status_t set(A &&arg) { return [:inject_attribute_type<attribute_refl, false>():](std::forward<A>(arg)); }
            template<std::meta::info attribute_refl, class A>
            zb_zcl_status_t set_checked(A &&arg) { return [:inject_attribute_type<attribute_refl, true>():](std::forward<A>(arg)); }

            /**********************************************************************/
            /* Reading attributes                                                 */
            /**********************************************************************/
            struct read_attr_cfg_t
            {
                uint32_t timeout = 0;//unlimited
            };
            template<read_attr_cfg_t cfg, std::meta::info... attribute_refls, class CallbackType>
            zb_zcl_status_t read_impl(zb_addr_u addr, addr_mode_t mode, uint8_t dst_ep, CallbackType cb) { 
                static_assert(sizeof...(attribute_refls), "Specify attributes to read");
                static_assert(sizeof...(attribute_refls) && epa.read_attribute_support, "For Endpoint 'read_attribute_support' is not enabled");
                
                //1. check consistency of passed attributes: only from the same cluster
                static_assert(all_attributes_from_same_cluster<attribute_refls...>(), "All attributes must belong to the same cluster");

                //2. verify attributes belong to the opposite type of cluster (server vs client) that exists in this endpoint
                constexpr auto const_cluster_a = has_counterpart_cluster(attribute_refls...[0]);
                static_assert(const_cluster_a, "This endpoint doesn't have a proper counterpart cluster (server or client)");

                switch(mode)
                {
                    case addr_mode_t::Dst16EP:
                    case addr_mode_t::Dst64EP:
                        break;
                    default:
                        return ZB_ZCL_STATUS_FAIL;
                }

                //3. form request
                auto req_slot = find_free_read_attribute_request_slot();
                if (!req_slot)
                    return ZB_ZCL_STATUS_FAIL;

                zb_bufid_t b = g_PreAllocBufs.allocate();
                if (b == ZB_BUF_INVALID)
                    return ZB_ZCL_STATUS_FAIL;

                auto &r = *req_slot;
                cluster_rt_a c_a(*const_cluster_a);
                uint16_t cluster_id = c_a.id;
                role_t cluster_role = c_a.role;

                r.allocate_for(cluster_id, cluster_role == role_t::Client ? frame_direction_t::ToClient : frame_direction_t::ToServer);
                r.internal_callback = read_attributes_response_handler_helper<attribute_refls...>{cb};

                cmd_out_a cmd_a;
                cmd_a.id = ZB_ZCL_CMD_READ_ATTRIB;
                zb_ret_t ret = send_cmd_raw(b, on_send_read_attr_cb, cmd_a, c_a, addr, mode, dst_ep, epa.ep, send_cmd_raw_config_t{.default_response = false, .cluster_specific = false, .tsn = &r.seq_num}, get_attribute_id<attribute_refls>()...);
                if (RET_OK != ret)
                {
                    r.free();
                    g_PreAllocBufs.deallocate(b);
                    return ZB_ZCL_STATUS_FAIL;
                }

                bool all_good = false;
                tools::scope_exit_t freeRequestOnFailure = [&]{
                    if (!all_good)
                    {
                        r.bits.timeout_armed = false;
                        r.free();
                    }
                };
                r.buf = b;
                r.dst_ep = dst_ep;

                switch(mode)
                {
                    case addr_mode_t::Dst16EP:
                        r.dest_addr.addr_type = ZB_ZCL_ADDR_TYPE_SHORT;
                        r.dest_addr.u.short_addr = addr.addr_short;
                        break;
                    case addr_mode_t::Dst64EP:
                        r.dest_addr.addr_type = ZB_ZCL_ADDR_TYPE_IEEE;
                        std::memcpy(r.dest_addr.u.ieee_addr, addr.addr_long, sizeof(r.dest_addr.u.ieee_addr));
                        break;
                    default:
                        //not supported
                        ZB_ASSERT(false);
                        break;
                }

                //4. start timeout timer
                if constexpr (cfg.timeout)
                {
                    if (r.timeout_id == read_attr_req_t::kNoTimeout) //could not allocated timeout id
                        return ZB_ZCL_STATUS_FAIL;

                    r.bits.timeout_armed = true;
                    if (zigbee_schedule_alarm(on_send_read_attr_timeout, r.timeout_id, ZB_MILLISECONDS_TO_BEACON_INTERVAL(cfg.timeout)) != RET_OK) //command was sent but cannot create a an alarm - tough luck, read won't be processed then
                        return ZB_ZCL_STATUS_FAIL;
                }

                all_good = true;
                return ZB_ZCL_STATUS_SUCCESS;
            }

            template<read_attr_cfg_t cfg, std::meta::info... attribute_refls, class CallbackType>
            zb_zcl_status_t read(short_addr_t a, CallbackType &&cb) 
            { 
                return read_impl<cfg, attribute_refls...>(zb_addr_u{.addr_short = a.short_addr}, addr_mode_t::Dst16EP, a.ep, std::forward<CallbackType>(cb));
            }

            template<read_attr_cfg_t cfg, std::meta::info... attribute_refls, class CallbackType>
            zb_zcl_status_t read(long_addr_t a, CallbackType &&cb) 
            { 
                zb_addr_u addr;
                std::memcpy(addr.addr_long, a.long_addr, sizeof(a.long_addr));
                return read_impl<cfg, attribute_refls...>(addr, addr_mode_t::Dst64EP, a.ep, std::forward<CallbackType>(cb));
            }

            /**********************************************************************/
            /* Sending commands                                                   */
            /**********************************************************************/

            struct send_cmd_config_t
            {
                cmd_send_status_cb_t cb = nullptr;
                uint32_t timeout_ms = kCmdTimeoutDefault;
                bool response = true;
            };

            using cmd_send_result_t = std::expected<cmd_id_t, zb_ret_t>;

            //returns a reflection of the concrete instantiation of the send_cmd_impl with parameters from cmd_t
            template<class cmd_t, send_cmd_config_t cfg>
            consteval static std::meta::info inject_cmd_params()
            {
                constexpr size_t param_count = cmd_t::g_Params.size();
                return [&]<size_t... Is>(std::index_sequence<Is...>) consteval {
                    return ^^send_cmd_impl<cfg, typename [:cmd_t::g_Params[Is]:]...>;
                }(std::make_index_sequence<param_count>{});
            }

            template<std::meta::info cmd_out_refl, send_cmd_config_t cfg={}, class... Args> requires (!is_zb_addr_type_c<Args> && ...)
            cmd_send_result_t send_cmd(Args const&...args)
            {
                using mem_t = refl::mem_ptr_traits<decltype(&[:cmd_out_refl:])>::MemberType;
                static_assert(mem_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
                static constexpr auto cmd_a = *get_sending_command_annotation(cmd_out_refl);
                static constexpr auto cluster_a = *get_parent_cluster_annotation(cmd_out_refl);
                static constexpr auto send_cmd_impl_refl = inject_cmd_params<mem_t, cfg>();
                return [:send_cmd_impl_refl:](cmd_a, cluster_a, {.addr_short = 0}, addr_mode_t::NoAddr_NoEP, 0, args...);
            }

            template<std::meta::info cmd_out_refl, send_cmd_config_t cfg={}, class... Args>
            cmd_send_result_t send_cmd(short_addr_t a, Args const&...args)
            {
                using mem_t = refl::mem_ptr_traits<decltype(&[:cmd_out_refl:])>::MemberType;
                static_assert(mem_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
                static constexpr auto cmd_a = *get_sending_command_annotation(cmd_out_refl);
                static constexpr auto cluster_a = *get_parent_cluster_annotation(cmd_out_refl);
                static constexpr auto send_cmd_impl_refl = inject_cmd_params<mem_t, cfg>();
                return [:send_cmd_impl_refl:](cmd_a, cluster_a, {.addr_short = a.short_addr}, addr_mode_t::Dst16EP, a.ep, args...);
            }

            template<std::meta::info cmd_out_refl, send_cmd_config_t cfg={}, class... Args>
            cmd_send_result_t send_cmd(long_addr_t a, Args const&...args)
            {
                using mem_t = refl::mem_ptr_traits<decltype(&[:cmd_out_refl:])>::MemberType;
                static_assert(mem_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
                static constexpr auto cmd_a = *get_sending_command_annotation(cmd_out_refl);
                static constexpr auto cluster_a = *get_parent_cluster_annotation(cmd_out_refl);
                static constexpr auto send_cmd_impl_refl = inject_cmd_params<mem_t, cfg>();
                zb_addr_u addr;
                std::memcpy(addr.addr_long, a.long_addr, sizeof(a.long_addr));
                return [:send_cmd_impl_refl:](cmd_a, cluster_a, addr, addr_mode_t::Dst64EP, a.ep, args...);
            }

            template<std::meta::info cmd_out_refl, send_cmd_config_t cfg={}, class... Args>
            cmd_send_result_t send_cmd(group_addr_t a, Args const&...args)
            {
                using mem_t = refl::mem_ptr_traits<decltype(&[:cmd_out_refl:])>::MemberType;
                static_assert(mem_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
                static constexpr auto cmd_a = *get_sending_command_annotation(cmd_out_refl);
                static constexpr auto cluster_a = *get_parent_cluster_annotation(cmd_out_refl);
                static constexpr auto send_cmd_impl_refl = inject_cmd_params<mem_t, cfg>();
                return [:send_cmd_impl_refl:](cmd_a, cluster_a, {.addr_short = a.group}, addr_mode_t::Group_NoEP, 0, args...);
            }

            template<std::meta::info cmd_out_refl, send_cmd_config_t cfg={}, class... Args>
            cmd_send_result_t send_cmd(bind_id_addr_t a, Args const&...args)
            {
                using mem_t = refl::mem_ptr_traits<decltype(&[:cmd_out_refl:])>::MemberType;
                static_assert(mem_t::g_ParamsTotalSize <= kMaxAllowedArgumentSize, "Too many arguments or arguments are too big");
                static constexpr auto cmd_a = *get_sending_command_annotation(cmd_out_refl);
                static constexpr auto cluster_a = *get_parent_cluster_annotation(cmd_out_refl);
                static constexpr auto send_cmd_impl_refl = inject_cmd_params<mem_t, cfg>();
                return [:send_cmd_impl_refl:](cmd_a, cluster_a, {.addr_short = 0}, addr_mode_t::EPAsBindTableId, a.bind_table_id, args...);
            }

            template<class ClusterType>
            constexpr auto& handler() const
            {
                constexpr auto ca_opt = get_cluster_annotation(^^ClusterType);
                constexpr static_assert_str_t cluster_error_msg = []() consteval{
                    static_assert_str_t res;
                    res = "'";
                    res += std::meta::display_string_of(std::meta::dealias(^^ClusterType));
                    res += "' is not a valid cluster";
                    return res;
                }();
                static_assert(ca_opt, cluster_error_msg);
                constexpr auto ca = *ca_opt;
                constexpr auto prefix = "handler_";
                constexpr auto mem = refl::find_member_by_name(^^handlers_t, generate_cluster_handler_name(prefix, ca.id, ca.role));
                constexpr static_assert_str_t error_msg = []() consteval{
                    static_assert_str_t res;
                    res = "There is no special handler for cluster '";
                    res += std::meta::display_string_of(std::meta::dealias(^^ClusterType));
                    res += "'";
                    return res;
                }();
                static_assert(mem != std::meta::info{}, error_msg);
                return handlers.[:mem:];
            }

            template<class ClusterType>
            constexpr auto& cluster() const
            {
                constexpr auto c = find_cluster(^^ClusterType);
                static_assert(c, "Cannot find a cluster");
                return [:ep_ref:].[:c->cluster:];
            }

            template<class ClusterType>
            static consteval auto cluster_member_reflection()
            {
                constexpr auto c = find_cluster(^^ClusterType);
                static_assert(c, "Cannot find a cluster");
                return c->cluster;
            }

            void init()
            {
                [[maybe_unused]]auto bufsAllocationFailures = g_PreAllocBufs.init();
                ZB_ASSERT(bufsAllocationFailures == 0);

                template for(constexpr auto m : std::define_static_array(std::meta::nonstatic_data_members_of(^^handlers_t, std::meta::access_context::current())))
                {
                    using cluster_handler_type_t = typename [:std::meta::type_of(m):];
                    if constexpr (cluster_handler_can_init_with_ep_front<cluster_handler_type_t, std::remove_cvref_t<decltype(*this)>>)
                        handlers.[:m:].init(*this);
                    else if constexpr (cluster_handler_can_init_with_ep<cluster_handler_type_t>)
                        handlers.[:m:].init(epa.ep);
                    else if constexpr (cluster_handler_can_init<cluster_handler_type_t>)
                        handlers.[:m:].init();
                }
            }

            private:

            template<std::meta::info... attribute_refls>
            static consteval bool all_attributes_from_same_cluster()
            {
                constexpr auto golden_sample_opt = get_parent_cluster_annotation(attribute_refls...[0]);
                static_assert(golden_sample_opt, "Invalid attribute provided");
                constexpr auto golden_sample = *golden_sample_opt;
                template for(constexpr size_t i : std::ranges::views::iota(size_t(0), sizeof...(attribute_refls)))
                {
                    constexpr auto sample_opt = get_parent_cluster_annotation(attribute_refls...[i]);
                    static_assert(sample_opt, "Invalid attribute provided");
                    constexpr auto sample = *sample_opt;
                    if (golden_sample.id != sample.id || golden_sample.role != sample.role)
                        return false;
                }
                return true;
            }

            static consteval std::optional<cluster_a> has_counterpart_cluster(std::meta::info attr_refl)
            {
                auto requested_cluster_ref = std::meta::parent_of(attr_refl);
                auto req_ca_opt = get_cluster_annotation(requested_cluster_ref);
                if (!req_ca_opt)
                    return std::nullopt;
                auto requested_cluster_id = (*req_ca_opt).id;
                auto requested_role = (*req_ca_opt).role;

                static constexpr auto local_cluster_r = ^^typename cluster_list_factory_t<ep_ref>::cluster_list_t;
                static constexpr auto local_cluster_mems = std::define_static_array(refl::nsdms_with_parents(local_cluster_r));
                template for(constexpr auto m : local_cluster_mems)
                {
                    constexpr auto zbm_cluster_refl = std::meta::type_of(m);
                    using zbm_cluster_t = typename [:zbm_cluster_refl:];
                    constexpr auto zbm_cluster_type = std::meta::type_of(zbm_cluster_t::cluster_data_ref_refl);
                    constexpr auto ca_opt = get_cluster_annotation(zbm_cluster_type);
                    if constexpr (ca_opt)
                    {
                        if (((*ca_opt).id == requested_cluster_id) && ((*ca_opt).role != requested_role))
                            return ca_opt;
                    }
                }
                return std::nullopt;
            }

            template<send_cmd_config_t cfg, class... Args>
            cmd_send_result_t send_cmd_impl(cmd_out_a cmd_a, cluster_rt_a clust_a, zb_addr_u addr, addr_mode_t mode, uint8_t dst_ep, Args const&...args)
            {
                zb_bufid_t b = g_PreAllocBufs.allocate();
                if (b == ZB_BUF_INVALID)
                    return std::unexpected(RET_NO_RESOURCES);
                issued_cmd_t *pIssued;
                if constexpr (cfg.cb)
                {
                    pIssued = find_free_issued_cmd_entry();
                    if (!pIssued)
                    {
                        g_PreAllocBufs.deallocate(b);
                        return std::unexpected(RET_NO_RESOURCES);
                    }
                }else
                    pIssued = nullptr;

                auto kTimeout = cfg.timeout_ms == kCmdTimeoutDefault ? cmd_a.timeout_ms : cfg.timeout_ms;
                if (kTimeout >= 60 * 1000)
                {
                    ZB_ASSERT(false);//1 minute of not being able to send a command is a total failure. Timeouts above that don't make sense. Also 1 minute is really big.
                    g_PreAllocBufs.deallocate(b);
                    return std::unexpected(RET_INVALID_PARAMETER);
                }

                zb_ret_t ret = send_cmd_raw<Args...>(b, on_send_cmd_cb, cmd_a, clust_a, addr, mode, dst_ep, epa.ep, send_cmd_raw_config_t{.default_response = cfg.response, .aps_ack = cfg.response}, args...);
                if (RET_OK != ret)
                {
                    g_PreAllocBufs.deallocate(b);
                    return std::unexpected(ret);
                }

                if constexpr (cfg.cb)
                {
                    pIssued->buf = b;
                    pIssued->cb = cfg.cb;
                    pIssued->cmd_id = g_cmd_num;
                    if (kTimeout && (ret = zigbee_schedule_alarm(on_send_cmd_timeout, b, ZB_MILLISECONDS_TO_BEACON_INTERVAL(kTimeout))) != RET_OK)
                    {
                        pIssued->buf = ZB_BUF_INVALID;
                        return std::unexpected(ret);
                    }
                    return g_cmd_num++;
                }

                //abusing error channel of unexpected for shoot-and-forget case
                return std::unexpected(RET_OK);//shoot-and-forget are not interested in cmd ids anyways, so returning RET_OK
            }

            using read_attr_error_t = std::expected<void,zb_ret_t>;
            template<class... ArgsT>
            struct typed_read_attribute_callback_signature_helper
            {
                //expected 'shape' of user's callback, NB!: std::optional, not plain reference
                using callback_t = zbm::tools::fixed_function_t<kUserReadAttributeCallbackSize,void(read_attr_error_t err, std::optional<ArgsT> const&...)>;
            };

            template<std::meta::info... attribute_refls>
            static consteval std::meta::info get_read_attribute_callback_type()
            {
                auto cb_helper = std::meta::substitute(^^typed_read_attribute_callback_signature_helper, {std::meta::type_of(attribute_refls)...});
                return std::meta::members_of(cb_helper, std::meta::access_context::current())[0];//'using' alias callback_t
            }

            template<std::meta::info... attribute_refls>
            static consteval std::meta::info get_read_attribute_tuple_storage_type()
            {
                auto make_optional = [](std::meta::info attr_refl) consteval{
                    return std::meta::substitute(^^std::optional, {std::meta::type_of(attr_refl)});
                };
                return std::meta::substitute(^^std::tuple, {make_optional(attribute_refls)...});
            }

            template<std::meta::info a_refl>
            consteval static auto get_optional_nullopt() { return std::nullopt; }

            template<std::meta::info... attribute_refls>
            struct read_attributes_response_handler_helper
            {
                using cb_t = typename [:get_read_attribute_callback_type<attribute_refls...>():];
                using tuple_t = typename [:get_read_attribute_tuple_storage_type<attribute_refls...>():];
                using span_t = std::span<const std::uint8_t>;

                //data:
                cb_t cb;

                //functions:

                template<size_t StorageIdx, std::meta::info attribute_refl>
                static bool try_store_attr(uint16_t attr_id, uint8_t received_type, span_t value, tuple_t &storage)
                {
                    constexpr auto a = get_attribute_annotation(attribute_refl);
                    if (a.id == attr_id)
                    {
                        if (uint8_t(a.type) == received_type)
                        {
                            //TODO: add also support for variable and custom types like str_t, bin_t
                            //types match, can safely decode
                            auto &dst = std::get<StorageIdx>(storage);
                            typename [:std::meta::type_of(attribute_refl):] local;
                            if (sizeof(local) <= value.size())
                            {
                                std::memcpy(&local, value.data(), sizeof(local));
                                //TODO: add sentinel checking if it exists for a type
                                dst.emplace(local);
                            }
                        }
                        return true;
                    }
                    return false;
                }

                static void decode_into_slot(uint16_t attr_id, uint8_t received_type, span_t value, tuple_t &storage)
                {
                    [&]<size_t...Idxs>(std::index_sequence<Idxs...>)
                    {
                        return (try_store_attr<Idxs, attribute_refls>(attr_id, received_type, value, storage) || ...);
                    }(std::make_index_sequence<std::tuple_size_v<tuple_t>>());
                }

                struct type_value_check_res_t
                {
                    uint8_t type;
                    span_t value_bytes;
                    span_t payload;
                };

                static std::optional<type_value_check_res_t> check_attribute_type_value(span_t payload)
                {
                    uint8_t type = payload[0];
                    //TODO: add support for CharStr and OctetStr
                    if (type_t(type) > type_t::Double /*type_t::CharStr*/)
                    {
                        switch(type_t(type))
                        {
                            using enum type_t;
                            //also these are fine
                            case TimeOfDay:
                            case Date:
                            case UTCTime:
                            case ClusterID:
                            case AttributeID:
                            case BACnetOID:
                            case IEEEAddr:
                            case Sec128Key:
                                break;
                            default:
                                return std::nullopt;
                        }
                    }

                    payload = payload.subspan(1);
                    uint8_t min_size = 1;
                    if (payload.size() < min_size) return std::nullopt;
                    auto type_size = zb_zcl_get_attribute_size(type, (uint8_t*)payload.data());
                    if (!type_size || type_size > payload.size()) return std::nullopt;

                    auto value_bytes = payload.first(type_size);
                    payload = payload.subspan(type_size);
                    return type_value_check_res_t{type, value_bytes, payload};
                }

                zb_uint8_t operator()(zb_bufid_t bufid, int request_idx, read_attr_error_t err)
                {
                    if (!err)
                    {
                        cb(err, get_optional_nullopt<attribute_refls>()...);
                        return ZB_TRUE;
                    }

                    tuple_t args_local_storage;//this is where arguments for calling 'cb' go, decoded from bufid (correct type alignment and stuff...)
                    {
                        buf_ptr_t buf{bufid};
                        span_t payload = buf.const_view();
                        while(payload.size() >= 3)
                        {
                            uint16_t attr_id;
                            std::memcpy(&attr_id, payload.data(), 2); // LE wire format
                            uint8_t status = payload[2];
                            payload = payload.subspan(3);
                            if (status != ZB_ZCL_STATUS_SUCCESS) {
                                // Record ends here: no attr_type, no value bytes
                                //handle_status(attr_id, status);
                                continue;
                            }

                            if (payload.empty()) break;
                            auto check_res = check_attribute_type_value(payload);
                            if (!check_res) break;

                            auto [type, value_bytes, new_payload] = *check_res;
                            payload = new_payload;

                            decode_into_slot(attr_id, type, value_bytes, args_local_storage);
                        }
                        //buffer freed
                    }

                    //invoke callback
                    [&]<size_t... Idxs>(std::index_sequence<Idxs...>)
                    {
                        cb({}, std::get<Idxs>(args_local_storage)...);
                    }(std::make_index_sequence<std::tuple_size_v<tuple_t>>());
                    return ZB_TRUE;
                }
            };

            struct read_attr_req_t
            {
                using generic_read_cb_t = zbm::tools::fixed_function_t<kInternalReadAttributeCallbackSize, zb_uint8_t(zb_uint8_t param, int request_idx, read_attr_error_t err)>;

                inline static std::bitset<kMaxReadAttributeRequests> g_timeout_ids{};
                static constexpr uint8_t kNoTimeout = ZB_ALARM_ANY_PARAM;

                static void free_timeout_id(uint8_t id)
                {
                    if (id == kNoTimeout) return;
                    ZB_ASSERT(g_timeout_ids.test(id));
                    g_timeout_ids.reset(id);
                }

                static uint8_t get_timeout_id()
                {
                    for(uint8_t i = 0; i < kMaxReadAttributeRequests; ++i)
                    {
                        if (!g_timeout_ids.test(i))
                        {
                            g_timeout_ids.set(i);
                            return i;
                        }
                    }
                    return kNoTimeout;
                }

                generic_read_cb_t internal_callback;
                uint16_t cluster_id = 0xFFFF;
                uint8_t timeout_id = kNoTimeout;
                uint8_t seq_num = ZB_ZDO_INVALID_TSN;
                struct{
                    frame_direction_t expected_direction : 1 = {};
                    uint8_t timeout_armed : 1 = false;
                    uint8_t unused : 6 = {};
                }bits;
                zb_bufid_t buf = ZB_BUF_INVALID;
                uint8_t dst_ep = 0;
                zb_zcl_addr_t dest_addr;

                void free() { 
                    if (bits.timeout_armed)
                    {
                        bits.timeout_armed = false;
                        zigbee_schedule_alarm_cancel(on_send_read_attr_timeout, timeout_id);
                    }
                    cluster_id = 0xFFFF; 
                    seq_num = ZB_ZDO_INVALID_TSN;
                    buf = ZB_BUF_INVALID;
                    free_timeout_id(timeout_id);
                    timeout_id = kNoTimeout;
                    internal_callback = {};
                }
                bool is_free() const { return cluster_id == 0xFFFF; }

                void allocate_for(uint16_t _cluster_id, frame_direction_t direction)
                {
                    assert(is_free() && "Entry not free");
                    cluster_id = _cluster_id;
                    bits.expected_direction = direction;
                    timeout_id = get_timeout_id();
                }
            };

            static std::optional<read_attr_req_t&> find_free_read_attribute_request_slot()
            {
                for(size_t i = 0; i < kMaxReadAttributeRequests; ++i)
                {
                    if (g_IssuedAttributeReads[i].is_free())
                        return g_IssuedAttributeReads[i];
                }
                return std::nullopt;
            }

            static bool response_address_matches(
                    const read_attr_req_t &req,
                    const zb_zcl_addr_t &source)
            {
                const auto &expected = req.dest_addr;

                if (expected.addr_type == source.addr_type)
                    return expected == source;

                // Normal ZBOSS response: source is short, request used IEEE.
                if (expected.addr_type == ZB_ZCL_ADDR_TYPE_IEEE
                        && source.addr_type == ZB_ZCL_ADDR_TYPE_SHORT)
                {
                    zb_ieee_addr_t source_ieee;
                    return zb_address_ieee_by_short(
                            source.u.short_addr, source_ieee) == RET_OK
                        && std::memcmp(expected.u.ieee_addr, source_ieee,
                                sizeof(source_ieee)) == 0;
                }

                // Support the reverse representation mismatch as well.
                if (expected.addr_type == ZB_ZCL_ADDR_TYPE_SHORT
                        && source.addr_type == ZB_ZCL_ADDR_TYPE_IEEE)
                {
                    const auto source_short =
                        zb_address_short_by_ieee(source.u.ieee_addr);

                    return source_short != ZB_UNKNOWN_SHORT_ADDR
                        && expected.u.short_addr == source_short;
                }

                return false;
            }

            [[no_unique_address]]inline static std::array<read_attr_req_t, kMaxReadAttributeRequests> g_IssuedAttributeReads;

            static zb_uint8_t ep_zb_device_handler(zb_bufid_t bufid)
            {
                if constexpr (!kMaxReadAttributeRequests)
                    return ZB_FALSE;//shortcut out

                zb_zcl_parsed_hdr_t *cmd_info = ZB_BUF_GET_PARAM(bufid, zb_zcl_parsed_hdr_t);

                if (cmd_info->cmd_id != ZB_ZCL_CMD_READ_ATTRIB_RESP || !cmd_info->is_common_command)
                    return ZB_FALSE;//so far only read attribute responses can have special handling

                for(size_t i = 0; i < kMaxReadAttributeRequests; ++i)
                {
                    auto &req = g_IssuedAttributeReads[i];
                    if (!req.is_free() && (req.cluster_id == cmd_info->cluster_id) 
                            && (cmd_info->cmd_direction == (uint8_t)req.bits.expected_direction) 
                            && (cmd_info->seq_number == req.seq_num)
                            && (req.dst_ep == cmd_info->addr_data.common_data.src_endpoint)
                            && response_address_matches(req, cmd_info->addr_data.common_data.source))
                    {
                        auto cb = std::move(req.internal_callback);
                        req.free();//so that it could be re-used in the callback if needed
                        return cb(bufid, i, {});
                    }
                }
                return ZB_FALSE;//default processing
            }

            static void on_send_read_attr_cb(zb_uint8_t buf)
            {
                for(size_t i = 0; i < kMaxReadAttributeRequests; ++i)
                {
                    auto &req = g_IssuedAttributeReads[i];
                    if (!req.is_free() && (req.buf == buf))
                    {
                        zb_zcl_command_send_status_t *req_send_status = buf ? ZB_BUF_GET_PARAM(buf, zb_zcl_command_send_status_t) : nullptr;
                        auto status = req_send_status->status;
                        g_PreAllocBufs.deallocate(req.buf);
                        if (status != RET_OK)
                        {
                            auto cb = std::move(req.internal_callback);
                            req.free();
                            cb(ZB_BUF_INVALID, (int)i, std::unexpected(status));
                        }else
                            req.buf = ZB_BUF_INVALID;
                        return;
                    }
                }
                g_PreAllocBufs.deallocate(buf);
            }

            static void on_send_read_attr_timeout(uint8_t timeout_id)
            {
                for(size_t i = 0; i < kMaxReadAttributeRequests; ++i)
                {
                    auto &req = g_IssuedAttributeReads[i];
                    if (!req.is_free() && (req.timeout_id == timeout_id) && req.bits.timeout_armed)
                    {
                        //cannot deallocate, buffer is still owned by ZBOSS
                        //g_PreAllocBufs.deallocate(cmd.buf);
                        auto cb = std::move(req.internal_callback);
                        req.bits.timeout_armed = false;
                        req.free();
                        cb(ZB_BUF_INVALID, (int)i, std::unexpected(RET_TIMEOUT));
                        return;
                    }
                }
                //if we're here this timeout is irrelevant anyways
            }

            public:
                static constexpr zb_device_handler_t helper_get_device_handler_if_requested()
                {
                    if constexpr (epa.read_attribute_support)
                        return &ep_zb_device_handler;
                    else
                        return nullptr;
                }
        };


        //actual place where ZBOSS structures for attributes, commands for each cluster are stored
        constinit static inline cluster_list_factory_t<ep_ref>::cluster_list_t clusters{};
        //actual place where ZBOSS structures for endpoints with cluster descriptions are stored
        constinit static inline ep_front_t value{
            {.ep_data{epa, ep_front_t::helper_get_device_handler_if_requested(), cluster_list, meta_ctr_param_t<^^clusters>{}, meta_ctr_add_handler_param_t<global_cluster_info>{}}}
        };
        using handlers_factory_t = cluster_handler_factory_t<ep_ref>;
        using handlers_t = typename handlers_factory_t::handlers_t;
        constinit static inline handlers_t handlers = []<size_t...I>(std::index_sequence<I...>) constexpr{
            return handlers_t{[:ep_ref:].[:handlers_factory_t::cluster_mems_list[I]:]...};
        }(std::make_index_sequence<handlers_factory_t::cluster_mems_list.size()>());
    };
}

#endif
