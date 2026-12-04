#pragma once

#include <ArgumentConversion.hpp>
#include <CommandId.hpp>
#include <LoadReport.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>
#include <dwe/content/user_ui_addons.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>

#include <cstddef>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The UI addons (apps/docs/modding/ui-addons.md): the whole UIs under ui/addons that the player
// picks in Opciones -> Interfaz, over the game's own (ui/addon.yaml).
//
// The settings the documents read: the UI on (ui_addon, "default" for the game's own), the ones
// offered (ui_addons, ids separated by spaces, the game's own first), each one's name
// (ui_addon.name.<id>), whether the run is in safe mode (ui_addon.safe: the game's own UI only) and
// why the last pick could not go on, in the player's language (ui_addon.problem, empty when it
// could; the log has the details). The ui_addon command picks one; ui_addon_reload reads the one
// on again from its files.
inline constexpr std::string_view UiAddonSetting =
    contract::optionName(contract::OptionId::UiAddon);
inline constexpr std::string_view UiAddonsSetting = "ui_addons";
inline constexpr std::string_view UiAddonNamePrefix = "ui_addon.name.";
inline constexpr std::string_view UiAddonSafeSetting = "ui_addon.safe";
inline constexpr std::string_view UiAddonProblemSetting = "ui_addon.problem";
inline constexpr std::string_view UiAddonReloadCommand =
    contract::commandName(contract::CommandId::UiAddonReload);
// The plugins (type plugin): documents over whichever UI is on, all on or all off (ui_plugins, on
// unless turned off), and how many the packs offer (ui_plugins.count).
inline constexpr std::string_view UiPluginsSetting =
    contract::optionName(contract::OptionId::UiPlugins);
inline constexpr std::string_view UiPluginsCountSetting = "ui_plugins.count";
// The notice that the game's own UI came back, and why; it hides by itself.
inline constexpr std::string_view UiNoticeDocument = "ui_notice";
inline constexpr double UiNoticeSeconds = 8.0;
inline constexpr std::string_view MissingUiAddonKey = "ui_notice.reason.missing";
inline constexpr std::string_view UnreadableUiAddonKey = "ui_notice.reason.unreadable";
inline constexpr std::string_view BrokenUiAddonKey = "ui_notice.reason.broken";
inline constexpr std::string_view BrokenUiPluginKey = "ui_notice.reason.plugin";
inline constexpr std::string_view FailingUiAddonKey = "ui_notice.reason.failing";
// How many of an addon's script calls may fail while it runs before the game's own UI comes back.
inline constexpr std::size_t UiAddonFailuresBeforeFallback = 3;

// The UI the run starts with: the game's own in safe mode (--safe-ui, or Shift held at start) or
// when nothing was picked; else the saved pick, which may no longer be offered (use() then says
// so).
[[nodiscard]] std::string startUiAddon(bool safe, const std::optional<std::string>& saved);

// The battle's windows for commands, as the battle publishes them (battle.active, battle.phase,
// battle.bag.open): the fight takes the strip's commands, the finisher's charge and the bag's
// opening; the bag open over it takes its closing; the end box takes its count and its close.
struct BattleWindows {
  bool fight = false;
  bool bag = false;
  bool end = false;
};

[[nodiscard]] BattleWindows battleWindowsOf(const ui::Ui& ui);

// Whether the game takes a command from an addon's documents: the commands and options its UI
// contract declares (apps/docs/modding/ui-api.md), no more, and a battle's commands only in their
// window, as the game's own battle screen sends them.
[[nodiscard]] bool addonMaySend(std::string_view command, BattleWindows battle = {});

// The packs' addons (ui::findUiAddons) and, as addons that do not read, the player's .zip archives
// that give none for a reason of their own; the ones another addon of their id shadows are left
// out (content::GameContent logs them).
[[nodiscard]] std::vector<ui::FoundUiAddon>
withLeftOutArchives(std::vector<ui::FoundUiAddon> found,
                    std::span<const content::LeftOutUiAddonArchive> archives);

// The player's UI addon while the game runs: offered, put on, saved, and the game's own UI back
// with a notice when one cannot go on.
class UiAddonChanger {
public:
  static constexpr std::string_view Name = "ui_addons";
  // The ui_addon option with a text (changeUi) and the ui_plugins option with a boolean
  // (changePlugins); a value of another kind is invalid.
  static constexpr auto routes() {
    using contract::OptionId;
    using routing::as;
    using routing::ValueOf;
    return routing::commands(
        routing::on<OptionId::UiAddon>(&UiAddonChanger::changeUi, as<ValueOf<std::string>>),
        routing::on<OptionId::UiPlugins>(&UiAddonChanger::changePlugins, as<ValueOf<bool>>));
  }

  // found: the packs' addons (withLeftOutArchives); the ones that do not read are logged and not
  // offered, and picking one says why. settingsFile is where the pick is saved; nothing for runs
  // that must not touch the user's settings. The load report, when given, notes each addon that
  // falls back (D11). Everything given must outlive the changer.
  UiAddonChanger(ui::Ui& ui, UserSettings& settings,
                 std::optional<std::filesystem::path> settingsFile,
                 std::vector<ui::FoundUiAddon> found, bool safe,
                 modules::LoadReport* report = nullptr);

  // Puts on the UI the run starts with and publishes the settings. The game's documents must be
  // loaded.
  void start();
  // Turns the plugins on or off and saves it; refused, logged, in safe mode.
  void changePlugins(bool on);
  // Puts the UI in use and the plugins on again once the menu closes (ui_addon_reload).
  void reload();
  // Picks an offered UI by its id and saves it; it goes on once the menu closes. Any other id, or
  // any id in safe mode, is logged and changes nothing.
  void changeUi(const std::string& id);
  // Puts on a pick once no modal screen is shown (the options page itself may be the addon's; a
  // plugin's document must not take the menu's focus), brings the game's own UI back when the
  // addon on keeps failing (UiAddonFailuresBeforeFallback), and hides the notice when its time is
  // up. Every frame.
  void update(double seconds);

  // The addons the packs offer: the UIs, the plugins, the ids offered (the game's own first) and
  // why each addon that does not read is not offered, by the name of its folder.
  struct Catalog {
    std::vector<ui::UiAddon> addons;
    std::vector<ui::UiAddon> plugins;
    std::vector<std::string> offered;
    std::map<std::string, std::string, std::less<>> unreadable;

    [[nodiscard]] const ui::UiAddon* find(std::string_view id) const;
  };

  [[nodiscard]] const Catalog& catalog() const { return catalog_; }

private:
  void useUi(const std::string& id);
  void fallBack(std::string_view id, std::string problem, std::string reason);
  void fallBackIfFailing();
  void usePlugins(bool on);
  void addProblem(std::string problem);
  void finish();
  void publish();
  [[nodiscard]] const ui::UiAddon* find(std::string_view id) const;

  // A pick waiting for no modal screen to be shown.
  struct Pending {
    std::optional<std::string> ui;
    std::optional<bool> plugins;
  };
  // Why the last pick could not go on, and how long its notice still shows.
  struct Notice {
    std::string problem;
    double left = 0.0;
  };

  // The player's settings and where they are saved (nothing: never saved).
  struct Saved {
    UserSettings* settings;
    std::optional<std::filesystem::path> file;

    void save() const;
  };

  ui::Ui* ui_;
  Saved saved_;
  Catalog catalog_;
  bool safe_;
  bool pluginsOn_ = false;
  Pending pending_;
  Notice notice_;
  modules::LoadReport* report_;
  // The addon on's failed script calls when it went on.
  std::size_t failuresAtStart_ = 0;
};

} // namespace dwe::app
