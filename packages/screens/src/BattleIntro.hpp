#pragma once

#include <BattleIntroBanner.hpp>
#include <FieldHudView.hpp>
#include <ScreenSettings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The settings of a battle's opening on the battle document (ui/battle/document), which redraws it
// on IntroRevisionSetting: the step ("anger", "banner" or "burst"), the anger marks over the
// enemies and the pieces of the "BATTLE" banner.
inline constexpr std::string_view IntroRevisionSetting = "battle.intro.revision";
inline constexpr std::string_view IntroStepSetting = "battle.intro.step";
inline constexpr std::string_view IntroAngerList = "battle.intro.anger";
inline constexpr std::string_view IntroAngerScaleSetting = "battle.intro.anger.scale";
// The marks over the NPCs not fighting, which run off (btl.c: setFleeBubble(id, 1)): the bubble
// next to the anger mark's in the same texture, with its own face. Up to the map's other 8 NPCs.
inline constexpr std::string_view IntroFleeList = "battle.intro.flee";
inline constexpr std::size_t FleeMarkSlots = 8;
inline constexpr std::string_view IntroFlashSetting = "battle.intro.flash";
inline constexpr std::string_view IntroPiecesSetting = "battle.intro.pieces";

// The steps of the opening: the anger marks while the original loads the battle (btl.c:
// handleBattleStart, setFleeBubble), the banner's pieces flying together and flashing
// (battle_hud.c: BTL_renderBattleStartText), and the pieces bursting away
// (BTL_renderBattleStartTextBurst). The battle starts once they are gone (battle_setup.c:
// BTL_handleBattleIntro).
enum class IntroStep : std::uint8_t { Anger, Banner, Burst, Done };

// The frames the banner shows at least before it bursts: a field battle's 200
// (BTL_handleBattleIntro), a versus battle's 60 (vs_combat.c: VS__combatSetup).
inline constexpr std::int32_t FieldBannerFrames = 200;

// An enemy's anger mark on the screen, where the game projects it; nothing hides it.
using AngerAnchor = std::optional<WindowFraction>;

// The opening of a battle, frame by frame at the original's battle rate (20 frames a second): the
// anger marks over the enemies, then the "BATTLE" banner, then its burst. The randomness is the
// original's (randomLimit), from a seed, so that a route sees the same opening every time.
class BattleIntro {
public:
  // `places` is the banner of the player's language (bannerPlacesOf); without them, the original's
  // "BATTLE".
  explicit BattleIntro(std::uint32_t seed, std::vector<BannerPlace> places = {});

  // One frame of the original's battle.
  void step();

  // The player has stopped running back (BTL_handleBattleIntro sets its timer to 198): the banner
  // bursts once its pieces are in place.
  void playerBack();
  // The NPCs not fighting are still running off: the banner waits for them before it bursts
  // (BTL_handleBattleIntro loops until all of them are off screen).
  void holdBurst(bool held) { burstHeld_ = held; }
  // The frames the banner shows at least before it bursts (FieldBannerFrames by default).
  void burstAfter(std::int32_t frames) { bannerFrames_ = frames; }
  // The banner at once, without the anger marks (a versus battle has none: VS__combatSetup).
  void skipAnger();
  [[nodiscard]] IntroStep current() const { return step_; }
  [[nodiscard]] bool done() const { return step_ == IntroStep::Done; }
  // battle_hud.c: BTL_isBattleStartTextFinished: the banner's pieces are all in place (while it
  // shows) or all gone (in the burst); BTL_handleBattleIntro waits on it twice.
  [[nodiscard]] bool finished() const { return banner_.finished(); }

  // How high over its feet an enemy's anger mark stands, in world units, and how big it is in
  // percent of its full size (btl.c: renderFleeBubble): it rises and grows for 5 frames, then
  // pulses.
  [[nodiscard]] float angerLift() const;
  [[nodiscard]] std::int32_t angerScale() const;

  // The banner as it shows this frame, and the palette its pieces flash in once they are all in
  // place (0 to 2; BTL_renderBattleStartText cycles three palettes).
  [[nodiscard]] std::vector<BannerPiece> pieces() const;
  [[nodiscard]] std::int32_t flash() const { return banner_.flash(); }

private:
  void startBanner();
  void stepBanner();

  BattleIntroBanner banner_;
  IntroStep step_ = IntroStep::Anger;
  std::int32_t frame_ = 0;
  bool burstHeld_ = false;
  std::int32_t bannerFrames_ = FieldBannerFrames;
};

// What the battle document shows of the opening: its step, the anger marks over the enemies (in
// percent of the window, like the field HUD's bubble) and the banner. The pieces go packed in one
// setting, seven numbers each (x, y, width, height, texture, trail, 1 for a trail on the left),
// since they all change every frame.
struct BattleIntroView {
  IntroStep step = IntroStep::Done;
  std::vector<AngerAnchor> anger;
  // The run-off marks, as the anger marks and with their scale.
  std::vector<AngerAnchor> flee;
  std::int32_t angerScale = 0;
  std::int32_t flash = 0;
  std::vector<BannerPiece> pieces;
};

[[nodiscard]] BattleIntroView battleIntroViewOf(const BattleIntro& intro,
                                                std::vector<AngerAnchor> anger,
                                                std::vector<AngerAnchor> flee = {});

// The view as the settings the battle document reads; the anger list has `enemies` entries.
[[nodiscard]] ScreenSettings settingsOf(const BattleIntroView& view, std::size_t enemies);

} // namespace dwe::screens
