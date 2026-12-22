#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <LocalizationCatalog.hpp>
#include <UiContractAnswers.hpp>
#include <UiHostTypes.hpp>
#include <VirtualFileSystem.hpp>

#include <dwe_ui_types.h>

#include <functional>
#include <optional>
#include <span>
#include <string_view>

namespace dwe::ui {

// Draws the UI's geometry. The headless UI (tests, tools) draws nothing; the game passes one built
// on render.
class UiRenderer;

// Whether the Lua, or the inline Lua of a document, that an asset holds may run as the engine. The
// game passes script::checkEngineScript and script::checkEngineDocument.
using EngineCodeRule = core::Result<void> (*)(const assets::VirtualFileSystem& files,
                                              const assets::AssetId& id);

struct EngineCodeRules {
  EngineCodeRule scripts = nullptr;
  EngineCodeRule documents = nullptr;
};

// A screen by the name the game and its documents use, and by its name in the contract.
struct UiScreenAlias {
  std::string_view screen;
  std::string_view contract;
};

// What the app gives the UI: the services the host offers its backend, and the area it covers.
struct UiDesc {
  // Where documents, styles, scripts and fonts are read from, by asset id. Must outlive the UI.
  const assets::VirtualFileSystem* files = nullptr;
  // Draws the UI; nullptr for a UI that only lays out (tests). Must outlive the UI.
  UiRenderer* renderer = nullptr;
  // The player-facing texts in the player's language. Must outlive the UI. When null, the UI reads
  // the packs' English texts itself (tests, tools).
  const localization::Catalog* texts = nullptr;
  // The size of the area the UI covers, in pixels.
  int width = 1280;
  int height = 720;
  // The player's UI scale option, 1 = the default size; see Ui::setScale.
  float scale = 1.0F;
  // Re-reads documents, styles and scripts when their files change (development builds).
  bool hotReload = false;
  // Seconds from a monotonic clock, for animations and transitions; a steady clock when empty.
  std::function<double()> clock;
  // Called whenever the current skin changes (once with the starting skin, then on every
  // Ui::setSkin) with the cursor that skin shows, or nullopt for the system arrow. The app turns
  // the image into a system cursor. When unset, the UI changes no cursor.
  std::function<void(std::optional<UiCursor> cursor)> cursor;
  // Which packs may provide code that runs as the engine. Required.
  EngineCodeRules engineCode;
  // The game's contract (the generated dwe_ui_contract_table), by which a backend of
  // dwe_ui_backend.h names settings, commands and screens; none for a backend that does not use it.
  const dwe_ui_contract* contract = nullptr;
  // The screens the contract gives another name than the game's documents do. Must outlive the UI.
  std::span<const UiScreenAlias> screenAliases{};
  // What answers a contract backend's queries and actions and fires its events
  // (ui_answers::scriptAnswers); none for a UI whose backend asks for none.
  AnswersMaker answers = nullptr;
};

} // namespace dwe::ui
