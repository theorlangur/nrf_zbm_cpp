#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

static void pre_init_init() {}

struct validator_handler_t;
struct [[=zbm::cluster_a{
    .id = 0xfc90,
    .pre_init = &pre_init_init,
    .handler = ^^validator_handler_t
}]] conflict_cluster_t
{
    [[=zbm::attribute_a{.id = 1, .a = zbm::access_t::RW}]]
    zb_uint8_t value{};
};
struct validator_handler_t
{
    conflict_cluster_t &cluster;
    static zb_ret_t validate_value(zb_uint8_t *) { return RET_OK; }
};

struct ep_t
{
    conflict_cluster_t cluster;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx{};
constexpr auto ep_info_list = std::define_static_array(zbm::extract_ep_from_device(^^dev_ctx));
constexpr auto global_info = zbm::get_global_cluster_info_as_array<^^dev_ctx, 0>(ep_info_list);
constexpr auto ep_ref = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1);
using ep_storage_t = zbm::ep_create_t<^^device_ctx_t::ep1, ep_ref, global_info>;

void probe()
{
    (void)ep_storage_t::value;
}
