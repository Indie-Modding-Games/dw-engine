#pragma once

#include <memory>

#include "addons/UiAddons.hpp"
#include "document/RmlRuntime.hpp"
#include "document/SkinSwitch.hpp"
#include "document/TextKeys.hpp"
#include "document/UiSettings.hpp"
#include "input/MenuNavigation.hpp"
#include "input/PointerInput.hpp"
#include "markers/MarkerLayer.hpp"
#include "split_layout/split_layout.hpp"

namespace dwe::ui {

// Layout passes the documents get every frame: the DS format's halves and the texts that break
// only between words (the minimap's name).
struct DocumentLayout {
  SplitLayout split;
  WholeWords wholeWords;
};

// Everything a Ui is made of (Ui::Impl). There may be one at a time, because RmlUi's interfaces and
// factory are global. Documents hold Lua references, and Lua holds pointers into RmlUi: on the way
// out the documents go first, then Lua, then RmlUi.
struct UiCore {
  UiCore(const UiDesc& uiDesc, std::unique_ptr<script::ScriptVm> scripts);
  ~UiCore();
  UiCore(const UiCore&) = delete;
  UiCore& operator=(const UiCore&) = delete;
  UiCore(UiCore&&) = delete;
  UiCore& operator=(UiCore&&) = delete;

  UiDesc desc;
  RmlRuntime rml;
  UiTexts texts;
  SkinState look;
  Documents documents;
  CommandQueue queue;
  UiSettings settings;
  UiAddons addons;
  MenuNavigation menu;
  PointerInput pointer;
  MinimapDecorator minimap;
  MarkerLayer markers;
  DocumentLayout layout;
};

struct Ui::Impl final : UiCore {
  using UiCore::UiCore;
};

// Starts RmlUi with the UI's interfaces, decorators, fonts, Lua API and texts, and the context the
// documents live in, at the window's size, in the default skin. The scripting goes in first.
[[nodiscard]] core::Result<void> startUi(UiCore& ui);
// The window's size in pixels: the context's dimensions and its pixels per dp.
void applySize(UiCore& ui, int width, int height);
// Shows a screen's document; a modal one takes the navigation.
void showScreen(UiCore& ui, std::string_view screen, bool modal, const UiArguments& arguments);

} // namespace dwe::ui
