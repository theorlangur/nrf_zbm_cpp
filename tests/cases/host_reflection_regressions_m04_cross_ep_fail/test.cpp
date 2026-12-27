#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

static void pre_init_init() {}

struct [[=zbm::cluster_a{.id = 0xfc90, .pre_init = &pre_init_init}]] pre_init_cluster_t
{
};

struct [[=zbm::cluster_a{.id = 0xfc90}]] custom_cluster_t
{
    [[=zbm::cmd_in_a{0x10}]]
    zbm::cmd_handling_result_t (*on_command)() = {};
};

struct ep1_t
{
    pre_init_cluster_t cluster;
};
struct ep2_t
{
    custom_cluster_t cluster;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep1_t ep1;
    [[=zbm::ep_a{.ep = 2, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep2_t ep2;
};

static constinit device_ctx_t dev_ctx{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};
