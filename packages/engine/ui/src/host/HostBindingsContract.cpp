#include "host/HostBindings.hpp"

namespace dwe::ui {
namespace {

ContractStore& storeOf(void* user) {
  return hostState(user).contract;
}

int setting(void* user, dwe_ui_key key, dwe_ui_value* out) {
  return storeOf(user).answer(key, *out) ? 1 : 0;
}

int command(void* user, dwe_ui_key key, const dwe_ui_value* value, int fromAddon) {
  return storeOf(user).command(key, value != nullptr ? *value : ui_backend::noValue(),
                               fromAddon != 0)
             ? 1
             : 0;
}

int report(void* user, dwe_ui_key key, const dwe_ui_value* value) {
  return storeOf(user).report(key, value != nullptr ? *value : ui_backend::noValue()) ? 1 : 0;
}

void cue(void* user, std::uint32_t kind) {
  storeOf(user).cue(kind);
}

constexpr dwe_ui_host_contract Table{.size = sizeof(dwe_ui_host_contract),
                                     .setting = setting,
                                     .command = command,
                                     .report = report,
                                     .query = nullptr,
                                     .action = nullptr,
                                     .cue = cue};

} // namespace

const dwe_ui_host_contract& hostContractTable() {
  return Table;
}

} // namespace dwe::ui
