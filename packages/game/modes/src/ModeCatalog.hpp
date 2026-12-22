#pragma once

#include <CoreError.hpp>
#include <GameMode.hpp>
#include <VirtualFileSystem.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::modes {

// A mode the catalog left out, and why.
struct SkippedMode {
  std::string id;
  std::string reason;
};

// The game modes of the mounted packs (modes/<id>/mode), in the order the mode list shows them. A
// pack replaces a mode of a pack below it by giving the same folder, as with any asset. A mode that
// does not parse, or names a ruleset no pack has, is left out with its reason and logged; the
// others stay, so a broken mod cannot keep the game from starting.
class ModeCatalog {
public:
  // Reads every mode of the packs.
  static ModeCatalog load(const assets::VirtualFileSystem& files);

  // A catalog of these modes, sorted (tests, tools).
  explicit ModeCatalog(std::vector<GameMode> modes, std::vector<SkippedMode> skipped = {});

  // The modes a new game chooses from: the ones that start in the field.
  [[nodiscard]] std::span<const GameMode> modes() const { return modes_; }
  // The modes with their own entry screen, which only --mode starts (a launcher's other game).
  [[nodiscard]] std::span<const GameMode> standalone() const { return standalone_; }
  [[nodiscard]] std::span<const SkippedMode> skipped() const { return skipped_; }
  [[nodiscard]] const GameMode* find(std::string_view id) const;
  // Either kind, for --mode.
  [[nodiscard]] const GameMode* findAny(std::string_view id) const;

  [[nodiscard]] const GameMode* defaultMode() const;

  // Whether the player chooses a mode before a new game: only when there is more than one.
  [[nodiscard]] bool asksMode() const { return modes_.size() > 1; }

private:
  std::vector<GameMode> modes_;
  std::vector<GameMode> standalone_;
  std::vector<SkippedMode> skipped_;
};

} // namespace dwe::game::modes
