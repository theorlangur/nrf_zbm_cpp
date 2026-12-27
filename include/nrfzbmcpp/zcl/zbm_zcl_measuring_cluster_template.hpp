#ifndef ZBM_ZCL_MEASURING_CLUSTER_TEMPLATE_HPP_
#define ZBM_ZCL_MEASURING_CLUSTER_TEMPLATE_HPP_

#include "../zbm.hpp"

namespace zbm
{
    namespace zcl
    {
        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct 
            [[=cluster_a{.id = ClusterID, .rev = ClusterRev}]]
            measure_tpl_basic_t
        {
            [[=attribute_a{.id = 0, .a = access_t::RP}]]
            zb_int16_t measured_value{};
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_t: measure_tpl_basic_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 1}]]
            int16_t min_measured_value;

            [[=attribute_a{.id = 2}]]
            int16_t max_measured_value;
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_ext_t: measure_tpl_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 3}]]
            int16_t tolerance;
        };

        /**********************************************************************/
        /* Unsigned                                                           */
        /**********************************************************************/
        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct 
            [[=cluster_a{.id = ClusterID, .rev = ClusterRev}]]
            measure_tpl_basic_unsigned_t
        {
            [[=attribute_a{.id = 0, .a = access_t::RP}]]
            uint16_t measured_value{};
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_unsigned_t: measure_tpl_basic_unsigned_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 1}]]
            uint16_t min_measured_value;

            [[=attribute_a{.id = 2}]]
            uint16_t max_measured_value;
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_ext_unsigned_t: measure_tpl_unsigned_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 3}]]
            uint16_t tolerance;
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_ext_for_signed_t: measure_tpl_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 3}]]
            uint16_t tolerance;
        };


        /**********************************************************************/
        /* Float                                                              */
        /**********************************************************************/
        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct
            [[=cluster_a{.id = ClusterID, .rev = ClusterRev}]]
            measure_tpl_basic_float_t
        {
            [[=attribute_a{.id = 0, .a = access_t::RP}]]
            float measured_value{};
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_float_t: measure_tpl_basic_float_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 1}]]
            float min_measured_value;

            [[=attribute_a{.id = 2}]]
            float max_measured_value;
        };

        template<uint16_t ClusterID, uint16_t ClusterRev = 1>
        struct measure_tpl_ext_float_t: measure_tpl_float_t<ClusterID, ClusterRev>
        {
            [[=attribute_a{.id = 3}]]
            float tolerance;
        };
    }
}
#endif
