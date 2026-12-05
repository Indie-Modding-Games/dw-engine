#pragma once

#include <SpeciesSoundBanks.hpp>
#include <VirtualFileSystem.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <span>
#include <string>

namespace dwe::session {

// An engine addition: the slots of a co-op battle's other partners (game::battle::AllyState), one
// per ally in the battle's order, past the original's (apps/docs/architecture/coop-combat.md §4).
inline constexpr std::int64_t FirstAllySoundSlot = 16;
inline constexpr std::size_t AllySoundSlots = 3;

// The species banks of slots 3 to 7 and of the allies' slots: the partner's vlall and vball
// entries, the last battle's enemies' vball entries and the co-op allies' ones.
class SpeciesSoundSlots {
public:
  explicit SpeciesSoundSlots(const assets::VirtualFileSystem* files);

  void attachPartner(std::function<std::string()> species);
  // False for a slot other than 3 or 4.
  bool keepPartnerBank(std::int64_t slot, std::optional<std::string> species);
  void useEnemyBanks(std::span<const std::string> species);
  void useAllyBanks(std::span<const std::string> species);
  // False for a slot other than 5 to 7.
  bool useSpeciesBank(std::int64_t slot, std::int32_t type);
  std::optional<std::string> folder(std::int64_t slot);
  void addUsed(std::set<std::string, std::less<>>& used);

private:
  SpeciesSoundBanks banks_;
  std::function<std::string()> partnerSpecies_;
  // The species slots 3 and 4 keep instead of the partner's (keepPartnerBank), empty to follow it.
  std::array<std::optional<std::string>, 2> keptPartnerBanks_;
  // The vball folders in slots 5 to 7, empty for a slot nothing loaded.
  std::array<std::optional<std::string>, 3> enemyBanks_;
  std::array<std::optional<std::string>, AllySoundSlots> allyBanks_;
};

} // namespace dwe::session
