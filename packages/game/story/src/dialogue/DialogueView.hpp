#pragma once

#include <cstdint>
#include <optional>
#include <string>

// What the story's textboxes show and read: speakers, the rules of the boxes, the view the UI draws
// and the keys it feeds back.
namespace dwe::game::story {

// Who a speech box names, as the scripts number them (script_value.c: getSpeakerName): nobody, the
// player, the partner, a special speaker from FirstSpecialSpeaker on, else the character with that
// script number.
inline constexpr std::int64_t NoSpeaker = 0xFF;
inline constexpr std::int64_t PlayerSpeaker = 0xFD;
inline constexpr std::int64_t PartnerSpeaker = 0xFC;
inline constexpr std::int64_t FirstSpecialSpeaker = 0xC8;

enum class SpeakerKind : std::uint8_t { None, Player, Partner, Character, Special };

struct Speaker {
  SpeakerKind kind = SpeakerKind::None;
  // The character's script number, or the special speaker's number from 0.
  std::int64_t number = 0;

  friend bool operator==(const Speaker&, const Speaker&) = default;
};

[[nodiscard]] Speaker speakerOf(std::int64_t owner);

// A sound of the original's sound slots (SoundPort).
struct DialogueSound {
  std::int64_t slot = 0;
  std::int64_t sound = 0;
};

// The rules of the textboxes, from the ruleset's dialogue section.
struct DialogueRules {
  // Frames a box takes to grow from its speaker before it answers the player (ui.c:
  // renderUIBoxAnimated).
  std::int64_t openFrames = 0;
  // While this trigger is set a selection cannot be cancelled (script_textbox.c:
  // tickSelectionDialogue).
  std::int64_t noCancelTrigger = 0;
  // The size of the speech box in characters and rows, its speaker's name row included
  // (script_textbox.c: setupDialogueBox).
  std::int64_t speechColumns = 0;
  std::int64_t speechRows = 0;
  DialogueSound openSound;
  DialogueSound advanceSound;
  DialogueSound cancelSound;
  DialogueSound cursorSound;
  DialogueSound refusedSound;
  // The text colour of the speaker's name, by kind of speaker (script_textbox.c: showTextbox).
  std::int64_t playerNameColor = 0;
  std::int64_t partnerNameColor = 0;
  std::int64_t characterNameColor = 0;
  std::int64_t specialNameColor = 0;
};

// How a page of the speech box lets the script go on (script_textbox.c: tickConfirmDialogue).
enum class TextboxMode : std::uint8_t {
  // When the player confirms.
  Confirm = 0,
  // At once.
  Auto = 1,
  // Once the frames set_textbox_mode gave have passed, counted from that order.
  Timed = 2,
};

enum class BoxKind : std::uint8_t {
  // The speech box: the speaker's name on its first row.
  Speech,
  // The box of a set size (set_textbox_size): no name, and it closes after its last page.
  Sized,
};

// A point of the map, in the original's units.
struct WorldPoint {
  std::int64_t x = 0;
  std::int64_t y = 0;
  std::int64_t z = 0;

  friend bool operator==(const WorldPoint&, const WorldPoint&) = default;
};

// What the UI shows of the textboxes. `revision` counts the changes.
struct DialogueView {
  bool open = false;
  BoxKind kind = BoxKind::Speech;
  std::int64_t columns = 0;
  std::int64_t rows = 0;
  // Where the box grows from: a character's script number, or a point; neither for a box that
  // appears at once.
  std::optional<std::int64_t> originCharacter;
  std::optional<WorldPoint> originPoint;
  // From 0 to openFrames while the box grows; openFrames once it is open.
  std::int64_t openingFrame = 0;
  // The page on show: its text key (empty for none) and the speaker its first row names.
  std::string text;
  Speaker speaker;
  // The page waits for the player to confirm: the UI shows its prompt.
  bool waitingForConfirm = false;
  // The option the selection's cursor is on, from 0.
  std::optional<std::int64_t> cursor;
  std::uint32_t revision = 0;

  friend bool operator==(const DialogueView&, const DialogueView&) = default;
};

// The input the textboxes read: what was pressed since the last frame of the original.
struct DialogueKeys {
  bool confirm = false;
  bool cancel = false;
  bool up = false;
  bool down = false;
  // The pointer (the engine's, the original has none): the selection's option it moved onto,
  // from 0, which takes the cursor there without a sound, as the engine's menus follow the pointer;
  // and the option clicked, which takes the cursor there and picks it, as confirm would.
  std::optional<std::int64_t> pointed = std::nullopt;
  std::optional<std::int64_t> clicked = std::nullopt;
};

// What the textboxes take from the player now: a page's confirm (a sized box's confirm or cancel),
// a selection's option, or nothing (no box, a box still opening, a page not turned yet, a page that
// goes on by itself).
enum class DialogueInput : std::uint8_t { None, Page, Selection };

} // namespace dwe::game::story
