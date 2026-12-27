#include <meta>

#include <nrfzbmcpp/tools/zbm_refl_helpers.hpp>
#include <nrfzbmcpp/impl/zbm_device.hpp>

struct [[=zbm::cluster_a{.id = 0xfc80}]] none_cluster_t
{
};

struct [[=zbm::cluster_a{.id = 0xfc81}]] incoming_cluster_t
{
    [[=zbm::cmd_in_a{0x10}]]
    zbm::cmd_handling_result_t (*first)() = {};
    [[=zbm::cmd_in_a{0x11}]]
    zbm::cmd_handling_result_t (*second)() = {};
};

struct [[=zbm::cluster_a{.id = 0xfc82, .role = zbm::role_t::Client}]] outgoing_cluster_t
{
    [[=zbm::cmd_out_a{0x20}]]
    zbm::cmd_out_t<void()> first;
    [[=zbm::cmd_out_a{0x21}]]
    zbm::cmd_out_t<void()> second;
};

struct [[=zbm::cluster_a{.id = 0xfc83, .role = zbm::role_t::Client}]] both_cluster_t
{
    [[=zbm::cmd_in_a{0x30}]]
    zbm::cmd_handling_result_t (*incoming)() = {};
    [[=zbm::cmd_out_a{0x31}]]
    zbm::cmd_out_t<void()> first;
    [[=zbm::cmd_out_a{0x32}]]
    zbm::cmd_out_t<void()> second;
};

using none_info_t = zbm::cluster_cmd_info_t<none_cluster_t>;
using incoming_info_t = zbm::cluster_cmd_info_t<incoming_cluster_t>;
using outgoing_info_t = zbm::cluster_cmd_info_t<outgoing_cluster_t>;
using both_info_t = zbm::cluster_cmd_info_t<both_cluster_t>;

static_assert(none_info_t::N_cmd_in == 0 && none_info_t::N_cmd_out == 0 && !none_info_t::materialize);
static_assert(incoming_info_t::N_cmd_in == 2 && incoming_info_t::N_cmd_out == 0 && incoming_info_t::materialize);
static_assert(outgoing_info_t::N_cmd_in == 0 && outgoing_info_t::N_cmd_out == 2 && outgoing_info_t::materialize);
static_assert(both_info_t::N_cmd_in == 1 && both_info_t::N_cmd_out == 2 && both_info_t::materialize);

constexpr none_info_t none_info{};
constexpr incoming_info_t incoming_info{};
constexpr outgoing_info_t outgoing_info{};
constexpr both_info_t both_info{};

static_assert(incoming_info.cmd_info.cmd_list.received_cnt == 2 && incoming_info.cmd_info.cmd_list.generated_cnt == 0);
static_assert(incoming_info.cmd_info.cmd_list.received[0] == 0x10 && incoming_info.cmd_info.cmd_list.received[1] == 0x11);
static_assert(outgoing_info.cmd_info.cmd_list.received_cnt == 0 && outgoing_info.cmd_info.cmd_list.generated_cnt == 2);
static_assert(outgoing_info.cmd_info.cmd_list.generated[0] == 0x20 && outgoing_info.cmd_info.cmd_list.generated[1] == 0x21);
static_assert(both_info.cmd_info.cmd_list.received_cnt == 1 && both_info.cmd_info.cmd_list.generated_cnt == 2);
static_assert(both_info.cmd_info.cmd_list.received[0] == 0x30);
static_assert(both_info.cmd_info.cmd_list.generated[0] == 0x31 && both_info.cmd_info.cmd_list.generated[1] == 0x32);

struct ep_t
{
    outgoing_cluster_t outgoing;
};

struct device_ctx_t
{
    [[=zbm::ep_a{.ep = 1, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep1;
    [[=zbm::ep_a{.ep = 2, .dev_id = 0xeaad, .dev_ver = 1}]]
    ep_t ep2;
};

static constinit device_ctx_t dev_ctx{};
using device_t = zbm::device_full_t<^^dev_ctx>;
constinit static device_t device{};

constexpr auto outgoing_ref1 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep1.outgoing);
constexpr auto outgoing_ref2 = std::meta::reflect_object(dev_ctx.device_ctx_t::ep2.outgoing);
static_assert(zbm::get_cluster_handling_needs<outgoing_ref1, ^^ep_t::outgoing, ^^device_ctx_t::ep1>() == zbm::kNeedsCmdHandler);
static_assert(zbm::get_cluster_handling_needs<outgoing_ref2, ^^ep_t::outgoing, ^^device_ctx_t::ep2>() == zbm::kNeedsCmdHandler);
static_assert(device_t::global_info_list.size() == 1);
static_assert(device_t::global_info_list[0].id == 0xfc82);
static_assert(device_t::global_info_list[0].role == zbm::role_t::Client);
static_assert(device_t::global_info_list[0].addHandlerDepth == 1);

int main()
{
    auto &ep1 = device.ep<1>();
    auto &ep2 = device.ep<2>();
    if (ep1.ep_data.clusters_descriptions[0].cluster_init == nullptr ||
        ep2.ep_data.clusters_descriptions[0].cluster_init == nullptr)
        return 1;
    return outgoing_info.cmd_info.cmd_list.generated_cnt == 2 ? 0 : 1;
}
