#include <meta>

#include <nrfzbmcpp/zbm.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_on_off.hpp>

struct [[=zbm::cluster_a{.id = 0xfc80}]] generic_cluster_t
{
};

static constinit generic_cluster_t generic_object{};
constexpr auto generic_cluster_ref = std::meta::reflect_object(generic_object);
using generic_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(generic_cluster_ref),
    std::meta::reflect_constant(^^generic_cluster_t)
}):];

static constinit zbm::zcl::on_off_server_t standard_object{};
constexpr auto standard_cluster_ref = std::meta::reflect_object(standard_object);
using standard_desc_t = typename [:std::meta::substitute(^^zbm::cluster_t, {
    std::meta::reflect_constant(standard_cluster_ref),
    std::meta::reflect_constant(^^zbm::zcl::on_off_server_t)
}):];

constexpr generic_desc_t generic_desc{};
constexpr standard_desc_t standard_desc{};

static_assert(generic_desc_t::g_ClusterA.rev == ZB_ZCL_CLUSTER_REVISION_DEFAULT);
static_assert(generic_desc.attributes[0].id == ZB_ZCL_ATTR_GLOBAL_CLUSTER_REVISION_ID);
static_assert(generic_desc.attributes[0].type == ZB_ZCL_ATTR_TYPE_U16);
static_assert(generic_desc.attributes[0].type == static_cast<zb_uint8_t>(zbm::type_t::U16));
static_assert(generic_desc.rev == 1);

static_assert(*zbm::get_cluster_annotation(^^zbm::zcl::on_off_server_t) ==
    zbm::cluster_a{.id = ZB_ZCL_CLUSTER_ID_ON_OFF, .rev = ZB_ZCL_ON_OFF_CLUSTER_REVISION_DEFAULT});
static_assert(standard_desc_t::g_ClusterA.rev == ZB_ZCL_ON_OFF_CLUSTER_REVISION_DEFAULT);
static_assert(standard_desc.attributes[0].id == ZB_ZCL_ATTR_GLOBAL_CLUSTER_REVISION_ID);
static_assert(standard_desc.attributes[0].type == ZB_ZCL_ATTR_TYPE_U16);
static_assert(standard_desc.rev == ZB_ZCL_ON_OFF_CLUSTER_REVISION_DEFAULT);

int main()
{
    if (generic_desc.attributes[0].data_p != &generic_desc.rev ||
        standard_desc.attributes[0].data_p != &standard_desc.rev)
        return 1;
    return generic_desc.rev == 1 && standard_desc.rev == ZB_ZCL_ON_OFF_CLUSTER_REVISION_DEFAULT ? 0 : 1;
}
