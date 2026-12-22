#pragma once

#include <UiContractEntry.hpp>

#include <span>
#include <string_view>

namespace dwe::contract {

// What the game offers the UI's documents and takes from them, screen by screen: the engine's own
// Lua API (ui::nativeUiContract) and then the game's entries of
// packages/content/packs/ui/contract.yaml, generated at build time with their CommandId
// (CommandId.hpp). apps/docs/modding/ui-api.md is generated from it and checked by a test.
[[nodiscard]] std::span<const ui::UiContractEntry> gameUiContract();

// The screens the game shows that have no entries of their own (`screens:` of contract.yaml).
[[nodiscard]] std::span<const ui::UiContractScreen> gameUiScreens();

// Whether an entry of a kind on any screen or namespace declares the name.
[[nodiscard]] bool declaresName(ui::UiContractKind kind, std::string_view name);

} // namespace dwe::contract
