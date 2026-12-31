#ifndef ZBM_ZCL_POLL_CTRL_TYPES_HPP_
#define ZBM_ZCL_POLL_CTRL_TYPES_HPP_

#include "../zbm.hpp"

namespace zbm
{
    namespace zcl
    {
        struct poll_ctrl_cfg_t
        {
            zb_callback_t callback_on_check_in{};
            bool sleepy_end_device{};
            zb_time_t long_poll_at_start = 2 * 1000;//2s
            zb_time_t start_awake_time = 30 * 1000;//30s to configure/communicate
        };

        template<poll_ctrl_cfg_t cfg, is_ep_front EpCtxT>
        void configure_poll_control(EpCtxT &ep_ctx, bool auto_config = false);
    }
}
#endif
