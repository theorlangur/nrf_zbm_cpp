#include <meta>

#include <nrfzbmcpp/zcl/zbm_zcl_on_off.hpp>

struct duplicate_derived_ep_t
{
    zbm::zcl::on_off_server_t base;
    zbm::zcl::on_off_server_ext_t derived;
};

struct different_roles_ep_t
{
    zbm::zcl::on_off_server_t server;
    zbm::zcl::on_off_client_t client;
};

static_assert(zbm::verify_clusters_in_ep(^^duplicate_derived_ep_t) != std::meta::info{});
static_assert(zbm::verify_clusters_in_ep(^^different_roles_ep_t) == std::meta::info{});

constexpr auto role_clusters = std::define_static_array(zbm::extract_clusters_from_ep(^^different_roles_ep_t));
static_assert(role_clusters.size() == 2);
static_assert(role_clusters[0].annotation.id == ZB_ZCL_CLUSTER_ID_ON_OFF);
static_assert(role_clusters[0].annotation.role == zbm::role_t::Server);
static_assert(role_clusters[1].annotation.id == ZB_ZCL_CLUSTER_ID_ON_OFF);
static_assert(role_clusters[1].annotation.role == zbm::role_t::Client);
