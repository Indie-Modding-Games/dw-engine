#pragma once

#include <dwe/game/modes/mode_catalog.hpp>

#include <optional>

#include "core/settings/UserConfig.hpp"
#include "dev_menu_screen.hpp"
#include "dev_tools.hpp"
#include "title_screen.hpp"

namespace dwe::app {

class Autotest;
class CoopLink;
class GameStarts;

// The title screen and what starts from it: its menus, the hidden developer menu over it, and the
// save a game loads behind the save indicator.
class TitleFlow {
public:
  struct Deps {
    const assets::VirtualFileSystem& files;
    const Options& options;
    UserConfig& config;
    ui::Ui& ui;
    const game::modes::ModeCatalog& modes;
    const Autotest* autotest;
  };

  explicit TitleFlow(const Deps& deps);

  [[nodiscard]] TitleScreen& screen() { return title_; }
  [[nodiscard]] DevMenuScreen& devMenu() { return devMenu_; }
  [[nodiscard]] DeveloperMenuChord& devMenuChord() { return devMenuChord_; }
  [[nodiscard]] bool loading() const { return loadAfterIndicator_.has_value(); }
  // The skin picker's and the save dialog's commands over the title, with no game: false when it
  // is none of theirs.
  bool handle(const ui::UiCommand& command, CoopLink& coop, GameStarts& starts,
              bool saveFigureLoaded);
  // After a title command: the game it chose starts, a save behind the save indicator.
  void startChosen(CoopLink& coop, GameStarts& starts, bool saveFigureLoaded);
  // A save loads once the save indicator had time to show (0.3 s).
  void tickLoad(double frameSeconds, GameStarts& starts);

private:
  void showLoading(const PlayStart& start, bool hostsCoop, bool saveFigureLoaded);

  Deps deps_;
  TitleScreen title_;
  // The hidden developer menu over the title (Ctrl+Shift+F9): its settings page only.
  DevMenuScreen devMenu_;
  DeveloperMenuChord devMenuChord_;
  std::optional<PlayStart> loadAfterIndicator_;
  double loadingSeconds_ = 0.0;
};

} // namespace dwe::app
