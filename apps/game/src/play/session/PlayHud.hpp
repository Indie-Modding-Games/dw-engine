#pragma once

#include <ShopJobBar.hpp>
#include <ShopJobRulesPanel.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

#include "MinimapMarks.hpp"
#include "chart_requirements.hpp"
#include "danger_alert.hpp"
#include "field_hud.hpp"
#include "minimap_enemies.hpp"
#include "minimap_setting.hpp"
#include "partner/PartnerMenuController.hpp"
#include "partner/menu/PartnerMenu.hpp"

namespace dwe::app {

struct PlayCore;
struct PlayScenes;

// What the field shows over itself: the partner's menu, the HUD, the minimap and the recruit bar.
struct PlayHud {
  // The partner's menu calls guardFactsChanged when what the script warps' guards read changed,
  // and `gesture` to play a praise or a scold (PraiseScoldCall::play).
  PlayHud(PlayCore& core, PlayScenes& scenes, std::function<void()> guardFactsChanged,
          std::function<bool(bool)> gesture);

  PartnerMenu partnerMenu;
  PartnerMenuController partnerMenuRoutes;
  // The evolution requirements on the pause menu's chart (an engine improvement).
  ChartRequirements chartRequirements;
  FieldHud fieldHud;
  // The enemies on the minimap (an engine improvement, minimap_enemies): whether they show and
  // the fighting sections of the map's script.
  bool minimapEnemiesShown = true;
  std::optional<MinimapEnemyFinder> minimapEnemies;
  // Whether the minimap marks the items on the ground (an engine improvement, minimap_items).
  bool minimapItemsShown = true;
  // The shop job's progress bar (an engine improvement) and what it last published.
  ShopJobBar shopJobBar;
  std::optional<ShopJobBarView> publishedShopJob;
  std::optional<DangerMarks> publishedDanger;
  std::optional<screens::ScreenSettings> publishedFarm;
  // The rules panel's tiers and bonus icon for the HUD bar, read once (they come from the rules).
  std::optional<ShopJobRulesView> shopJobBonus;
  // The improved job's perfect score while its bar shows (publishShopJob).
  std::optional<std::int64_t> shopJobTop;
  // The ways out and the people on the minimap.
  struct {
    std::vector<MinimapDoor> doors;
    MinimapPeople people;
    double sinceLook = 0.0;
    std::vector<ui::MinimapMark> shown;
    std::string exitKey;
  } minimapMarks;
  // The step cells the minimap paints as exits (Field::stepExits when it was last drawn).
  std::vector<std::int32_t> minimapStepExits;
  // What hud.minimap_allowed last said (minimap_setting.hpp: minimapAllowed); nothing before the
  // first frame publishes it.
  std::optional<bool> minimapAllowed;
};

} // namespace dwe::app
