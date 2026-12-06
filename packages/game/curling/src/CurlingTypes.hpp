#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// The stones minigame of the frozen lake (curling; kar/kar.c, the KAR overlay): two throwers send
// five stones each down an ice rink at a target, past three obstacle stones; the stones slide,
// slow down, bounce off the walls and knock each other; the rings they rest in score. It draws
// nothing: the app shows the rink, the stones, the prompts and the hint pages from the state and
// the events. Positions are the original's map units (x across, z down the rink; the target is at
// negative z), angles 4096 a turn.
namespace dwe::game::curling {

inline constexpr std::string_view CurlingSectionName = "curling";

// The stones of a team (KarStoneRow) and the teams: the player, the opponent and the obstacles.
inline constexpr std::size_t StonesPerTeam = 5;
inline constexpr std::size_t Teams = 3;
inline constexpr std::size_t PlayerTeam = 0;
inline constexpr std::size_t OpponentTeam = 1;
inline constexpr std::size_t ObstacleTeam = 2;

// A ring of the target (KarZones, KarTallyValues): its centre, its radius and its points.
struct Ring {
  std::int32_t x = 0;
  std::int32_t z = 0;
  std::int32_t radius = 0;
  std::int32_t points = 0;
  // The map objects that light the ring while a stone slides over it or scores in it
  // (KAR_D_8005B450: KAR_updateRingMarkers shows them, else hides them).
  std::vector<std::int32_t> objects;
};

struct CurlingRules {
  // The story values: the opponent (pstat 0x7A: 0 the first, 1 the second) and the result
  // (pstat 0x79: KAR_finishMatch).
  std::int32_t opponentVariable = 0;
  std::int32_t resultVariable = 0;
  // KAR_setupMatch: a stone's type from rand() % 10 into this table, and the weight by type.
  std::vector<std::int32_t> stoneTypes;
  std::array<std::int32_t, 4> weights{};
  // KAR_tickStones: the speed kept each frame (98 / 100) and the least move that keeps a stone
  // going.
  std::int32_t frictionKeep = 0;
  std::int32_t frictionOf = 1;
  std::int32_t minMove = 0;
  // KAR_tickMatchState: the power gauge's step and limit, and what the throw adds to it.
  std::int32_t powerStep = 0;
  std::int32_t powerLimit = 0;
  std::int32_t throwBonus = 0;
  // KAR_computeThrowPower: what each opponent takes off its computed power.
  std::array<std::int32_t, 2> opponentPowerOffsets{};
  // KAR_classifyStoneRings, KAR_tickScoreTally: the rings in their order of precedence.
  std::vector<Ring> rings;
  // KAR_finishMatch: the score of a perfect win.
  std::int32_t perfectScore = 0;
};

core::Result<CurlingRules> parseCurlingRules(const ruleset::Section& section);

struct Point {
  std::int32_t x = 0;
  std::int32_t z = 0;
};

// A stone (KarStone). `state`: -1 waiting in its team's rack, -101 out (thrown off or never
// placed), 0 in the thrower's hand, 1 sliding or resting, 2 pegged to the ice (a type-3 stone that
// stopped), 3 a pegged stone shaking after a hit; 100 more while it blinks in the score tally.
struct Stone {
  std::int32_t state = 0;
  std::int32_t type = 0;
  std::int32_t weight = 0;
  std::int32_t speed = 0;
  std::int32_t angle = 0;
  // The ring it rests in (1 to 4, 0 none; + 0x10 for the opponent's) and before the last throw.
  std::int32_t ring = 0;
  std::int32_t previousRing = 0;
  Point position;
  // Where it was on the last frame (the shaking centre of a pegged stone).
  Point target;
  // The rack's height of a waiting stone (pos.vy).
  std::int32_t height = 0;
  // Its spin about the vertical (rotation.vy): the selected stone turns in the rack.
  std::int32_t spin = 0;

  [[nodiscard]] bool pegged() const { return state == 2 || state == 3; }
  // On the ice: thrown and not out (blinking or not).
  [[nodiscard]] bool inPlay() const { return state > 0; }
  // Hidden by the tally's blink, or out.
  [[nodiscard]] bool hidden() const { return state >= 100 || state < -100; }
};

// KarStone.state's values.
namespace stone_state {
inline constexpr std::int32_t InHand = 0;
inline constexpr std::int32_t Sliding = 1;
inline constexpr std::int32_t Pegged = 2;
inline constexpr std::int32_t Shaking = 3;
inline constexpr std::int32_t Waiting = -1;
inline constexpr std::int32_t Out = -101;
inline constexpr std::int32_t Blinking = 100;
} // namespace stone_state

// KarStone.ring: the ring from 1 (0 none), the opponent's flag and the ring that takes points off.
namespace ring_code {
inline constexpr std::int32_t Mask = 0xF;
inline constexpr std::int32_t Opponent = 0x10;
inline constexpr std::int32_t Minus = 3;
} // namespace ring_code

// A spiked stone's type: it pegs itself to the ice when it stops.
inline constexpr std::int32_t PeggedType = 3;

struct Team {
  std::int32_t score = 0;
  std::int32_t thrown = 0;
  // The opponent's planned power and stone (KarStoneRow unk2, unk4).
  std::int32_t plannedPower = 0;
  std::int32_t plannedStone = 0;
  std::array<Stone, StonesPerTeam> stones{};
};

// KAR_tickMatchState's states by number.
enum class Phase : std::int32_t {
  Placing = 0x00,      // the throwers to their marks
  Prompt = 0x01,       // play or hear the rules
  Demo = 0x02,         // the rules: the racks fill
  Ready = 0x03,        // "Ready" blinks and the racks fill
  DemoThrow = 0x04,    // the rules: the demonstration throw is planned
  Select = 0x05,       // pick a stone from the rack
  Aim = 0x06,          // turn the throw's direction
  Camera = 0x07,       // the camera goes to the stone
  Power = 0x08,        // the power gauge
  Release = 0x09,      // the stone leaves the hand
  Throwing = 0x0A,     // the throw's first frames
  Rolling = 0x0B,      // the stones slide
  Rings = 0x0C,        // the rings are read
  Tally = 0x0D,        // the score is counted stone by stone
  DemoCamera = 0x0E,   // the rules: the camera to the target
  NextThrower = 0x0F,  // who throws next
  Turn = 0x10,         // the camera to the thrower; the end when all are thrown
  OpponentPlan = 0x11, // the opponent picks its shot
  WaitBox = 0x12,      // unused
  Comment = 0x13,      // the opponent's comment, or the end's
  Finished = 0x14,     // the match is over
};

// The pad as the match reads it on a frame: held and newly pressed (POLLED_INPUT and its edge).
struct CurlingButtons {
  bool up = false;
  bool down = false;
  bool left = false;
  bool right = false;
  bool upPressed = false;
  bool downPressed = false;
  bool leftPressed = false;
  bool rightPressed = false;
  bool confirmPressed = false;
};

// The opponent (pstat 0x7A); its entity is that number + 2.
enum class Opponent : std::uint8_t { Penguinmon, MetalMamemon };

struct CurlingEvent {
  enum class Kind : std::uint8_t {
    // a: the bank (0 menu, 8 the minigame's), b: the sound (playSound, playSound2).
    Sound,
    // The rolling sound at the release (playSound2 kept in MAIN_D_80135228): a the bank, b the
    // sound, played so that SoundStop can stop it.
    RollingSound,
    // The rolling sound stops (KAR_tickMatchState state 0xC: stopSoundMask).
    SoundStop,
    // The play / rules prompt opened (a: the option shown, 0 play, 1 rules).
    Prompt,
    // A hint page: a the page group (KAR_tickHintBox's n), b the page from 1; b 0 closes it.
    Hint,
    // A stone scored in the tally: a the team, b the ring (1 to 4).
    Tally,
    // An animation: a who (0 the player, 1 the opponent, 2 the partner), b the animation.
    Animation,
    // The camera goes to a: x, b: z (tickCameraMoveTo; done at once here).
    Camera,
    // The player scrolls the view while aiming, by a, b background pixels (KAR_handleAimScroll,
    // moveCameraByOffset).
    Scroll,
    // While a thrown stone slides the camera follows it: it moves by the stone's step since the
    // frame before, a: x, b: z (KAR_tickMatchState state 0xB, moveCameraByDiff).
    Follow,
    // The match is over: a the result (KAR_finishMatch).
    Finished,
  };
  Kind kind = Kind::Sound;
  std::int32_t a = 0;
  std::int32_t b = 0;
};

// The hint pages of each group (KAR_D_8005B04C, KAR_D_8005B40C: 4 lines a page). Groups: 0 select,
// 1 aim, 2 power, 3 after the demonstration, 4 to 6 the opponent's comment (player behind, ahead,
// level), 7 lost, 8 won.
inline constexpr std::array<std::int32_t, 9> HintPages{3, 2, 1, 4, 1, 1, 1, 1, 1};

// KARRING.TMD (the stones' model, read by KAR_start): its object for a stone of `team`.
// KAR_setupMatch links type * 3 + the team's model (KAR_D_8005AB80: 2 the player's, 1 the
// opponent's, 0 the obstacles'); KAR_beginAiming links a spiked stone (type 3) taken in hand to its
// team's type-0 look, and KAR_tickStones links the spiked one back (MAIN_D_80134A4C) when it pegs
// itself to the ice.
inline constexpr std::size_t StoneModelObjects = 12;

// KAR_renderAimArrow: the dotted line ahead of the stone in a hand while its thrower aims, 200
// apart along the thrower's facing and mirrored off the side walls; the last one is the head.
inline constexpr std::size_t AimDots = 15;
struct AimArrow {
  std::array<Point, AimDots> dots{};
  // Each one's grey (setRGB0) over 0x80 for the texture as is: 0x40 to 0xFE, a wave down the line.
  std::array<std::int32_t, AimDots> shades{};
  // The one dot left out this frame, moving down the line.
  std::size_t hidden = 0;
  // The head's turn on the screen (KAR_rotatePoint's angle), from the dot before it.
  std::int32_t headTurn = 0;
};
[[nodiscard]] std::size_t stoneModelObject(std::size_t team, const Stone& stone);

// KAR_renderScores: a score's two glyphs, the tens and the units (0 to 9). Under zero the tens are
// MinusGlyph and the units the last digit of the magnitude.
inline constexpr std::int32_t MinusGlyph = 10;
[[nodiscard]] std::array<std::int32_t, 2> scoreGlyphs(std::int32_t score);

// KAR_renderPowerMeter: one chevron for each step of 250 the power has reached, at most 10.
inline constexpr std::int32_t PowerChevronStep = 250;
inline constexpr std::int32_t PowerChevrons = 10;
[[nodiscard]] std::int32_t powerChevrons(std::int32_t power);

// What the HUD's sprites show this frame (KAR_tick's render calls).
struct HudView {
  // KAR_renderScores: the player's and the opponent's score glyphs (scoreGlyphs).
  std::array<std::array<std::int32_t, 2>, 2> scores{};
  // KAR_renderStoneCursor: the hand over the selected stone while a stone is picked (state 5):
  // the thrower's rack (0 the player's, 1 the opponent's) and the stone's row.
  struct Cursor {
    std::int32_t team = 0;
    std::int32_t row = 0;
  };
  std::optional<Cursor> cursor;
  // KAR_renderPowerMeter: the gauge beside the thrower while the power is set and at the release
  // (states 8 and 9).
  struct Gauge {
    std::int32_t team = 0;
    std::int32_t chevrons = 0;
  };
  std::optional<Gauge> gauge;
  // KAR_renderReadyPrompt: the blinking start sign.
  bool ready = false;
  // KAR_renderNamePlates: the second opponent's portrait instead of the first's.
  bool secondOpponent = false;
};

// The throwers' marks (KAR_tickMatchState state 0).
inline constexpr Point PlayerMark{.x = -0x190, .z = 0x578};
inline constexpr Point OpponentMark{.x = 0x190, .z = 0x578};

// A stone by its team and its row (KAR_D_800639C0's entries).
struct StoneRef {
  std::size_t team = 0;
  std::size_t index = 0;

  friend bool operator==(StoneRef, StoneRef) = default;
};

// The player's, the opponent's and the obstacles' stones.
using AllTeams = std::array<Team, Teams>;

} // namespace dwe::game::curling
