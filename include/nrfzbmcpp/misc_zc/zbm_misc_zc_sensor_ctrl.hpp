#ifndef ZBM_MISC_ZC_SENSOR_CTRL_HPP_
#define ZBM_MISC_ZC_SENSOR_CTRL_HPP_

#include "../zbm.hpp"

namespace zbm
{
    namespace misc_zc
    {
        static constexpr uint16_t kZB_MISC_ZC_CLUSTER_ID_SENSOR_CTRL = 0xfc85;
        struct 
            [[=cluster_a{.id = kZB_MISC_ZC_CLUSTER_ID_SENSOR_CTRL}]]
            sensor_ctrl_t
        {
            static constexpr uint8_t kCMD_CALIBRATE = 1;

            /**********************************************************************/
            /* Attributes                                                         */
            /**********************************************************************/
            [[=attribute_a{.id = 0, .a = access_t::RW}]] [[=zbm::persist_a{}]]
            uint16_t internal_measurements_interval = 0;//in 1/10 of seconds (e.g. 10 - 1 second, 5 - 0.5 seconds)

            /**********************************************************************/
            /* Commands                                                           */
            /**********************************************************************/
            [[=cmd_in_a{kCMD_CALIBRATE}]]
            cmd_handling_result_t(*calibrate)(uint32_t param) = {};
	};
    }
}
#endif
