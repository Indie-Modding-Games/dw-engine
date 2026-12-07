#pragma once

#include <Audio.hpp>
#include <SoundEffects.hpp>
#include <SpeciesSoundSlots.hpp>
#include <StageSoundBank.hpp>
#include <StoryPorts.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace dwe::session {

// The original's sound slots on the game's audio
// (apps/docs/architecture/audio.md#64-effects-in-detail): slot 0 plays sound/ss, slot 1 sound/sl,
// slots 3 and 4 the partner's banks (sound/vlall and sound/vball of its species), slots 5 to 7 the
// banks of the last battle's enemies (sound/vball of their species) and slot 8 the bank of the map,
// sound/esall/<sound_id of data/maps>. Which vlall or vball entry a species uses comes from the
// used_by of each bank_meta; an installed species plays its own bank first, then the one it is
// like, then the generic one (SpeciesSoundBanks), and a shared sound its banks lack plays from
// slot 1 (assets::SpeciesSoundEvent::shared). Banks load the first time a slot needs them. A bank
// that does not load leaves its slot silent, with one warning, and a sound that does not play
// warns once.
class SessionSound final : public game::story::SoundPort {
public:
  // Both must outlive the session.
  SessionSound(audio::Audio& audio, const assets::VirtualFileSystem& files);

  // Slot 8 follows the map; the bank of the map before is let go.
  void enterMap(std::string_view mapId);
  // A scene's bank in slot 8 instead of the map's (sound_async.c: loadMapSounds2, as the evolution
  // and death scenes load theirs); a new map or a won battle gives slot 8 back to the map's bank.
  void useSceneBank(std::optional<std::int32_t> soundId);
  // A battle's bank in slot 8 (btl.c: loadBattleData, sound_async.c: loadSB).
  void startBattleBank();
  // The battle ended. A won battle loads the map's bank in slot 8 again, also over a scene's
  // (battle_main.c: BTL_handleVictorySequence, loadMapSounds2(getMapSoundId)); a fled or lost one
  // loads nothing, so the battle bank stays until a map or a scene loads another.
  void endBattleBank(bool won);
  // Slots 3 and 4 follow the partner's species (sound.c: loadPartnerSounds, which the partner's
  // start, its evolution, evl.c, and its rebirth, dooa.c: loadVLALL, call with its new type): the
  // vlall entry of its type (a species no entry names takes the fallback one) and its vball entry.
  // The function gives the partner's species id, empty for none; it must outlive the sound.
  void attachPartner(std::function<std::string()> species);
  // Slot 3 or 4 keeps the entry of `species` instead of following the partner; empty follows the
  // partner again. The evolution scene keeps the old form's banks while it plays: main/evl.c:
  // getEvoSequenceState loads the new form's vball into slot 4 as the scene starts, but its vlall
  // reaches slot 3 only at the swap (evl.c:539, after EVL_applyEvolution), so the burst clip's
  // voice is still the old form's. Other slots are ignored.
  void keepPartnerBank(std::int64_t slot, std::optional<std::string> species);
  // The enemies of a battle, in their order: enemy i takes slot 4 + i with the vball entry of its
  // species (btl.c: loadBattleData, readVBALLSection(i + 4, type)). The slots keep them after the
  // battle, as the original does, until the next battle loads others.
  void useEnemyBanks(std::span<const std::string> species);
  // A co-op battle's allies, in their order: ally i takes slot FirstAllySoundSlot + i with the
  // vball entry of its species; empty lets them go.
  void useAllyBanks(std::span<const std::string> species);
  // One of slots 4 to 7 takes the vball entry of the original's species number `type`
  // (sound_async.c: readVBALLSection), as routine 51 loads the final boss's into slot 5. Slot 4 is
  // the partner's: it is left alone.
  void useSpeciesBank(std::int64_t slot, std::int32_t type);
  void playSound(std::int64_t slot, std::int64_t sound) override;
  std::optional<std::int64_t> playHeldSound(std::int64_t slot, std::int64_t sound) override;
  void stopHeldSound(std::int64_t held) override;

private:
  struct Cue {
    std::int64_t slot = 0;
    std::int64_t sound = 0;
  };

  [[nodiscard]] BankChain folderOf(std::int64_t slot);
  // The slot and sound a cue plays from: a species' shared sound its banks lack plays the second
  // system bank's.
  [[nodiscard]] Cue resolved(std::int64_t slot, std::int64_t sound);
  // Lets go of the banks no slot uses.
  void dropUnusedBanks();

  StageSoundBank stage_;
  SpeciesSoundSlots species_;
  SoundEffects effects_;
};

} // namespace dwe::session
