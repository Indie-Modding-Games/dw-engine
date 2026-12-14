#pragma once

#include <CoreError.hpp>
#include <PartnerState.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class EvolutionAdapter;
class InventoryAdapter;

// The ruleset section of the save machine's partner extras (apps/docs/modules/apps/game.md,
// «Devolve and the rite of return»), and its save section.
inline constexpr std::string_view PartnerRewindSection = "partner_rewind";
inline constexpr std::string_view PartnerRewindSave = "partner_rewind";
// The forms the machine remembers: a whole line from In-training to Mega.
inline constexpr std::size_t RememberedForms = 5;

struct PartnerRewindRules {
  // The machine offers Devolve: back to the form before, once per remembered form.
  bool devolve = false;
  // Devolve only in a New Game+.
  bool devolveNeedsNewGamePlus = true;
  // The rite of return from this level up (4: Champion); nothing: no rite.
  std::optional<std::int32_t> riteFromLevel;
  // The item the reborn partner brings when it left happy enough; empty: none.
  std::string keepsake;
  std::int32_t keepsakeHappiness = 0;
  // The text keys the machine shows the first time it offers an extra in a run; empty: none.
  std::vector<std::string> intro{};
};

core::Result<PartnerRewindRules> readPartnerRewindRules(const ruleset::Section& section);

// A form the partner arrived at, with its stats as it arrived (none for a form from before they
// were recorded).
struct RememberedForm {
  std::string species;
  std::optional<game::partner::StatBlock> stats;

  friend bool operator==(const RememberedForm&, const RememberedForm&) = default;
};

struct PartnerRewindState {
  // The forms the partner arrived at before the current one, oldest first.
  std::vector<RememberedForm> line;
  std::string species;
  std::optional<game::partner::StatBlock> arrived;
  bool introSeen = false;
  bool newGamePlus = false;
  bool keepsakePending = false;
  bool rewinding = false;
};

// Remembers the partner's forms and does the save machine's extras: Devolve and the rite of
// return. Without the section the machine is the base game's.
class PartnerRewind final : public SessionSystem {
public:
  PartnerRewind(EvolutionAdapter* evolution, InventoryAdapter* inventory);
  ~PartnerRewind() override;

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;
  void afterLoad(GameSession& session) override;

  void setRules(std::optional<PartnerRewindRules> rules) { rules_ = std::move(rules); }
  // A New Game+ started this run.
  void markNewGamePlus() { state_.newGamePlus = true; }
  // The forms the partner arrived at before the current one in this life, oldest first.
  [[nodiscard]] std::span<const RememberedForm> line() const { return state_.line; }
  // The form Devolve goes back to, when the machine offers it.
  [[nodiscard]] std::optional<std::string> devolveTarget(const GameSession& session) const;
  [[nodiscard]] bool riteOffered(const GameSession& session) const;
  // The machine opens with an extra: the intro's text keys the first time in a run, then none.
  std::vector<std::string> openIntro();
  core::Result<bool> devolve(GameSession& session);
  // The partner's life ends now, a natural death; a happy one leaves a keepsake for its egg.
  void rite(GameSession& session);

private:
  std::optional<PartnerRewindRules> rules_;
  PartnerRewindState state_;
  struct Adapters {
    EvolutionAdapter* evolution;
    InventoryAdapter* inventory;
  };
  Adapters adapters_;
  std::unique_ptr<game::save::SectionSerializer> serializer_;
};

} // namespace dwe::session
