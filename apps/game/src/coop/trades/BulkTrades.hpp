#pragma once

#include <filesystem>
#include <optional>

namespace dwe::session {
struct GameSystems;
}

namespace dwe::ui {
class Ui;
}

namespace dwe::app {

class MeritShopScreen;
class TradeScreen;
struct UserSettings;

// Whether trades and card packs go by the bundle: the trade screen, the card shop and the merit
// exchange follow the player's setting, which the options page shows and changes.
class BulkTrades {
public:
  struct Deps {
    TradeScreen& trades;
    MeritShopScreen& merits;
    session::GameSystems& systems;
    ui::Ui& ui;
    UserSettings& settings;
    const std::optional<std::filesystem::path>& settingsFile;
  };

  explicit BulkTrades(const Deps& deps) : deps_{deps} {}

  // Applies the saved setting, on by default.
  void start();
  // The player turns it on or off from the options; the setting is saved.
  void change(bool enabled);

private:
  void apply(bool enabled);

  Deps deps_;
};

} // namespace dwe::app
