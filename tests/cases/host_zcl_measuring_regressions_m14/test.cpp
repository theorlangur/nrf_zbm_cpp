#include <cstdint>
#include <type_traits>

#include <nrfzbmcpp/zbm.hpp>

// The host reflection stubs contain the common ZBOSS definitions. Supply the
// cluster revision constants used by these standard ZCL cluster aliases.
#ifndef ZB_ZCL_WATER_CONTENT_MEASUREMENT_CLUSTER_REVISION_DEFAULT
#define ZB_ZCL_WATER_CONTENT_MEASUREMENT_CLUSTER_REVISION_DEFAULT ((zb_uint16_t)0x0002u)
#endif
#ifndef ZB_ZCL_TEMP_MEASUREMENT_CLUSTER_REVISION_DEFAULT
#define ZB_ZCL_TEMP_MEASUREMENT_CLUSTER_REVISION_DEFAULT ((zb_uint16_t)0x0003u)
#endif

#include <nrfzbmcpp/zcl/zbm_zcl_co2.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_rel_humidity.hpp>
#include <nrfzbmcpp/zcl/zbm_zcl_temperature.hpp>

using humidity_value_t = decltype(zbm::zcl::rel_humid_basic_t::measured_value);
using humidity_min_t = decltype(zbm::zcl::rel_humid_t::min_measured_value);
using humidity_max_t = decltype(zbm::zcl::rel_humid_t::max_measured_value);
using humidity_tolerance_t = decltype(zbm::zcl::rel_humid_ext_t::tolerance);
using co2_value_t = decltype(zbm::zcl::co2_basic_t::measured_value);
using co2_min_t = decltype(zbm::zcl::co2_t::min_measured_value);
using co2_max_t = decltype(zbm::zcl::co2_t::max_measured_value);
using co2_tolerance_t = decltype(zbm::zcl::co2_ext_t::tolerance);
using temp_value_t = decltype(zbm::zcl::temp_basic_t::measured_value);
using temp_min_t = decltype(zbm::zcl::temp_t::min_measured_value);
using temp_max_t = decltype(zbm::zcl::temp_t::max_measured_value);
using temp_tolerance_t = decltype(zbm::zcl::temp_ext_t::tolerance);

static_assert(std::is_same_v<humidity_value_t, uint16_t>);
static_assert(std::is_same_v<humidity_min_t, uint16_t>);
static_assert(std::is_same_v<humidity_max_t, uint16_t>);
static_assert(std::is_same_v<humidity_tolerance_t, uint16_t>);
static_assert(std::is_same_v<co2_value_t, float>);
static_assert(std::is_same_v<co2_min_t, float>);
static_assert(std::is_same_v<co2_max_t, float>);
static_assert(std::is_same_v<co2_tolerance_t, float>);
static_assert(std::is_same_v<temp_value_t, int16_t>);
static_assert(std::is_same_v<temp_min_t, int16_t>);
static_assert(std::is_same_v<temp_max_t, int16_t>);
static_assert(std::is_same_v<temp_tolerance_t, uint16_t>);

constexpr auto humidity_value_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::rel_humid_basic_t::measured_value);
constexpr auto humidity_tolerance_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::rel_humid_ext_t::tolerance);
constexpr auto co2_value_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::co2_basic_t::measured_value);
constexpr auto co2_tolerance_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::co2_ext_t::tolerance);
constexpr auto temp_value_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::temp_basic_t::measured_value);
constexpr auto temp_tolerance_annotation =
    zbm::get_attribute_annotation(^^zbm::zcl::temp_ext_t::tolerance);

static_assert(humidity_value_annotation.type == zbm::type_t::U16);
static_assert(humidity_tolerance_annotation.type == zbm::type_t::U16);
static_assert(co2_value_annotation.type == zbm::type_t::Float);
static_assert(co2_tolerance_annotation.type == zbm::type_t::Float);
static_assert(temp_value_annotation.type == zbm::type_t::S16);
static_assert(temp_tolerance_annotation.type == zbm::type_t::U16);

int main()
{
    return 0;
}
