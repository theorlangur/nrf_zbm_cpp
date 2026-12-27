#include <cstdint>
#include <expected>
#include <meta>
#include <optional>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

struct [[=zbm::cluster_a{.id = 0x0402, .rev = 3}]] temp_base_t
{
    [[=zbm::attribute_a{.id = 0, .type = zbm::type_t::S16}]]
    std::int16_t measured_value{};
};

struct temp_t : temp_base_t
{
    [[=zbm::attribute_a{.id = 1, .type = zbm::type_t::S16}]]
    std::int16_t min_measured_value{};
};

struct [[=zbm::cluster_a{.id = 0x0402, .rev = 3, .role = zbm::role_t::Client}]] temp_client_t : temp_t
{
};

struct [[=zbm::cluster_a{.id = 0x0006}]] other_cluster_t
{
    [[=zbm::attribute_a{.id = 0, .type = zbm::type_t::Bool}]]
    bool on_off{};
};

struct ep_t
{
    temp_t temp_server;
    temp_client_t temp_client;
    other_cluster_t other;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1, .read_attribute_support = 1}]]
    ep_t ep1;
};

static constinit device_ctx_t dev_ctx = zbm::const_init_device<device_ctx_t{.ep1 = {}}>{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr auto measured = ^^temp_base_t::measured_value;
constexpr auto minimum = ^^temp_t::min_measured_value;

void probe()
{
    device.ep<1>().read<{}, measured, minimum>(
        zbm::to_short(0, 1),
        [](std::expected<void, zb_ret_t>, std::optional<std::int16_t> const&,
            std::optional<std::int16_t> const&) {}
    );
}
