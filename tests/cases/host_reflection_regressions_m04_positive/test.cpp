#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

static void pre_init_only_init() {}
static void pre_init_out_init() {}

struct [[=zbm::cluster_a{.id = 0xfc90, .pre_init = &pre_init_only_init}]] pre_init_only_cluster_t
{
};

struct pre_init_out_base_t
{
    [[=zbm::cmd_out_a{0x20}]]
    zbm::cmd_out_t<void()> outgoing;
};

struct [[=zbm::cluster_a{
    .id = 0xfc91,
    .role = zbm::role_t::Client,
    .pre_init = &pre_init_out_init
}]] pre_init_out_cluster_t : pre_init_out_base_t
{
};

struct ep_t
{
    pre_init_only_cluster_t pre_init_only;
    pre_init_out_cluster_t pre_init_out;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr auto pre_init_only_ref = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.pre_init_only);
constexpr auto pre_init_out_ref = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.pre_init_out);

static_assert(zbm::get_cluster_handling_needs<pre_init_only_ref, ^^ep_t::pre_init_only, ^^device_ctx_t::ep1>() == 0);
static_assert(zbm::get_cluster_handling_needs<pre_init_out_ref, ^^ep_t::pre_init_out, ^^device_ctx_t::ep1>() == 0);
static_assert(!device_t::pre_init_custom_handling_conflict);
static_assert(device_t::global_info_list.empty());
