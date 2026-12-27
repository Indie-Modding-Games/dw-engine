#pragma once

#include <BattleAdapter.hpp>
#include <BracketAnimation.hpp>
#include <SessionSystem.hpp>
#include <TournamentAdapterDesc.hpp>
#include <TournamentArenas.hpp>
#include <TournamentLines.hpp>
#include <TournamentOutlook.hpp>
#include <TournamentRegistration.hpp>
#include <TournamentRun.hpp>
#include <TournamentTables.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

class MedalsAdapter;

// A tournament the story starts (call_routine 6: tournament.c: scriptStartTournament, utils2.c:
// startTournament, std_setup.c: STD_tournamentMain): its tables and rules, the tournament being
// fought, the registration at the counter and its texts, and the medal. The app plays the matches
// on its battle screen.
class TournamentAdapter final : public SessionSystem {
public:
  using ArenaStage = TournamentArenaStage;

  explicit TournamentAdapter(const TournamentAdapterDesc& desc)
      : desc_{desc}, tables_{desc.files}, run_{desc, tables_}, registration_{desc, tables_},
        lines_{desc.files, desc.lineCache, tables_}, outlook_{desc, tables_} {}

  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  // tournament.c: updateTournamentRegistration, each frame of the game loop: the entry's reminder.
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;

  template <class Self>
  [[nodiscard]] auto& tables(this Self& self) {
    return std::forward_like<Self&>(self.tables_);
  }
  template <class Self>
  [[nodiscard]] auto& run(this Self& self) {
    return std::forward_like<Self&>(self.run_);
  }
  template <class Self>
  [[nodiscard]] auto& registration(this Self& self) {
    return std::forward_like<Self&>(self.registration_);
  }
  template <class Self>
  [[nodiscard]] auto& lines(this Self& self) {
    return std::forward_like<Self&>(self.lines_);
  }
  template <class Self>
  [[nodiscard]] auto& outlook(this Self& self) {
    return std::forward_like<Self&>(self.outlook_);
  }

  // The id of the species with the original's number; empty when unknown.
  [[nodiscard]] std::string speciesId(std::int32_t number) const;
  // Whether the cup was ever won (its trigger, saved with the story's).
  [[nodiscard]] bool cupWon(std::int32_t cup) const;
  // Whether the cup with this id was won: a base cup's trigger, a pack cup's collections record.
  [[nodiscard]] bool cupWon(std::string_view cup) const;

  // The medals the tournaments' medal is given with (created after this adapter).
  void attachMedals(MedalsAdapter* medals) { medals_ = medals; }
  // Story routine 22 (tournament.c: scriptCheckTournamentMedal): the medal earned, if any, given
  // now, and the key of its line (MAPHEAD, no speaker); nothing when none is earned.
  core::Result<std::optional<std::string>> awardMedal(GameSession& session);

private:
  TournamentAdapterDesc desc_;
  TournamentTables tables_;
  TournamentRun run_;
  TournamentRegistration registration_;
  TournamentLines lines_;
  TournamentOutlook outlook_;
  MedalsAdapter* medals_ = nullptr;
};

} // namespace dwe::session
