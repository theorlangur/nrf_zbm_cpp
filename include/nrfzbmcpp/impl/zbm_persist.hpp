#ifndef ZBM_PERSIST_HPP
#define ZBM_PERSIST_HPP

#include "zbm_annotations.hpp"
#include "../tools/zbm_thread_lock.hpp"
#include <cstring>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace zbm
{
    /**********************************************************************/
    /* NVRAM datasets available to the application                        */
    /* (ZBOSS provides four application-specific datasets)                 */
    /**********************************************************************/
    enum class nvram_dataset_t : zb_uint8_t
    {
        App1 = (zb_uint8_t)ZB_NVRAM_APP_DATA1,
        App2 = (zb_uint8_t)ZB_NVRAM_APP_DATA2,
        App3 = (zb_uint8_t)ZB_NVRAM_APP_DATA3,
        App4 = (zb_uint8_t)ZB_NVRAM_APP_DATA4,
    };

    /**********************************************************************/
    /* The [[=persist_a]] annotation                                       */
    /*                                                                     */
    /* Put it on a cluster attribute member (together with [[=attribute_a]])*/
    /* or on any plain data member of the device context / endpoint / a    */
    /* nested container struct. The framework then:                        */
    /*  - generates the dataset image layout (serialize/deserialize),      */
    /*  - registers the ZBOSS NVRAM read/write/size callbacks for the      */
    /*    dataset via register_persisted_data() (before zigbee_enable()),  */
    /*  - for annotated attributes with autosave=true, saves the dataset   */
    /*    automatically whenever the attribute is written (locally through */
    /*    ep.set<>/set_checked<> or remotely through a ZCL write).         */
    /*                                                                     */
    /* version: a single byte stored before the dataset image. All members */
    /* of one dataset must carry the same version (checked at compile      */
    /* time). Bump it whenever the set/layout of the dataset's members     */
    /* changes - stored data with a different version is ignored and the   */
    /* compiled-in defaults are kept.                                      */
    /*                                                                     */
    /* autosave: for cluster attributes - trigger a dataset save on every  */
    /* write. Ignored for plain (non-ZCL) members: they can only be saved  */
    /* through the explicit API (save_persisted/save_persisted_all).       */
    /**********************************************************************/
    struct persist_a
    {
        nvram_dataset_t dataset = nvram_dataset_t::App1;
        uint8_t version = 0;
        bool autosave = true;
    };

    /**********************************************************************/
    /* Device-wide persistence policy: [[=persist_policy_a{...}]]          */
    /*                                                                     */
    /* Put it on the device context struct definition (or on the device    */
    /* context object) to choose how attribute writes / dirty marks are    */
    /* turned into NVRAM stores:                                           */
    /*  - Immediate (default): the dataset is stored synchronously right   */
    /*    at the attribute write (the old behaviour);                      */
    /*  - Debounced: writes are coalesced - a one-shot ZBOSS alarm stores  */
    /*    the dirty datasets window_ms after the last write; every write   */
    /*    inside the window restarts it;                                   */
    /*                                                                     */
    /* All alarms run in the ZBOSS thread context; scheduling them is      */
    /* thread/ISR-safe (zigbee_schedule_alarm marshals when needed).       */
    /**********************************************************************/
    enum class persist_save_mode_t : zb_uint8_t
    {
        Immediate = 0,
        Debounced,
    };

    struct persist_policy_a
    {
        persist_save_mode_t mode = persist_save_mode_t::Immediate;
        uint32_t window_ms = 1000;         //Debounced: window length
    };

    //policy of the device: annotation on the device context object or its type
    consteval persist_policy_a get_persist_policy(std::meta::info dev_ref)
    {
        auto anns = std::meta::annotations_of_with_type(dev_ref, ^^zbm::persist_policy_a);
        if (anns.empty())
        {
            auto ty = std::meta::remove_cvref(std::meta::type_of(dev_ref));
            anns = std::meta::annotations_of_with_type(ty, ^^zbm::persist_policy_a);
        }
        if (!anns.empty())
            return std::meta::extract<persist_policy_a>(anns[0]);
        return {};
    }

    namespace persist_impl
    {
        //installed by nvram_persistence_t::register_all(); invoked from the
        //generated cluster write hooks on autosave attribute writes
        using dataset_save_fn_t = zb_ret_t(*)(nvram_dataset_t);
        inline dataset_save_fn_t g_DatasetSaveFn = nullptr;

        //mode-dependent "request persistence" entry point, installed by
        //register_all() according to the device persistence policy
        using dataset_save_request_fn_t = void(*)(nvram_dataset_t);
        inline dataset_save_request_fn_t g_SaveRequestFn = nullptr;

        inline void request_dataset_save(nvram_dataset_t ds)
        {
            if (g_SaveRequestFn)
                g_SaveRequestFn(ds);
        }

        /******************************************************************/
        /* Deferred persistence machinery (Debounced policy)               */
        /*                                                                 */
        /* g_DirtyMask: one bit per dataset - set on a write request /     */
        /* dirty mark, cleared by the saver once the dataset is stored.    */
        /* A one-shot alarm (re)started by every request stores the dirty  */
        /* datasets when the window closes.                                */
        /******************************************************************/
        inline zb_uint8_t g_DirtyMask = 0;
        inline zb_uint8_t g_UsedDataSets = 0;
        inline thread::spin_lock_t g_StateLock;
        inline uint32_t g_DebounceWindowMs = 0;

        inline zb_uint8_t dataset_bit(nvram_dataset_t ds)
        {
            switch (ds)
            {
                case nvram_dataset_t::App1: return 0x01;
                case nvram_dataset_t::App2: return 0x02;
                case nvram_dataset_t::App3: return 0x04;
                case nvram_dataset_t::App4: return 0x08;
                default: return 0;
            }
        }

        inline void request_save_immediate(nvram_dataset_t ds)
        {
            if (g_DatasetSaveFn)
                g_DatasetSaveFn(ds);
        }

        inline void set_dirty_bit(nvram_dataset_t ds)
        {
            auto bit = dataset_bit(ds);
            if (bit == 0)
                return;
            thread::lock_guard_t l(&g_StateLock);
            g_DirtyMask |= bit;
        }

        inline void clear_dirty_bit(nvram_dataset_t ds)
        {
            auto bit = dataset_bit(ds);
            if (bit == 0)
                return;
            thread::lock_guard_t l(&g_StateLock);
            g_DirtyMask &= ~bit;
        }

        //take-and-clear every dirty bit (under the lock), store outside the
        //lock, restore the bit if the store failed
        inline bool save_dirty_datasets()
        {
            static constexpr nvram_dataset_t kAllDatasets[4] = {
                nvram_dataset_t::App1, nvram_dataset_t::App2,
                nvram_dataset_t::App3, nvram_dataset_t::App4};
            for(size_t i = 0; i < 4; ++i)
            {
                bool save_it = false;

                if (g_UsedDataSets & dataset_bit(kAllDatasets[i]))
                {
                    thread::lock_guard_t l(&g_StateLock);
                    auto bit = dataset_bit(kAllDatasets[i]);
                    if (bit != 0 && (g_DirtyMask & bit))
                    {
                        g_DirtyMask &= ~bit;
                        save_it = true;
                    }
                }
                if (save_it && (!g_DatasetSaveFn || g_DatasetSaveFn(kAllDatasets[i]) != RET_OK))
                {
                    thread::lock_guard_t l(&g_StateLock);
                    g_DirtyMask |= dataset_bit(kAllDatasets[i]);
                }
            }
            return g_DirtyMask == 0;
        }

        inline void reschedule_debounce_timeout();

        //Debounced: every request restarts the one-shot window alarm; the
        //alarm handler stores everything marked during the window
        inline void on_debounce_timeout(zb_uint8_t)
        {
            if (!save_dirty_datasets())
                reschedule_debounce_timeout();
        }

        inline void reschedule_debounce_timeout()
        {
            //this may run only from zigbee thread so RET_OVERFLOW is not really expected
            auto ret = zigbee_schedule_alarm_cancel(&on_debounce_timeout, 0);
            if (ret != RET_OVERFLOW)
            {
                ret = zigbee_schedule_alarm(&on_debounce_timeout, 0,
                        ZB_MILLISECONDS_TO_BEACON_INTERVAL(g_DebounceWindowMs));
                if (ret != RET_OK)
                {
                    //could not setup timer
                    //attempt to persist immediately
                    (void)save_dirty_datasets();
                    //failed to persist -> cannot reschedule, since we've just failed to do so
                }
            }else
            {
                //weird
                ZB_ASSERT(false);
                //but ok, it'll be the old debounce window
            }
        }

        inline void request_save_debounced(nvram_dataset_t ds)
        {
            if (!(g_UsedDataSets & dataset_bit(ds)))
                return;

            auto bit = dataset_bit(ds);
            if (bit == 0)
                return;
            {
                thread::lock_guard_t l(&g_StateLock);
                g_DirtyMask |= bit;
            }

            //restart the window
            reschedule_debounce_timeout();
        }

        struct persist_type_check_res_t
        {
            bool valid = true;
            static_assert_str_t message;
        };

        consteval persist_type_check_res_t check_persisted_member_type(std::meta::info m)
        {
            persist_type_check_res_t res;
            if (!std::meta::is_trivially_copyable_type(std::meta::type_of(m)))
            {
                res.valid = false;
                res.message += "persisted member '";
                if (std::meta::has_identifier(m))
                    res.message += std::meta::identifier_of(m);
                else
                    res.message += std::meta::display_string_of(m);
                res.message += "' must be trivially copyable: use arithmetic types, enums, bool, float, plain aggregates or packed structs (no std::string, no classes with user-defined copy/destructors)";
            }
            return res;
        }
    }

    //cluster-local descriptor: consumed by the generated attribute-write hook
    struct persisted_attr_desc_t
    {
        std::meta::info attr;//reflection of the attribute member, relative to the cluster object
        attribute_a annotation;
        persist_a persist;
        size_t image_size = 0;
    };

    //device-level descriptor: consumed by the dataset image serialization
    struct persisted_member_desc_t
    {
        std::meta::info expr;//reflection of the full member expression, rooted at the device context object
        nvram_dataset_t dataset = nvram_dataset_t::App1;
        uint8_t version = 0;
        size_t image_size = 0;
    };

    /**********************************************************************/
    /* Extraction                                                          */
    /**********************************************************************/

    //collects [[=attribute_a]]+[[=persist_a]] members of a cluster
    //(members are reflected relative to the cluster object itself)
    consteval std::vector<persisted_attr_desc_t> extract_persisted_attributes(std::meta::info cluster)
    {
        std::vector<persisted_attr_desc_t> res;
        std::meta::info cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster));
        auto mems = refl::nsdms_with_parents(cluster_type);
        for(auto m : mems)
        {
            auto attr_annotations = std::meta::annotations_of_with_type(m, ^^zbm::attribute_a);
            auto persist_annotations = std::meta::annotations_of_with_type(m, ^^zbm::persist_a);
            if (!attr_annotations.empty() && !persist_annotations.empty())
            {
                auto pa = std::meta::extract<persist_a>(persist_annotations[0]);
                res.push_back({
                    .attr = m,
                    .annotation = derive_member_annotation(m, attr_annotations[0]),
                    .persist = pa,
                    .image_size = std::meta::size_of(m)
                });
            }
        }
        return res;
    }

    struct persist_attr_check_res_t
    {
        bool valid = true;
        static_assert_str_t message;
    };

    //diagnostics for persisted cluster attributes:
    //- [[=persist_a]] on a cluster member without [[=attribute_a]] is not supported
    //- persisted attribute members must be trivially copyable
    consteval persist_attr_check_res_t check_persisted_attributes(std::meta::info cluster)
    {
        persist_attr_check_res_t res;
        std::meta::info cluster_type = std::meta::remove_cvref(std::meta::type_of(cluster));
        auto mems = refl::nsdms_with_parents(cluster_type);
        for(auto m : mems)
        {
            auto attr_annotations = std::meta::annotations_of_with_type(m, ^^zbm::attribute_a);
            auto persist_annotations = std::meta::annotations_of_with_type(m, ^^zbm::persist_a);
            if (!persist_annotations.empty() && attr_annotations.empty())
            {
                res.valid = false;
                if (res.message.size() != 0)
                    res.message += "; ";
                res.message += "persist_a on cluster member '";
                res.message += std::meta::identifier_of(m);
                res.message += "' is not supported: only ZCL attributes of clusters are persisted; add attribute_a to the member or move it out of the cluster";
            }
            else if (!attr_annotations.empty() && !persist_annotations.empty())
            {
                auto tc = persist_impl::check_persisted_member_type(m);
                if (!tc.valid)
                {
                    res.valid = false;
                    if (res.message.size() != 0)
                        res.message += "; ";
                    res.message += tc.message;
                }
            }
        }
        return res;
    }

    consteval bool has_persist_annotation(std::meta::info m)
    {
        return !std::meta::annotations_of_with_type(m, ^^zbm::persist_a).empty();
    }

    consteval persist_a get_persist_annotation(std::meta::info m)
    {
        auto anns = std::meta::annotations_of_with_type(m, ^^zbm::persist_a);
        if (!anns.empty())
            return std::meta::extract<persist_a>(anns[0]);
        return {};
    }

    consteval bool is_cluster_member(std::meta::info m)
    {
        return get_cluster_annotation(std::meta::type_of(m)).has_value();
    }

    /* Recursively walks the device context object:
     *  - [[=persist_a]] members become image leaves;
     *  - cluster members (cluster_a on the type) contribute only their
     *    annotated attributes - the framework does not recurse into other
     *    cluster internals;
     *  - any other complete class-type member is treated as a plain container
     *    and walked (endpoints are just such containers);
     *  - everything else is skipped.
     * Member expressions are rooted at 'root' (the device context object).
     * All branches are if-constexpr with conditions computed by consteval
     * helpers: a runtime if/else-if chain over reflection queries mixed with
     * if constexpr makes GCC 16 take/evaluate the wrong branches inside a
     * template for loop. */
    template<std::meta::info root, int Depth = 16>
    consteval std::vector<persisted_member_desc_t> extract_persisted_members()
    {
        std::vector<persisted_member_desc_t> res;
        static constexpr auto ty = std::meta::remove_cvref(std::meta::type_of(root));
        static constexpr auto mems = std::define_static_array(std::meta::nonstatic_data_members_of(ty, std::meta::access_context::current()));
        template for (constexpr auto m : mems)
        {
            constexpr bool is_persisted = has_persist_annotation(m);
            constexpr bool is_cluster = !is_persisted && is_cluster_member(m);
            constexpr auto mem_type = std::meta::remove_cvref(std::meta::type_of(m));
            constexpr bool is_plain_class = !is_persisted && !is_cluster
                    && (Depth > 0)
                    && std::meta::is_class_type(mem_type)
                    && std::meta::is_complete_type(mem_type);

            if constexpr (is_persisted)
            {
                constexpr auto tc = persist_impl::check_persisted_member_type(m);
                static_assert(tc.valid, tc.message);
                constexpr auto pa = get_persist_annotation(m);
                res.push_back({
                    .expr = std::meta::reflect_object([:root:].[:m:]),
                    .dataset = pa.dataset,
                    .version = pa.version,
                    .image_size = std::meta::size_of(m)
                });
            }
            else if constexpr (is_cluster)
            {
                //cluster member: annotated attributes only
                constexpr auto persist_check = check_persisted_attributes(std::meta::reflect_object([:root:].[:m:]));
                static_assert(persist_check.valid, persist_check.message);
                static constexpr auto attrs = std::define_static_array(extract_persisted_attributes(std::meta::reflect_object([:root:].[:m:])));
                template for (constexpr auto ad : attrs)
                {
                    auto pa = ad.persist;
                    res.push_back({
                        .expr = std::meta::reflect_object([:root:].[:m:].[:ad.attr:]),
                        .dataset = pa.dataset,
                        .version = pa.version,
                        .image_size = ad.image_size
                    });
                }
            }
            else if constexpr (is_plain_class)
            {
                //plain container (including endpoint structs): walk into it
                auto sub = extract_persisted_members<std::meta::reflect_object([:root:].[:m:]), Depth - 1>();
                res.insert(res.end(), sub.begin(), sub.end());
            }
        }
        return res;
    }

    struct persist_verify_res_t
    {
        bool ok = true;
        static_assert_str_t message;
    };

    //all members of one dataset must agree on the version byte
    consteval persist_verify_res_t verify_persisted_members(std::span<const persisted_member_desc_t> members)
    {
        persist_verify_res_t res;
        for(size_t i = 0; i < members.size(); ++i)
            for(size_t j = i + 1; j < members.size(); ++j)
                if (members[i].dataset == members[j].dataset && members[i].version != members[j].version)
                {
                    res.ok = false;
                    res.message += "persisted members of dataset ";
                    res.message += (unsigned)members[i].dataset;
                    res.message += " disagree on the version byte (";
                    res.message += (unsigned)members[i].version;
                    res.message += " vs ";
                    res.message += (unsigned)members[j].version;
                    res.message += ") - use one version per dataset";
                }
        return res;
    }

    /**********************************************************************/
    /* Wire-size mirror of zb_zcl_get_attribute_size (ZBOSS)               */
    /* Used to replicate the stack's own attribute copy inside the         */
    /* generated write hook (the hook runs before ZBOSS memcpy's the new   */
    /* value into the attribute storage).                                  */
    /* Types with a variable-length encoding (strings, arrays) and types   */
    /* unknown to the mirror are reported with 0 -> compile error at the   */
    /* point of use.                                                       */
    /**********************************************************************/
    consteval size_t zcl_attr_wire_size(type_t t)
    {
        switch (t)
        {
            case type_t::Raw8: case type_t::U8: case type_t::S8:
            case type_t::Bool: case type_t::Map8: case type_t::E8:
                return 1;
            case type_t::Raw16: case type_t::U16: case type_t::S16:
            case type_t::Map16: case type_t::E16: case type_t::HalfFloat:
            case type_t::ClusterID: case type_t::AttributeID:
                return 2;
            case type_t::Raw24: case type_t::U24: case type_t::S24: case type_t::Map24:
                return 3;
            case type_t::Raw32: case type_t::U32: case type_t::S32:
            case type_t::Map32: case type_t::Float:
            case type_t::UTCTime: case type_t::TimeOfDay: case type_t::Date:
                return 4;
            case type_t::Raw40: case type_t::U40: case type_t::S40: case type_t::Map40:
                return 5;
            case type_t::Raw48: case type_t::U48: case type_t::S48: case type_t::Map48:
                return 6;
            case type_t::Raw56: case type_t::U56: case type_t::S56: case type_t::Map56:
                return 7;
            case type_t::Raw64: case type_t::U64: case type_t::S64:
            case type_t::Map64: case type_t::Double: case type_t::IEEEAddr:
                return 8;
            case type_t::Sec128Key:
                return 16;
            default:
                return 0;//not supported for auto-save
        }
    }

    /* Applies an incoming attribute value to the member exactly the way
     * ZBOSS would (zb_zcl_get_attribute_size + memcpy into data_p). Called
     * from the generated cluster write hook so that the dataset serialization
     * triggered right afterwards observes the new value; ZBOSS repeats the
     * same copy after the hook returns, which is harmless. */
    template<std::meta::info cluster_ref, std::meta::info attr_mem, type_t zcl_type>
    void apply_attr_write(const uint8_t *new_value)
    {
        using T = typename [:std::meta::type_of(attr_mem):];
        constexpr size_t wire_sz = zcl_attr_wire_size(zcl_type);
        static_assert(wire_sz != 0, "Attribute ZCL type is not supported for persistence auto-save (see zcl_attr_wire_size)");
        static_assert(wire_sz <= sizeof(T), "Incoming attribute value is wider than the attribute member");
        std::memcpy((void*)&[:cluster_ref:].[:attr_mem:], new_value, wire_sz);
    }

    /**********************************************************************/
    /* Per-device persistence: dataset images, NVRAM callbacks, save API   */
    /**********************************************************************/
    template<std::meta::info dev_ref>
    struct nvram_persistence_t
    {
        static constexpr auto members = std::define_static_array(extract_persisted_members<dev_ref>());
        static constexpr auto version_check = verify_persisted_members(members);
        static_assert(version_check.ok, version_check.message);

        template<nvram_dataset_t D>
        static constexpr bool dataset_used()
        {
            bool res = false;
            template for (constexpr auto m : members)
                if constexpr (m.dataset == D)
                    res = true;
            return res;
        }

        template<nvram_dataset_t D>
        static constexpr uint8_t version_of()
        {
            uint8_t v = 0;
            template for (constexpr auto m : members)
                if constexpr (m.dataset == D)
                    v = m.version;
            return v;
        }

        //image layout: [version byte][member images in declaration order][0..3 zero pad]
        template<nvram_dataset_t D>
        static constexpr size_t image_size()
        {
            size_t sz = 1;
            template for (constexpr auto m : members)
                if constexpr (m.dataset == D)
                    sz += m.image_size;
            return sz;
        }

        //ZBOSS OSIF (zb_osif_nvram_write) rejects writes shorter than 4 bytes;
        //when size_cb() is not a multiple of 4, ZBOSS tries to write 1..3 bytes
        //of trailing padding after write_cb() returns, causing zb_assert.
        //Pad the NVRAM dataset image up to a 4-byte multiple (always >= 4).
        template<nvram_dataset_t D>
        static constexpr size_t aligned_image_size()
        {
            return (image_size<D>() + 3u) & ~size_t{3u};
        }

        template<nvram_dataset_t D>
        static void serialize(uint8_t *buf)
        {
            uint8_t *p = buf;
            *p++ = version_of<D>();
            template for (constexpr auto m : members)
                if constexpr (m.dataset == D)
                {
                    constexpr size_t sz = m.image_size;
                    std::memcpy(p, (const void*)&[:m.expr:], sz);
                    p += sz;
                }
        }

        template<nvram_dataset_t D>
        static void deserialize(const uint8_t *buf, size_t len)
        {
            constexpr size_t sz = image_size<D>();
            if (len < 1 || len < sz)
                return;//truncated or empty: keep the compiled-in defaults
            if (buf[0] != version_of<D>())
                return;//incompatible version: keep the compiled-in defaults
            const uint8_t *p = buf + 1;
            template for (constexpr auto m : members)
                if constexpr (m.dataset == D)
                {
                    constexpr size_t msz = m.image_size;
                    std::memcpy(static_cast<void*>(&[:m.expr:]), p, msz);
                    p += msz;
                }
        }

        template<nvram_dataset_t D>
        static void read_cb(zb_uint8_t page, zb_uint32_t pos, zb_uint16_t len)
        {
            constexpr size_t sz = aligned_image_size<D>();
            alignas(4) uint8_t buf[sz]{};
            zb_uint16_t n = (len < sz) ? len : (zb_uint16_t)sz;
            if (n > 0 && zb_nvram_read_data(page, pos, buf, n) == RET_OK)
                deserialize<D>(buf, n);
            //on any failure the compiled-in defaults are kept
        }

        template<nvram_dataset_t D>
        static zb_ret_t write_cb(zb_uint8_t page, zb_uint32_t pos)
        {
            constexpr size_t sz = aligned_image_size<D>();
            alignas(4) uint8_t buf[sz]{};
            serialize<D>(buf);
            return zb_nvram_write_data(page, pos, buf, (zb_uint16_t)sz);
        }

        template<nvram_dataset_t D>
        static zb_uint16_t size_cb()
        {
            return (zb_uint16_t)aligned_image_size<D>();
        }

        //explicit save request: must be issued from the ZBOSS thread context
        //marshal with zigbee_schedule_callback/zb_schedule_app_callback otherwise
        static zb_ret_t save(nvram_dataset_t ds)
        {
            //clear any pending deferred-save bit for this dataset first: a
            //write arriving while the image is serialized re-sets the bit,
            //so a failed store is retried by the deferred machinery
            //(no-op in Immediate mode)
            if (persist_impl::g_UsedDataSets & persist_impl::dataset_bit(ds))
                persist_impl::clear_dirty_bit(ds);
            zb_ret_t res;
            switch (ds)
            {
                case nvram_dataset_t::App1:
                    if constexpr (dataset_used<nvram_dataset_t::App1>())
                        res = zb_nvram_write_dataset(ZB_NVRAM_APP_DATA1);
                    else
                        res = RET_ERROR;
                    break;
                case nvram_dataset_t::App2:
                    if constexpr (dataset_used<nvram_dataset_t::App2>())
                        res = zb_nvram_write_dataset(ZB_NVRAM_APP_DATA2);
                    else
                        res = RET_ERROR;
                    break;
                case nvram_dataset_t::App3:
                    if constexpr (dataset_used<nvram_dataset_t::App3>())
                        res = zb_nvram_write_dataset(ZB_NVRAM_APP_DATA3);
                    else
                        res = RET_ERROR;
                    break;
                case nvram_dataset_t::App4:
                    if constexpr (dataset_used<nvram_dataset_t::App4>())
                        res = zb_nvram_write_dataset(ZB_NVRAM_APP_DATA4);
                    else
                        res = RET_ERROR;
                    break;
                default:
                    res = RET_ERROR;
                    break;
            }
            if (res != RET_OK)
            {
                if (persist_impl::g_UsedDataSets & persist_impl::dataset_bit(ds))
                    persist_impl::set_dirty_bit(ds);
            }
            return res;
        }

        static zb_ret_t save_all()
        {
            zb_ret_t res = RET_OK;
            if constexpr (dataset_used<nvram_dataset_t::App1>())
                if (auto r = save(nvram_dataset_t::App1); r != RET_OK) res = r;
            if constexpr (dataset_used<nvram_dataset_t::App2>())
                if (auto r = save(nvram_dataset_t::App2); r != RET_OK) res = r;
            if constexpr (dataset_used<nvram_dataset_t::App3>())
                if (auto r = save(nvram_dataset_t::App3); r != RET_OK) res = r;
            if constexpr (dataset_used<nvram_dataset_t::App4>())
                if (auto r = save(nvram_dataset_t::App4); r != RET_OK) res = r;
            return res;
        }

        //registers the NVRAM callbacks for all datasets in use and installs the
        //save-request machinery according to the device persistence policy.
        //must run before zigbee_enable() (datasets are read during stack init).
        static void register_all()
        {
            constexpr auto policy = get_persist_policy(dev_ref);
            persist_impl::g_DatasetSaveFn = &save;
            persist_impl::g_UsedDataSets = 0;
            if constexpr (policy.mode == persist_save_mode_t::Debounced)
            {
                persist_impl::g_SaveRequestFn = &persist_impl::request_save_debounced;
                persist_impl::g_DebounceWindowMs = policy.window_ms;
            }
            else
            {
                persist_impl::g_SaveRequestFn = &persist_impl::request_save_immediate;
            }
            if constexpr (dataset_used<nvram_dataset_t::App1>())
            {
                persist_impl::g_UsedDataSets |= persist_impl::dataset_bit(nvram_dataset_t::App1);
                zb_nvram_register_app1_read_cb(&read_cb<nvram_dataset_t::App1>);
                zb_nvram_register_app1_write_cb(&write_cb<nvram_dataset_t::App1>, &size_cb<nvram_dataset_t::App1>);
            }
            if constexpr (dataset_used<nvram_dataset_t::App2>())
            {
                persist_impl::g_UsedDataSets |= persist_impl::dataset_bit(nvram_dataset_t::App2);
                zb_nvram_register_app2_read_cb(&read_cb<nvram_dataset_t::App2>);
                zb_nvram_register_app2_write_cb(&write_cb<nvram_dataset_t::App2>, &size_cb<nvram_dataset_t::App2>);
            }
            if constexpr (dataset_used<nvram_dataset_t::App3>())
            {
                persist_impl::g_UsedDataSets |= persist_impl::dataset_bit(nvram_dataset_t::App3);
                zb_nvram_register_app3_read_cb(&read_cb<nvram_dataset_t::App3>);
                zb_nvram_register_app3_write_cb(&write_cb<nvram_dataset_t::App3>, &size_cb<nvram_dataset_t::App3>);
            }
            if constexpr (dataset_used<nvram_dataset_t::App4>())
            {
                persist_impl::g_UsedDataSets |= persist_impl::dataset_bit(nvram_dataset_t::App4);
                zb_nvram_register_app4_read_cb(&read_cb<nvram_dataset_t::App4>);
                zb_nvram_register_app4_write_cb(&write_cb<nvram_dataset_t::App4>, &size_cb<nvram_dataset_t::App4>);
            }
        }
    };

    /**********************************************************************/
    /* Free-function API (dev_ref is the reflection of the device context  */
    /* object, i.e. ^^dev_ctx)                                             */
    /**********************************************************************/

    //registers NVRAM callbacks for all datasets in use; call before zigbee_enable()
    template<std::meta::info dev_ref>
    void register_persisted_data()
    {
        nvram_persistence_t<dev_ref>::register_all();
    }

    //explicitly stores one dataset into NVRAM (ZBOSS thread context!)
    template<std::meta::info dev_ref>
    zb_ret_t save_persisted(nvram_dataset_t ds)
    {
        return nvram_persistence_t<dev_ref>::save(ds);
    }

    //explicitly stores all datasets in use (ZBOSS thread context!)
    template<std::meta::info dev_ref>
    zb_ret_t save_persisted_all()
    {
        return nvram_persistence_t<dev_ref>::save_all();
    }

    /* Requests persistence of one dataset according to the configured policy:
     *  - Immediate:  stored now (equivalent to save_persisted);
     *  - Debounced:  (re)starts the debounce window - the dataset is stored
     *                when the window closes.
     * Use after modifying plain (non-ZCL) persisted members; attribute
     * writes trigger the same path automatically. */
    template<std::meta::info dev_ref>
    void mark_persisted_data_dirty(nvram_dataset_t ds)
    {
        persist_impl::request_dataset_save(ds);
    }
}

#endif
