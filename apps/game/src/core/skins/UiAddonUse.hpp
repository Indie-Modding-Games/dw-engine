#pragma once

#include <LoadReport.hpp>
#include <UiAddon.hpp>
#include <UiAddonHost.hpp>

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The addons the packs offer: the UIs, the plugins, the ids offered (the game's own first) and why
// each addon that does not read is not offered, by the name of its folder.
struct UiAddonCatalog {
  std::vector<ui::UiAddon> addons;
  std::vector<ui::UiAddon> plugins;
  std::vector<std::string> offered;
  std::map<std::string, std::string, std::less<>> unreadable;

  [[nodiscard]] const ui::UiAddon* find(std::string_view id) const;
};

// Why the last pick could not go on, and how long its notice still shows.
struct UiAddonNotice {
  std::string problem;
  double left = 0.0;

  void add(std::string reason);
};

// Puts a UI addon and the plugins on from the catalog, and the game's own UI back, with a notice,
// when one cannot go on.
class UiAddonUse {
public:
  // found: the packs' addons; the ones that do not read are logged and not offered. The load
  // report, when given, notes each addon that falls back (D11). Both must outlive the use.
  UiAddonUse(ui::UiAddonHost& ui, std::vector<ui::FoundUiAddon> found, modules::LoadReport* report);

  void useUi(const std::string& id);
  void usePlugins(bool on);
  // Brings the game's own UI back when the addon on keeps failing (UiAddonFailuresBeforeFallback);
  // true when it did.
  bool fallBackIfFailing();

  [[nodiscard]] bool pluginsOn() const { return pluginsOn_; }
  [[nodiscard]] const UiAddonCatalog& catalog() const { return catalog_; }
  [[nodiscard]] auto& notice(this auto& self) { return self.notice_; }

private:
  void fallBack(std::string_view id, std::string problem, std::string reason);

  ui::UiAddonHost* ui_;
  UiAddonCatalog catalog_;
  UiAddonNotice notice_;
  modules::LoadReport* report_;
  bool pluginsOn_ = false;
  // The addon on's failed script calls when it went on.
  std::size_t failuresAtStart_ = 0;
};

} // namespace dwe::app
