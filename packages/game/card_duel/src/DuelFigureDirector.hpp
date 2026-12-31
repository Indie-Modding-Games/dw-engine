#pragma once

#include <ActingNotes.hpp>
#include <CardDuelFigures.hpp>
#include <CoreMath.hpp>

#include <array>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::card_duel {

// Who stands on one side: the player's is 0, the rival's 1.
struct FigureCast {
  // None: the plain gestures of FigureActs::moments.
  const FigureCreature* creature = nullptr;
  // From the model's space to the table's, and where its head is at rest in the model's.
  glm::mat4 world{1.0F};
  glm::vec3 head{0.0F};
  // How long a note lasts with this model's clips (animation::FigureActing::lengthOf).
  std::function<double(const animation::ActingNote&)> length;
};

struct FigureNotes {
  std::size_t side = 0;
  std::vector<animation::ActingNote> notes;
  // Gestures of rest end by then.
  double clearAt = 0.0;
};

// Turns what happens in the duel into what each figure does, and fills the quiet with small
// gestures, one side at a time. Seconds are the figures' own clock.
class FigureDirector {
public:
  // The acts and the creatures must outlive it.
  FigureDirector(const FigureActs& acts, std::array<FigureCast, 2> cast, std::uint32_t seed);

  // Something happens to a side, at a moment that may be ahead: a blow is known before it lands.
  [[nodiscard]] std::vector<FigureNotes> happens(std::string_view event, std::size_t side,
                                                 double at, double now);
  // The gesture of rest that begins now, if any.
  [[nodiscard]] std::vector<FigureNotes> rest(double now);
  // Nod, turn and tilt of a head that looks at an aim.
  [[nodiscard]] glm::vec3 look(std::string_view aim, std::size_t side) const;

private:
  struct Side {
    FigureCast cast;
    // Until when what the duel asked for lasts, and until when it stays quiet after a gesture.
    double busyUntil = 0.0;
    double quietUntil = 0.0;
    // The gestures of rest still to be seen, and the ways of a moment seen so far.
    std::vector<std::size_t> left;
    std::map<std::string, std::size_t, std::less<>> seen;
  };
  const FigureMoment* moment(Side& side, std::string_view name);
  void put(FigureNotes& out, const Side& side, const FigureNote& note, double at) const;
  void playMoment(FigureNotes& out, Side& who, const FigureCue& cue, double at, double now);
  FigureNotes play(std::size_t side, const std::vector<FigureCue>& cues, double at, double now);
  [[nodiscard]] double endOf(const Side& side, const FigureNotes& notes) const;
  std::vector<FigureNotes> gesture(std::size_t side, double now);

  const FigureActs* acts_;
  std::array<Side, 2> sides_;
  std::mt19937 random_;
  std::size_t nextSide_ = 0;
  double nextRest_ = 0.8;
};

} // namespace dwe::game::card_duel
