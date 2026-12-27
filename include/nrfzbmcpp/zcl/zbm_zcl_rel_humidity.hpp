#ifndef ZBM_ZCL_REL_HUMIDITY_HPP_
#define ZBM_ZCL_REL_HUMIDITY_HPP_

#include "../zbm.hpp"
#include "zbm_zcl_measuring_cluster_template.hpp"

namespace zbm
{
    namespace zcl
    {
        static constexpr uint16_t kZB_ZCL_CLUSTER_ID_REL_HUMIDITY = 0x0405;

        using rel_humid_basic_t = measure_tpl_basic_unsigned_t<kZB_ZCL_CLUSTER_ID_REL_HUMIDITY, ZB_ZCL_WATER_CONTENT_MEASUREMENT_CLUSTER_REVISION_DEFAULT>;
        using rel_humid_t       = measure_tpl_unsigned_t<kZB_ZCL_CLUSTER_ID_REL_HUMIDITY, ZB_ZCL_WATER_CONTENT_MEASUREMENT_CLUSTER_REVISION_DEFAULT>;
        using rel_humid_ext_t   = measure_tpl_ext_unsigned_t<kZB_ZCL_CLUSTER_ID_REL_HUMIDITY, ZB_ZCL_WATER_CONTENT_MEASUREMENT_CLUSTER_REVISION_DEFAULT>;

        inline uint16_t FromRelH(float v) { return uint16_t(v * 100); }
        inline float ToRelH(uint16_t v) { return float(v) / 100.f; }
    }
}
#endif
