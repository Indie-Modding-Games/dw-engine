#pragma once

#include <CoreMath.hpp>
#include <FishingView.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

// The fishing's value types: the view it asks for screen work, the player's input of a frame, the
// events it answers with, the fish and the rod's states.
namespace dwe::game::fishing {

// The screen of the map the fishing happens on: the original's screen pixels from the
// background's optical centre, y down.
class FishingView {
public:
  FishingView() = default;
  FishingView(const FishingView&) = default;
  FishingView(FishingView&&) = default;
  FishingView& operator=(const FishingView&) = default;
  FishingView& operator=(FishingView&&) = default;
  virtual ~FishingView() = default;

  // Where a world point shows (FISH_projectPoint); nothing behind the camera or past its far end.
  [[nodiscard]] virtual std::optional<glm::vec2> toScreen(glm::vec3 world) const = 0;
  // The point of the water's plane under a screen point (mapToWorldPosition).
  [[nodiscard]] virtual std::optional<glm::vec3> toGround(glm::vec2 screen) const = 0;
  // The screen points the background covers, corner to corner (FISH_isScreenPointVisible).
  [[nodiscard]] virtual glm::vec2 screenMin() const = 0;
  [[nodiscard]] virtual glm::vec2 screenMax() const = 0;
  // The centres the view may take, so that it stays on the background, and where it centres now
  // (FISH_viewX(0xa0), FISH_viewY(0x78)), in the same screen pixels.
  [[nodiscard]] virtual ViewRange viewRange() const = 0;
  [[nodiscard]] virtual glm::ivec2 viewCentre() const = 0;
};

// getBestFishingRod: the old rod, or the amazing rod.
enum class Rod : std::uint8_t { Old, Amazing };

// What the player does this frame, and where the player's model puts the rod.
struct FishingInput {
  bool confirmPressed = false;
  bool confirmHeld = false;
  bool confirmReleased = false;
  bool cancelPressed = false;
  bool cameraPressed = false;
  bool cameraHeld = false;
  // The d-pad: left and right turn the player, and with the camera button held all four move
  // the view (FISH_panCameraWithDPad).
  bool turnLeft = false;
  bool turnRight = false;
  bool lookUp = false;
  bool lookDown = false;
  // Whether the player's current fishing animation still plays (animFlag & 1).
  bool animationPlaying = false;
  // The rod's tip (FISH_updateRodPose), where the line starts.
  glm::vec3 lineStart{0.0F};
  // Where the bobber hangs from the player's hand (FISH_getRodTipPos), and where the bait is held
  // (FISH_moveBaitToRodTip).
  glm::vec3 bobberRest{0.0F};
  glm::vec3 baitHold{0.0F};
  glm::vec3 player{0.0F};
  // The player's facing, on the ground.
  glm::vec3 playerFacing{0.0F, 0.0F, -1.0F};
  std::int32_t hour = 0;
  // Whether the player still has any bait (hasFoodItem).
  bool hasBait = false;
};

enum class FishingMessage : std::uint8_t {
  BaitTaken,
  TooLate,
  TooSoon,
  Hooked,
  LineCut,
  HookLost,
  Snagged,
};

enum class FishingEventKind : std::uint8_t {
  // value: the sound of the fishing's slot.
  Sound,
  // value: the player's animation.
  Animation,
  // value: a FishingMessage.
  Message,
  // The bait menu opens; answer with chooseBait.
  OpenBaitMenu,
  // value: the bait the fish ate; it leaves the bag.
  BaitEaten,
  // A fish was landed. value: its item; kind and size.
  FishCaught,
  // Something that got stuck on the hook. value: its item.
  JunkCaught,
  // The sea serpent reached the shore at position: its scene starts. value: its map-head section.
  SeaSerpentLanded,
  // The fishing ended; the player walks again.
  Ended,
  // A ripple for the eye: value is its kind (FISH_spawnRipple), size its scale.
  Ripple,
  // value: a command of the bobber's animation (FISH_bobberCommand).
  Bobber,
  // A mark over a fish that rolls a bite: value 1 when it may bite.
  Marker,
};

// A Message's position is the point the view turns to while it is read (FISH_showTextBox's
// target): the bobber. A catch's is the catch's.

struct FishingEvent {
  FishingEventKind kind = FishingEventKind::Sound;
  std::int32_t value = 0;
  std::int32_t fishKind = 0;
  std::int32_t size = 0;
  glm::vec3 position{0.0F};
};

struct FishingOutput {
  std::vector<FishingEvent> events;
  // The player's turn this frame, in the original's angle units.
  std::int32_t playerTurn = 0;
  // The rotation the player takes, in the original's angle units.
  std::optional<std::int32_t> playerRotation;
};

enum class FishState : std::uint8_t {
  Appearing,
  Idle,
  Swimming,
  Leaving,
  // On the hook (FISH_tickHookedFish): nibbling, pulling the bobber down, struggling, running,
  // escaping and, for the sea serpent, swimming to the shore.
  Nibbling,
  Pulling,
  Struggling,
  Running,
  Escaping,
  Landing,
};

struct Fish {
  // 0 to 5, or SeaSerpentKind.
  std::int32_t kind = 0;
  std::int32_t size = 0;
  glm::vec3 position{0.0F};
  // Radians about +Y; the fish swims along (sin, 0, cos).
  float yaw = 0.0F;
  // 0 (hidden) to OpaqueFish.
  std::int32_t opacity = 0;
  FishState state = FishState::Appearing;
  std::int32_t framesOnState = 0;
  std::int32_t lifetime = 0;
  std::int32_t timeNextMove = 0;
  std::int32_t speed = 0;
  std::int32_t animationPhase = 0;
  // The sea serpent's next point of its path.
  std::size_t pathStep = 0;
  // The sea serpent's turns over its last frames, newest first: its body's pieces
  // (FISH_pushSeadramonSegment, seaSerpentBody).
  std::array<float, SeaSerpentPieces> turns{};
};

inline constexpr std::int32_t SeaSerpentKind = 6;
inline constexpr std::int32_t OpaqueFish = 128;

// The rod's states (FISH_tickRod's fishingState).
enum class RodState : std::uint8_t {
  Off,
  ToPlayer,
  ChoosingBait,
  Readying,
  ToBobber,
  Aiming,
  WindingUp,
  Flying,
  Waiting,
  Hooked,
  Reeling,
  Landing,
  Ending,
  LineCut,
  HookLost,
  Snagged,
  SeaSerpent,
};

struct Tension {
  bool shown = false;
  std::int32_t level = 0;
  std::int32_t limit = 0;
  std::int32_t framesAtLimit = 0;
  // The line's colour (tensionColor), white until the fight pulls it.
  glm::u8vec3 color{0xFF};
};

// One frame of a reeled-in sea serpent swimming to the player, at most 50 a frame: its new yaw and
// position (the original swims to FISH_REEL_TARGET, never written, so to the world's origin).
struct ReelStep {
  float yaw = 0.0F;
  glm::vec3 position{0.0F};
};
[[nodiscard]] ReelStep reelStep(glm::vec3 fish, glm::vec3 player);

} // namespace dwe::game::fishing
