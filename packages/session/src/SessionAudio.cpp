#include <FieldItemsRules.hpp>
#include <GameSession.hpp>
#include <SessionAudio.hpp>
#include <SessionParts.hpp>
#include <StoryAdapter.hpp>

#include <functional>
#include <memory>
#include <utility>

namespace dwe::session {

namespace {

// The music mode is the story's variable 245 (script_interp.c: handleMusicOverride, PSTAT_245);
// without a story it is 0, the day and night songs.
std::function<std::int64_t()>
musicModeOf(const std::vector<std::unique_ptr<SessionSystem>>& systems) {
  constexpr std::int32_t MusicModeVariable = 245;
  const StoryAdapter* story = nullptr;
  for (const auto& system : systems) {
    if (const auto* found = dynamic_cast<const StoryAdapter*>(system.get()); found != nullptr) {
      story = found;
    }
  }
  return [story]() -> std::int64_t {
    return story == nullptr ? 0 : story->state().variable(MusicModeVariable).value_or(0);
  };
}

} // namespace

SessionAudio::SessionAudio(SessionParts& parts) {
  const SessionDesc& desc = parts.desc;
  if (desc.sound == nullptr || desc.files == nullptr) {
    return;
  }
  sound_ = std::make_unique<SessionSound>(*desc.sound, *desc.files);
  sound_->attachPartner(
      [&parts] { return parts.state ? parts.state->partner.state().species : std::string{}; });
  music_ = std::make_unique<SessionMusic>(
      *desc.sound, *desc.files,
      MusicFacts{.mode = musicModeOf(desc.systems),
                 .hour = [&parts] { return parts.state ? parts.state->clock.time().hour : 0; }});
}

game::story::SoundPort* SessionAudio::sound() {
  return sound_.get();
}

SessionMusic* SessionAudio::music() {
  return music_.get();
}

void SessionAudio::enterMap(std::string_view map) {
  if (sound_) {
    sound_->enterMap(map);
  }
}

void SessionAudio::updateBgm() {
  if (music_) {
    music_->updateBgm();
  }
}

void SessionAudio::useSceneSounds(std::optional<std::int32_t> soundId) {
  if (sound_) {
    sound_->useSceneBank(soundId);
  }
}

void SessionAudio::keepPartnerSounds(std::int64_t slot, std::optional<std::string> species) {
  if (sound_) {
    sound_->keepPartnerBank(slot, std::move(species));
  }
}

void SessionAudio::keepPartnerSounds(std::optional<std::string> species) {
  // The partner's voice (vlall) and body (vball) slots.
  constexpr std::int64_t PartnerVoiceSlot = 3;
  constexpr std::int64_t PartnerSlot = 4;
  if (sound_) {
    sound_->keepPartnerBank(PartnerVoiceSlot, species);
    sound_->keepPartnerBank(PartnerSlot, std::move(species));
  }
}

void SessionAudio::startBattleSounds() {
  if (sound_) {
    sound_->startBattleBank();
  }
}

void SessionAudio::endBattleSounds(bool won) {
  if (sound_) {
    sound_->endBattleBank(won);
  }
}

void SessionAudio::useSpeciesSounds(std::int64_t slot, std::int32_t type) {
  if (sound_) {
    sound_->useSpeciesBank(slot, type);
  }
}

void SessionAudio::useEnemySounds(std::span<const std::string> species) {
  if (sound_) {
    sound_->useEnemyBanks(species);
  }
}

void SessionAudio::useAllySounds(std::span<const std::string> species) {
  if (sound_) {
    sound_->useAllyBanks(species);
  }
}

void playCue(GameSession* session, const SoundCue& cue) {
  if (session != nullptr && session->audio().sound() != nullptr) {
    session->audio().sound()->playSound(cue.slot, cue.sound);
  }
}

} // namespace dwe::session
