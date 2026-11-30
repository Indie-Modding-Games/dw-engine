#pragma once

#include <dwe/core/error.hpp>
#include <dwe/game/carer/carer.hpp>
#include <dwe/game/partner/events.hpp>
#include <dwe/game/partner/poop_piles.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/session/session_system.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class CardsAdapter;
class EvolutionAdapter;
class InventoryAdapter;
class ItemKeeper;
class PoopAdapter;
class StoryAdapter;

struct PoopCareDesc {
  // All of them must outlive the adapter; one left null only takes away what it gives (no keeper:
  // a prize that does not fit the bag is lost; no cards: card gifts become the next kind).
  InventoryAdapter* inventory = nullptr;
  ItemKeeper* keeper = nullptr;
  CardsAdapter* cards = nullptr;
  EvolutionAdapter* evolution = nullptr;
  StoryAdapter* story = nullptr;
  PoopAdapter* poop = nullptr;
};

// What the player should be told: points won or lost, a level reached with its prize, an
// achievement, a streak's prize, the kit handed over, a resident's praise.
struct CareNotice {
  enum class Kind : std::uint8_t {
    Points,
    Level,
    Achievement,
    PartnerAchievement,
    Streak,
    Kit,
    Praise
  };
  Kind kind = Kind::Points;
  // The points won or lost; a streak's days.
  std::int32_t points = 0;
  // The level's or the achievement's id, the streak's days, the kit's item.
  std::string id{};
  std::vector<game::carer::Given> given{};
  // A praise: the resident's species number and its line's variant.
  std::int32_t speaker = 0;
  std::int32_t variant = 0;
  // A thing given went to the item keeper (the bag had no room), or was lost.
  bool kept = false;
};

enum class ScoopResult : std::uint8_t { Off, NoKit, NoPile, BagFull, Scooped };
enum class ThrowResult : std::uint8_t { Off, Empty, Thrown };

// The poop cleanup and the carer score (game::carer; the option poop_cleanup, on by default): the
// `poop_care` rules and save section. Off, or without the rules, it does nothing at all, so the
// game is the original's. Its draws use their own seeded sequence, never the session's.
class PoopCareAdapter final : public SessionSystem {
public:
  static constexpr std::string_view SaveName = "poop_care";

  explicit PoopCareAdapter(PoopCareDesc desc);
  ~PoopCareAdapter() override;
  PoopCareAdapter(const PoopCareAdapter&) = delete;
  PoopCareAdapter& operator=(const PoopCareAdapter&) = delete;
  PoopCareAdapter(PoopCareAdapter&&) = delete;
  PoopCareAdapter& operator=(PoopCareAdapter&&) = delete;

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  void setEnabled(bool enabled) { enabled_ = enabled; }
  // Whether the improvement runs: the option is on and the ruleset has its rules.
  [[nodiscard]] bool active() const { return enabled_ && rules_.has_value(); }
  [[nodiscard]] const game::carer::CarerRules* rules() const { return rules_ ? &*rules_ : nullptr; }
  [[nodiscard]] const game::carer::CarerRecord& record() const { return record_; }

  // In co-op the piles not left by this player's partner are another player's.
  void setCoop(bool coop) { coop_ = coop; }
  // The ids of the File City bins, for Ciudad limpia.
  void setCityBins(std::vector<std::string> bins) { cityBins_ = std::move(bins); }

  // Whether the bag and scoop are in the bag.
  [[nodiscard]] bool hasKit() const;
  // Whether the shops sell this item now: the kit, while the cleanup is on and the bag lacks it.
  [[nodiscard]] bool sellsInShop(std::string_view item) const;
  [[nodiscard]] std::int32_t capacity() const;

  // The partner's pile just placed on the ground.
  void noteDropped(GameSession& session, std::string_view map, game::partner::Tile tile);
  // Whether a pile lies on the tile and the player may scoop it now.
  [[nodiscard]] bool scoopable(std::string_view map, game::partner::Tile tile) const;
  // Scoops a pile; `takeFromGround` false when the co-op host already took it off.
  ScoopResult scoop(GameSession& session, std::string_view map, game::partner::Tile tile,
                    bool takeFromGround = true);
  ThrowResult throwAway(GameSession& session, std::string_view bin);
  // A recruited resident of File City met on the field.
  void meetResident(GameSession& session, std::int32_t species);

  [[nodiscard]] std::vector<CareNotice> takeNotices() { return std::exchange(notices_, {}); }
  // The species id a card of the album shows, empty without it.
  [[nodiscard]] std::string cardDigimon(std::int32_t card) const;

private:
  class Serializer;

  [[nodiscard]] std::int64_t now(const GameSession& session) const;
  [[nodiscard]] game::carer::GiftPool giftPool() const;
  void apply(GameSession& session, const game::carer::Outcome& outcome);
  void claim(GameSession& session);
  CareNotice give(GameSession& session, CareNotice notice);
  bool giveItem(std::string_view item, std::int32_t count, bool& kept);
  void cheer(GameSession& session, std::int32_t happiness);
  void endDay(GameSession& session);
  void giveKit(GameSession& session);

  PoopCareDesc desc_;
  std::optional<game::carer::CarerRules> rules_;
  std::int32_t happinessMax_ = 0;
  bool enabled_ = true;
  bool coop_ = false;
  std::vector<std::string> cityBins_;
  game::carer::CarerRecord record_;
  std::vector<CareNotice> notices_;
  std::unique_ptr<Serializer> serializer_;
};

} // namespace dwe::session
