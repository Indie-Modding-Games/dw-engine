#include "HudTapTargets.hpp"

#include <array>
#include <string_view>

#include "../coop/hud/CoopHud.hpp"
#include "../minimap_setting.hpp"

namespace dwe::app::touch {

namespace {

struct TapTarget {
  std::string_view document;
  std::string_view element;
};

constexpr std::string_view BattleDocument = "battle";

constexpr std::array Targets{
    TapTarget{HudDocument, "menu-button"},     TapTarget{HudDocument, "care-badge"},
    TapTarget{HudDocument, MinimapPanel},      TapTarget{HudDocument, "shop-job-rules"},
    TapTarget{BattleDocument, "command-0"},    TapTarget{BattleDocument, "command-1"},
    TapTarget{BattleDocument, "command-2"},    TapTarget{BattleDocument, "command-3"},
    TapTarget{BattleDocument, "command-4"},    TapTarget{BattleDocument, "command-5"},
    TapTarget{BattleDocument, "command-6"},    TapTarget{BattleDocument, "command-7"},
    TapTarget{BattleDocument, "command-8"},    TapTarget{BattleDocument, "command-9"},
    TapTarget{BattleDocument, "command-10"},   TapTarget{BattleDocument, "command-11"},
    TapTarget{BattleDocument, "command-12"},   TapTarget{BattleDocument, "open-bag"},
    TapTarget{CoopHudDocument, "tag-trade"},   TapTarget{CoopHudDocument, "tag-2-trade"},
    TapTarget{CoopHudDocument, "tag-3-trade"},
};

} // namespace

std::vector<input::touch::ScreenButton> hudTapTargets(const ui::Ui& ui) {
  std::vector<input::touch::ScreenButton> buttons;
  for (const TapTarget& target : Targets) {
    if (!ui.elementShown(target.document, target.element)) {
      continue;
    }
    const auto rect = ui.elementDrawnRect(target.document, target.element);
    if (rect && rect->right > rect->left && rect->bottom > rect->top) {
      buttons.push_back({.low = {rect->left, rect->top}, .high = {rect->right, rect->bottom}});
    }
  }
  return buttons;
}

} // namespace dwe::app::touch
