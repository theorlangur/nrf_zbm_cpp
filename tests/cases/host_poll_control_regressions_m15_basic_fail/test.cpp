#include <nrfzbmcpp/zcl/zbm_zcl_poll_ctrl.hpp>

struct ep_t
{
    zbm::zcl::poll_ctrl_basic_t poll_ctrl;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xEAAD, .dev_ver = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr zbm::zcl::poll_ctrl_cfg_t cfg{};

void probe()
{
    zbm::zcl::configure_poll_control<cfg>(device.ep<1>());
}
