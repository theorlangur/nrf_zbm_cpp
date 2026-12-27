#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_annotations.hpp>

struct base_handler_t;
struct [[=zbm::cluster_a{.id = 0xfc80, .handler = ^^base_handler_t}]] base_cluster_t
{
};
struct base_handler_t
{
    base_cluster_t &cluster;
};

struct override_handler_t
{
    base_cluster_t &cluster;
};

struct ep_t
{
    [[=zbm::cluster_overide_a{.handler = ^^override_handler_t}]]
    base_cluster_t cluster;
};

constexpr auto clusters = std::define_static_array(zbm::extract_clusters_from_ep(^^ep_t));
static_assert(clusters.size() == 1);
static_assert(clusters[0].annotation.id == 0xfc80);
static_assert(clusters[0].annotation.handler == ^^override_handler_t);
static_assert(clusters[0].annotation.handler != ^^base_handler_t);
