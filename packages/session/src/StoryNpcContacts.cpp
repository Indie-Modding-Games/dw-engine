#include <CoreLog.hpp>
#include <SessionMessages.hpp>
#include <StoryNewGame.hpp>
#include <StoryNpcContacts.hpp>
#include <StoryScripts.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

namespace dwe::session {

core::Result<void> StoryNpcContacts::wire() {
  npcs_ = std::make_unique<StoryNpcs>();
  // script_interp.c: spawn_npc and unload_entity call scriptPauseGame(0xff) first.
  StoryScripts* scripts = scripts_;
  orders_ = std::make_unique<game::story::NpcOrders>(*npcs_, [scripts] {
    if (game::story::StoryRunner* runner = scripts->runner()) {
      runner->freezeWorld();
    }
  });
  if (auto published = scripts_->host()->publishNpcApi(*orders_, newGame_->originals());
      !published) {
    return core::fail(messages::formatMessage(messages::StoryApiFailed, published.error().message));
  }
  return {};
}

void StoryNpcContacts::attachNpcs(game::field::FieldNpcs* npcs) {
  if (npcs_ == nullptr) {
    return;
  }
  npcs_->attach(npcs, npcs != nullptr ? newGame_->digimonSlot() : nullptr);
}

bool StoryNpcContacts::spawnNpc(std::int64_t species, std::int64_t slot, bool autotalk) {
  return npcs_ != nullptr && npcs_->spawnNpc(species, slot, autotalk);
}

void StoryNpcContacts::followHolds() {
  const bool runs = scripts_->busy();
  // script_interp.c:638: when the script ends, every NPC a pause held moves again.
  if (scriptRan_ && !runs) {
    orders_->releaseAll();
  }
  scriptRan_ = runs;
}

void StoryNpcContacts::runNpcContacts(std::span<const game::field::NpcContact> contacts,
                                      std::span<const std::int32_t> leftBe) {
  if (!scripts_->busy()) {
    last_.eventNpc.reset();
  }
  game::story::StoryRunner* runner = scripts_->runner();
  if (runner == nullptr) {
    return;
  }
  for (const game::field::NpcContact& contact : contacts) {
    if (std::ranges::contains(leftBe, contact.scriptId)) {
      core::logDebug("coop: NPC section {} is another player's event now; dropped",
                     contact.scriptId);
      continue;
    }
    if (!std::in_range<std::uint16_t>(contact.scriptId)) {
      core::logError("[port:npc] callScriptSection (tamer.c:677): script id {} is no section",
                     contact.scriptId);
      continue;
    }
    const auto outcome = runner->requestMapSection(static_cast<std::uint16_t>(contact.scriptId),
                                                   game::story::StartTiming::NextFrame,
                                                   game::story::SectionSource::Event);
    if (outcome == game::story::RequestOutcome::Accepted) {
      last_ = {
          .talkedTo = contact.scriptId, .eventNpc = contact.scriptId, .talkedNpc = contact.entity};
    }
    core::logDebug("[port:npc] callScriptSection (tamer.c:677, overworld.c:1333): NPC section {} "
                   "({}): {}",
                   contact.scriptId,
                   contact.cause == game::field::NpcContactCause::Touch ? "touch" : "confirm",
                   outcome == game::story::RequestOutcome::Accepted ? "accepted"
                                                                    : "dropped, a script runs");
  }
}

std::optional<std::int32_t> StoryNpcContacts::eventNpc() const {
  return scripts_->busy() ? last_.eventNpc : std::nullopt;
}

bool StoryNpcContacts::endEventOfGoneNpc() {
  const game::field::FieldNpcs* npcs = field();
  if (npcs == nullptr || !scripts_->busy() || !last_.eventNpc || !last_.talkedNpc ||
      npcs->roster().slotOf(*last_.talkedNpc)) {
    return false;
  }
  core::logInfo("story: NPC {} left the map during its event; the event ends", *last_.eventNpc);
  scripts_->runner()->endScript();
  last_.eventNpc.reset();
  return true;
}

std::optional<std::int64_t> StoryNpcContacts::talkedEntity() const {
  const game::field::FieldNpcs* npcs = field();
  if (npcs == nullptr || !last_.talkedNpc) {
    return std::nullopt;
  }
  const std::optional<std::size_t> slot = npcs->roster().slotOf(*last_.talkedNpc);
  if (!slot) {
    return std::nullopt;
  }
  return static_cast<std::int64_t>(game::field::FirstNpcInstance + *slot);
}

std::optional<std::int64_t> StoryNpcContacts::npcEntity(std::int32_t scriptId) const {
  const game::field::FieldNpcs* npcs = field();
  if (npcs == nullptr) {
    return std::nullopt;
  }
  const std::optional<std::size_t> instance = npcs->roster().instanceOf(scriptId);
  return instance ? std::optional{static_cast<std::int64_t>(*instance)} : std::nullopt;
}

std::optional<std::int64_t> StoryNpcContacts::fighter(std::int32_t scriptId) {
  if (npcs_ != nullptr) {
    static_cast<void>(npcs_->bringBackToFight(scriptId));
  }
  return npcEntity(scriptId);
}

const game::field::FieldNpcs* StoryNpcContacts::field() const {
  return npcs_ != nullptr ? npcs_->field() : nullptr;
}

} // namespace dwe::session
