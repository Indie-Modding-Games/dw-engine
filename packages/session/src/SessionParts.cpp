#include <SessionActivities.hpp>
#include <SessionAudio.hpp>
#include <SessionAutosave.hpp>
#include <SessionCare.hpp>
#include <SessionField.hpp>
#include <SessionParts.hpp>
#include <SessionPerks.hpp>
#include <SessionProgress.hpp>
#include <SessionRuleBook.hpp>
#include <SessionSaves.hpp>
#include <SessionWorldClock.hpp>

#include <memory>
#include <utility>

namespace dwe::session {

SessionParts::SessionParts(GameSession& session, SessionDesc description,
                           ruleset::RulesetStore store)
    : owner(&session), desc(std::move(description)),
      rules(std::make_unique<SessionRuleBook>(*this, std::move(store))),
      audio(std::make_unique<SessionAudio>(*this)), field(std::make_unique<SessionField>(*this)),
      progress(std::make_unique<SessionProgress>(*this)),
      autosave(std::make_unique<SessionAutosave>(*this)),
      care(std::make_unique<SessionCare>(*this)),
      activities(std::make_unique<SessionActivities>(*this)),
      world(std::make_unique<SessionWorldClock>(*this)),
      perks(std::make_unique<SessionPerks>(*this)) {}

void SessionPartsDeleter::operator()(SessionParts* parts) const {
  std::default_delete<SessionParts>{}(parts);
}

} // namespace dwe::session
