#pragma once

#include <ActingNotes.hpp>
#include <CoreError.hpp>
#include <CoreMath.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
}

// The two creatures that stand on a duel table and act out the duel. How they act is the engine's
// (duel/figure_acts.yaml); the tables they stand on and what each creature can do are the card
// pack's (duel/figures.yaml). Schemas duel_figure_acts and
// duel_figures of packages/content/schemas.
namespace dwe::game::card_duel {

inline constexpr std::string_view FigureActsAssetId = "duel/figure_acts";
inline constexpr std::string_view FiguresAssetId = "duel/figures";

// A note as the data writes it: `note.at` counts from the start of its moment.
struct FigureNote {
  animation::ActingNote note;
  // For a look: the name of what it looks at (FigureActs::aims).
  std::string aim{};
};

struct FigureMoment {
  // How long before the event it starts: an attack, before its blow lands.
  double lead = 0.0;
  std::vector<FigureNote> notes;
};

// A line of an event: a note of its own, or a moment of the creature's.
struct FigureCue {
  std::string play;
  double at = 0.0;
  // The moment ends here, softly, however long it is.
  std::optional<double> until;
  FigureNote note;
};

struct FigureEvent {
  // What the side it is about does, and the one across.
  std::vector<FigureCue> own;
  std::vector<FigureCue> other;
};

// Something to look at, as the figure on the right sees it: x is mirrored for the one on the left.
struct FigureAim {
  // A point of the table's space, or an offset from the head. Without either, only the angles.
  std::optional<glm::vec3> point;
  std::optional<glm::vec3> fromHead;
  // Used instead of what the point gives, in degrees.
  std::optional<float> nod;
  float nodAtLeast = -90.0F;
  float turnTimes = 1.0F;
  float turn = 0.0F;
  float tilt = 0.0F;
};

using FigureMoments = std::map<std::string, std::vector<FigureMoment>, std::less<>>;

struct FigureActs {
  std::map<std::string, FigureEvent, std::less<>> events;
  // For a creature that has none of its own.
  FigureMoments moments;
  std::map<std::string, FigureAim, std::less<>> aims;
  // Seconds from a gesture of rest to the next, and before the same side moves again.
  glm::vec2 restBetween{0.3F, 0.8F};
  double sameSideAfter = 0.7;
  double clearBefore = 0.25;
};

struct FigureEyelids {
  // Rectangles of the texture page, in texels: from x, y, size, to x, y.
  std::array<std::uint32_t, 6> half{};
  std::array<std::uint32_t, 6> closed{};
};

struct FigureCreature {
  animation::ActingBody body;
  std::optional<FigureEyelids> eyelids;
  // Each with one or more ways to play it, one after another.
  FigureMoments moments;
};

struct FigurePlace {
  std::string species;
  glm::mat4 world{1.0F};
  // Where it is drawn, at rest with room to move: left, top, right and bottom of a 1920 x 1080
  // table.
  glm::vec4 box{0.0F};
  glm::vec3 ambient{1.0F};
  // The way each light travels, and its colour.
  std::array<std::pair<glm::vec3, glm::vec3>, 3> lights{};
};

struct FigureTable {
  glm::mat4 view{1.0F};
  float fieldOfViewDegrees = 22.0F;
  // On the player's side and on the rival's.
  std::array<FigurePlace, 2> places;
};

struct DuelFigures {
  // By the theme of a seat (DuelSeat::theme).
  std::map<std::string, FigureTable, std::less<>> tables;
  std::map<std::string, FigureCreature, std::less<>> creatures;
};

core::Result<FigureActs> parseFigureActs(std::string_view yaml);
core::Result<DuelFigures> parseDuelFigures(std::string_view yaml);

// Empty when no mounted pack has them.
core::Result<FigureActs> loadFigureActs(const assets::VirtualFileSystem& vfs);
core::Result<DuelFigures> loadDuelFigures(const assets::VirtualFileSystem& vfs);

} // namespace dwe::game::card_duel
