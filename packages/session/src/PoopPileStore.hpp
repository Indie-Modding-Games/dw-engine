#pragma once

#include <CareRules.hpp>
#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <PoopPiles.hpp>
#include <SaveSections.hpp>

#include <cstdint>
#include <deque>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::session {

class GameSession;

// A pile the partner left that the field has not placed yet: its size. The field places it at
// once; a pile with a scene is left at the scene's squat (partner.c: tickWildPoop).
struct PendingPile {
  std::int32_t size = 0;
};

// The partner's poop piles around the world (partner_impl.c: WORLD_POOP) with the care rules'
// limits, the piles the field has not placed yet, and the `poop_piles` save section.
class PoopPileStore final : public game::save::SectionSerializer {
public:
  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;

  // The care rules' limits (createPoopPile); the piles placed stay.
  void limit(const game::partner::ToiletRules& toilet);
  // Without the care rules no pile is kept.
  void forget() { piles_.reset(); }
  // A new game: no pile on the ground and none pending.
  void clear();
  // The partner says it left a pile of this size.
  void queue(std::int32_t size) { pending_.push_back({.size = size}); }

  // The oldest pile not placed yet, if any.
  [[nodiscard]] std::optional<PendingPile> nextPending() const;
  // Places the oldest pending pile in front of the partner standing on `tile` and facing
  // `rotation` (the original's units; partner_impl.c: createPoopPile). Returns where it went.
  std::optional<game::partner::Tile> placePending(GameSession& session, std::string_view map,
                                                  game::partner::Tile tile, std::int32_t rotation);

  // The piles of a map.
  [[nodiscard]] std::vector<game::partner::PoopPile> onMap(std::string_view map) const;
  // Takes a pile off a tile (eaten); its size, if there was one.
  std::optional<std::int32_t> remove(std::string_view map, game::partner::Tile tile);
  // Every map's piles (none without the care rules), for co-op to share.
  [[nodiscard]] game::partner::PoopPiles* piles() { return piles_ ? &*piles_ : nullptr; }

private:
  std::optional<game::partner::PoopPiles> piles_;
  std::deque<PendingPile> pending_;
};

} // namespace dwe::session
