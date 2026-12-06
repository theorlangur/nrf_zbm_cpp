#ifndef ZBM_ZCL_SOIL_MOISTURE_HPP_
#define ZBM_ZCL_SOIL_MOISTURE_HPP_

#include "../zbm.hpp"
#include "zbm_zcl_measuring_cluster_template.hpp"

namespace zbm
{
    namespace zcl
    {
        static constexpr uint16_t kZB_ZCL_CLUSTER_ID_SOIL_MOISTURE = 0x0408;

        using soil_moisture_basic_t = measure_tpl_basic_unsigned_t<kZB_ZCL_CLUSTER_ID_SOIL_MOISTURE>;
        using soil_moisture_t       = measure_tpl_unsigned_t<kZB_ZCL_CLUSTER_ID_SOIL_MOISTURE>;
        using soil_moisture_ext_t   = measure_tpl_ext_unsigned_t<kZB_ZCL_CLUSTER_ID_SOIL_MOISTURE>;

        inline uint16_t FromSoilM(float v) { return uint16_t(v * 100); }
        inline float ToSoilM(uint16_t v) { return float(v) / 100.f; }
    }
}
#endif
