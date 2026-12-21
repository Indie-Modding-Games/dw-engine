#pragma once

#include <UiHostServices.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::ui {

// The static tables HostBindings*.cpp fill with calls into a HostState, and the helpers they
// share.
[[nodiscard]] const HostLogTable& hostLogTable();
[[nodiscard]] const HostFilesTable& hostFilesTable();
[[nodiscard]] const HostTextTable& hostTextTable();
[[nodiscard]] const HostInputTable& hostInputTable();
[[nodiscard]] const HostGfxTable& hostGfxTable();
// The game's side of the contract, over the state's ContractStore.
[[nodiscard]] const HostContractTable& hostContractTable();

// The state behind a call's user.
inline HostState& hostState(void* user) {
  return *static_cast<HostState*>(user);
}

// A (pointer, length) string of a call.
inline std::string_view hostView(const char* data, std::uint32_t length) {
  return data == nullptr ? std::string_view{} : std::string_view{data, length};
}

inline std::uint32_t hostLength(std::string_view text) {
  return static_cast<std::uint32_t>(text.size());
}

// Keeps an error as the state's last one; 0, what a failed call returns.
int hostFailed(HostState& state, const Error& error);
// Writes a text into the caller's buffer when it fits; the bytes it takes either way.
std::uint32_t hostWritten(std::string_view text, char* out, std::uint32_t capacity);
// A text the host lends, with its length.
const char* hostLent(std::string_view text, std::uint32_t* length);

} // namespace dwe::ui
