#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

static zbm::cmd_handling_result_t incoming_handler()
{
    return {};
}

struct [[=zbm::cluster_a{.id = 0xfc80}]] incoming_cluster_t
{
    [[=zbm::cmd_in_a{0x10}]]
    zbm::cmd_handling_result_t (*on_command)() = {};
};

struct validated_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc81, .handler = ^^validated_handler_t}]] validated_cluster_t
{
    [[=zbm::attribute_a{.id = 1, .a = zbm::access_t::RW}]]
    zb_uint8_t value{};
};
struct validated_handler_t
{
    validated_cluster_t &cluster;
    static zb_ret_t validate_value(zb_uint8_t *) { return RET_OK; }
};

struct hook_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc82, .handler = ^^hook_handler_t}]] hook_cluster_t
{
    [[=zbm::attribute_a{.id = 1, .a = zbm::access_t::RW}]]
    zb_uint8_t value{};
};
struct hook_handler_t
{
    hook_cluster_t &cluster;
    static void hook_value(zb_uint8_t, zb_uint8_t) {}
};

struct ep_t
{
    incoming_cluster_t incoming;
    validated_cluster_t validated;
    hook_cluster_t hook;
};

struct ep3_t
{
    incoming_cluster_t incoming;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep1;
    [[=zbm::ep_a{.ep = 2, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep2;
    [[=zbm::ep_a{.ep = 3, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep3_t ep3;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{
    .ep1 = {.incoming = {.on_command = &incoming_handler}},
    .ep2 = {},
    .ep3 = {.incoming = {.on_command = &incoming_handler}}
}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr auto incoming_ref1 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.incoming);
constexpr auto incoming_ref2 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep2.incoming);
constexpr auto incoming_ref3 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep3.incoming);
constexpr auto validated_ref1 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.validated);
constexpr auto validated_ref2 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep2.validated);
constexpr auto hook_ref1 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.hook);
constexpr auto hook_ref2 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep2.hook);

template<std::meta::info cluster_ref, std::meta::info cluster_mem>
using cluster_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(cluster_ref),
    std::meta::reflect_constant(cluster_mem)
}):];

static constinit cluster_desc_t<incoming_ref1, ^^ep_t::incoming> incoming_desc1{};
static constinit cluster_desc_t<incoming_ref2, ^^ep_t::incoming> incoming_desc2{};
static constinit cluster_desc_t<incoming_ref3, ^^ep3_t::incoming> incoming_desc3{};
static constinit cluster_desc_t<validated_ref1, ^^ep_t::validated> validated_desc1{};
static constinit cluster_desc_t<hook_ref1, ^^ep_t::hook> hook_desc1{};
constexpr auto incoming_desc_ref1 = std::meta::reflect_object(incoming_desc1);
constexpr auto incoming_desc_ref2 = std::meta::reflect_object(incoming_desc2);
constexpr auto incoming_desc_ref3 = std::meta::reflect_object(incoming_desc3);
constexpr auto validated_desc_ref1 = std::meta::reflect_object(validated_desc1);
constexpr auto hook_desc_ref1 = std::meta::reflect_object(hook_desc1);

static_assert(zbm::get_cluster_handling_needs<incoming_ref1, ^^ep_t::incoming, ^^device_ctx_t::ep1>() == zbm::kNeedsCmdHandler);
static_assert(zbm::get_cluster_handling_needs<incoming_ref2, ^^ep_t::incoming, ^^device_ctx_t::ep2>() == 0);
static_assert(zbm::get_cluster_handling_needs<incoming_ref3, ^^ep3_t::incoming, ^^device_ctx_t::ep3>() == zbm::kNeedsCmdHandler);
static_assert(zbm::get_cluster_handling_needs<validated_ref1, ^^ep_t::validated, ^^device_ctx_t::ep1>() == zbm::kNeedsValueChecker);
static_assert(zbm::get_cluster_handling_needs<validated_ref2, ^^ep_t::validated, ^^device_ctx_t::ep2>() == zbm::kNeedsValueChecker);
static_assert(zbm::get_cluster_handling_needs<hook_ref1, ^^ep_t::hook, ^^device_ctx_t::ep1>() == zbm::kNeedsWriteHook);
static_assert(zbm::get_cluster_handling_needs<hook_ref2, ^^ep_t::hook, ^^device_ctx_t::ep2>() == zbm::kNeedsWriteHook);

static_assert(zbm::cluster_needs_init<incoming_desc_ref1, ^^device_ctx_t::ep1>());
static_assert(!zbm::cluster_needs_init<incoming_desc_ref2, ^^device_ctx_t::ep2>());
static_assert(zbm::cluster_needs_init<incoming_desc_ref3, ^^device_ctx_t::ep3>());
static_assert(zbm::cluster_needs_init<validated_desc_ref1, ^^device_ctx_t::ep1>());
static_assert(zbm::cluster_needs_init<hook_desc_ref1, ^^device_ctx_t::ep1>());

consteval zbm::cluster_global_info_t find_global(zb_uint16_t id)
{
    for (auto const &entry : device_t::global_info_list)
        if (entry.id == id)
            return entry;
    return {.id = 0, .role = zbm::role_t::Invalid, .addHandlerDepth = 0};
}

static_assert(device_t::global_info_list.size() == 3);
static_assert(find_global(0xfc80).id == 0xfc80 && find_global(0xfc80).addHandlerDepth == 1);
static_assert(find_global(0xfc81).id == 0xfc81 && find_global(0xfc81).addHandlerDepth == 1);
static_assert(find_global(0xfc82).id == 0xfc82 && find_global(0xfc82).addHandlerDepth == 1);
