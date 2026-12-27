#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

struct server_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc80, .handler = ^^server_handler_t}]] server_cluster_t
{
};
struct server_handler_t
{
    server_cluster_t &cluster;
};

struct client_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc80, .role = zbm::role_t::Client, .handler = ^^client_handler_t}]] client_cluster_t
{
};
struct client_handler_t
{
    client_cluster_t &cluster;
};

struct ep_t
{
    server_cluster_t server;
    client_cluster_t client;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

static_assert(zbm::generate_cluster_handler_name("handler_", 0x0020, zbm::role_t::Server) == "handler_0020_s");
static_assert(zbm::generate_cluster_handler_name("handler_", 0x0020, zbm::role_t::Client) == "handler_0020_c");

constexpr auto ep_ref = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1);
using handlers_factory_t = zbm::cluster_handler_factory_t<ep_ref>;
using handlers_t = typename handlers_factory_t::handlers_t;
constexpr auto handler_mems = std::define_static_array(
    std::meta::nonstatic_data_members_of(^^handlers_t, std::meta::access_context::current())
);
static_assert(handler_mems.size() == 2);
static_assert(std::meta::identifier_of(handler_mems[0]) == "handler_fc80_s");
static_assert(std::meta::identifier_of(handler_mems[1]) == "handler_fc80_c");

int main()
{
    auto &server = device.ep<1>().handler<server_cluster_t>();
    auto &client = device.ep<1>().handler<client_cluster_t>();
    auto &server_cluster = dev_ctx.device_ctx_t::ep1.server;
    auto &client_cluster = dev_ctx.device_ctx_t::ep1.client;

    if (static_cast<void *>(&server) == static_cast<void *>(&client))
        return 1;
    return &server.cluster == &server_cluster && &client.cluster == &client_cluster ? 0 : 1;
}
