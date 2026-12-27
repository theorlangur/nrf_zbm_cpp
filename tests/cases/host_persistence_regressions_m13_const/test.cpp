#include <meta>
#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_persist.hpp>

struct device_ctx_t
{
    [[=zbm::persist_a{}]]
    std::uint8_t value{};
};

static constinit const device_ctx_t dev_ctx{};
using persistence_t = zbm::nvram_persistence_t<^^dev_ctx>;

void probe()
{
    std::uint8_t buffer[4]{};
    persistence_t::deserialize<zbm::nvram_dataset_t::App1>(buffer, sizeof(buffer));
}
