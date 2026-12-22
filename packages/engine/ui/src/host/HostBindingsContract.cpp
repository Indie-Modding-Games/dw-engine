#include <algorithm>
#include <span>
#include <tuple>

#include "host/HostBindings.hpp"

namespace dwe::ui {
namespace {

ContractKind kindOfKey(const HostState& state, const dwe_ui_key& key) {
  return kindOf(state.contract.store.keys().table(), key.entry);
}

// A value a backend sent, as the text or the number the game reads.
UiValue plainOf(HostState& state, const dwe_ui_key& key, const dwe_ui_value* value) {
  return value == nullptr ? UiValue{}
                          : state.contract.crossing.types().plain(kindOfKey(state, key), *value);
}

int setting(void* user, dwe_ui_key key, dwe_ui_value* out) {
  HostState& state = hostState(user);
  if (!state.contract.store.answer(key, *out)) {
    return 0;
  }
  *out = state.contract.crossing.value(kindOfKey(state, key), *out);
  return 1;
}

int command(void* user, dwe_ui_key key, const dwe_ui_value* value, int fromAddon) {
  HostState& state = hostState(user);
  const UiValue sent = plainOf(state, key, value);
  return state.contract.store.command(key, cValueOf(sent), fromAddon != 0) ? 1 : 0;
}

int report(void* user, dwe_ui_key key, const dwe_ui_value* value) {
  HostState& state = hostState(user);
  const UiValue sent = plainOf(state, key, value);
  return state.contract.store.report(key, cValueOf(sent)) ? 1 : 0;
}

void cue(void* user, std::uint32_t kind) {
  std::ignore = hostState(user).contract.store.outbox().cue(kind);
}

std::span<const dwe_ui_value> argumentsOf(const dwe_ui_value* args, std::uint32_t count) {
  return args == nullptr ? std::span<const dwe_ui_value>{} : std::span{args, count};
}

int query(void* user, dwe_ui_key key, const dwe_ui_value* args, std::uint32_t count,
          dwe_ui_field* rows, std::uint32_t room, std::uint32_t* needed) {
  HostState& state = hostState(user);
  const auto answered = state.contract.answers.query(
      {state.contract.store, state.contract.crossing}, key, argumentsOf(args, count));
  if (!answered) {
    return hostFailed(state, answered.error());
  }
  if (needed != nullptr) {
    *needed = static_cast<std::uint32_t>(answered->size());
  }
  if (rows != nullptr) {
    std::ranges::copy(answered->first(std::min<std::size_t>(room, answered->size())), rows);
  }
  return 1;
}

int action(void* user, dwe_ui_key key, const dwe_ui_value* args, std::uint32_t count,
           dwe_ui_value* reason) {
  HostState& state = hostState(user);
  const auto refused = state.contract.answers.action(
      {state.contract.store, state.contract.crossing}, key, argumentsOf(args, count));
  if (reason != nullptr) {
    *reason = refused && *refused ? ui_backend::textValue(**refused) : ui_backend::noValue();
  }
  if (!refused) {
    return hostFailed(state, refused.error());
  }
  return *refused ? 0 : 1;
}

std::uint32_t idOf(void* user, std::uint32_t kind, const char* text, std::uint32_t length) {
  return hostState(user).contract.crossing.types().id(kind, hostView(text, length)).value_or(0);
}

const char* idText(void* user, std::uint32_t kind, std::uint32_t id, std::uint32_t* length) {
  const std::optional<std::string_view> text =
      hostState(user).contract.crossing.types().text(kind, id);
  return text ? hostLent(*text, length) : nullptr;
}

constexpr dwe_ui_host_contract Table{.size = sizeof(dwe_ui_host_contract),
                                     .setting = setting,
                                     .command = command,
                                     .report = report,
                                     .query = query,
                                     .action = action,
                                     .cue = cue,
                                     .id_of = idOf,
                                     .id_text = idText};

} // namespace

const dwe_ui_host_contract& hostContractTable() {
  return Table;
}

} // namespace dwe::ui
