#pragma once

#include <AssetsNewGameStats.hpp>
#include <GameHooks.hpp>
#include <PartnerSpecies.hpp>
#include <RulesetStore.hpp>
#include <SessionDesc.hpp>
#include <SessionState.hpp>

#include <memory>
#include <optional>

namespace dwe::session {

class GameSession;
class SessionActivities;
class SessionAudio;
class SessionAutosave;
class SessionCare;
class SessionField;
class SessionPerks;
class SessionProgress;
class SessionRuleBook;
class SessionSaves;
class SessionWorldClock;

// What a game session is made of: what its parts share (the description, the species, the
// playthrough's state and the hooks) and the parts its calls live in. The parts reach each other
// through it; only the session and its parts use it. It is destroyed where every part is known
// (SessionPartsDeleter).
struct SessionParts {
  SessionParts(GameSession& owner, SessionDesc desc, ruleset::RulesetStore store);

  GameSession* owner;
  SessionDesc desc;
  std::shared_ptr<const game::partner::SpeciesTable> species;
  std::optional<assets::NewGameStatsTable> newGameStats;
  std::unique_ptr<SessionState> state;
  GameHooks hooks;
  std::unique_ptr<SessionRuleBook> rules;
  std::unique_ptr<SessionAudio> audio;
  std::unique_ptr<SessionField> field;
  std::unique_ptr<SessionProgress> progress;
  std::unique_ptr<SessionSaves> saves;
  std::unique_ptr<SessionAutosave> autosave;
  std::unique_ptr<SessionCare> care;
  std::unique_ptr<SessionActivities> activities;
  std::unique_ptr<SessionWorldClock> world;
  std::unique_ptr<SessionPerks> perks;
};

// Destroys the parts in SessionParts.cpp, where every part's type is complete.
struct SessionPartsDeleter {
  void operator()(SessionParts* parts) const;
};

} // namespace dwe::session
