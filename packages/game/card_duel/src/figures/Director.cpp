#include <DuelFigureDirector.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <utility>

namespace dwe::game::card_duel {

namespace {

using animation::ActingKind;
using animation::ActingNote;

// A head never turns further, and gives a little less than the whole way.
constexpr glm::vec2 NodRange{-30.0F, 34.0F};
constexpr float MostTurn = 58.0F;
constexpr float NodPart = 0.8F;
constexpr float TurnPart = 0.85F;
// A moment told late goes at most this many times quicker.
constexpr double MostHurry = 2.0;

// The note in `pace` of its time.
void hurry(ActingNote& note, double pace) {
  note.at *= pace;
  note.seconds *= pace;
  note.clip.speed /= static_cast<float>(pace);
  note.clip.fadeIn *= static_cast<float>(pace);
}

} // namespace

FigureDirector::FigureDirector(const FigureActs& acts, std::array<FigureCast, 2> cast,
                               std::uint32_t seed)
    : acts_(&acts), random_(seed) {
  sides_[0].cast = std::move(cast[0]);
  sides_[1].cast = std::move(cast[1]);
  nextSide_ = seed % 2;
}

glm::vec3 FigureDirector::look(std::string_view aim, std::size_t side) const {
  const auto found = acts_->aims.find(aim);
  if (found == acts_->aims.end()) {
    return glm::vec3{0.0F};
  }
  const FigureAim& to = found->second;
  const FigureCast& cast = sides_[side].cast;
  const float mirror = side == 0 ? -1.0F : 1.0F;
  glm::vec3 angles{to.nod.value_or(0.0F), to.turn * mirror, to.tilt * mirror};
  if (to.point || to.fromHead) {
    glm::vec3 point = to.point.value_or(to.fromHead.value_or(glm::vec3{0.0F}));
    point.x *= mirror;
    if (!to.point) {
      point += glm::vec3{cast.world * glm::vec4{cast.head, 1.0F}};
    }
    const glm::vec3 way =
        glm::normalize(glm::vec3{glm::inverse(cast.world) * glm::vec4{point, 1.0F}} - cast.head);
    angles.x = to.nod.value_or(std::max(
        -glm::degrees(std::asin(std::clamp(way.y, -1.0F, 1.0F))) * NodPart, to.nodAtLeast));
    angles.y += std::clamp(glm::degrees(std::atan2(way.x, way.z)) * TurnPart, -MostTurn, MostTurn) *
                to.turnTimes;
  }
  angles.x = std::clamp(angles.x, NodRange.x, NodRange.y);
  return angles;
}

// The creature's own, or the plain one; of several ways, the next each time.
const FigureMoment* FigureDirector::moment(Side& side, std::string_view name) {
  const FigureCreature* creature = side.cast.creature;
  const FigureMoments* from = &acts_->moments;
  if (creature != nullptr && creature->moments.contains(name)) {
    from = &creature->moments;
  }
  const auto found = from->find(name);
  if (found == from->end() || found->second.empty()) {
    return nullptr;
  }
  return &found->second[side.seen[std::string{name}]++ % found->second.size()];
}

void FigureDirector::put(FigureNotes& out, const Side& side, const FigureNote& note,
                         double at) const {
  ActingNote placed = note.note;
  placed.at += at;
  if (placed.kind == ActingKind::Look) {
    placed.amount = look(note.aim, out.side);
  }
  if (placed.kind == ActingKind::Clip && placed.seconds <= 0.0) {
    placed.seconds = side.cast.length(placed);
  }
  out.notes.push_back(std::move(placed));
}

double FigureDirector::endOf(const Side& side, const FigureNotes& notes) const {
  double end = 0.0;
  for (const ActingNote& note : notes.notes) {
    end = std::max(end, note.at + side.cast.length(note));
  }
  return end;
}

// A moment of the creature's, cut where the cue says. One told too late for its lead goes quicker,
// so that it keeps its wind-up and its blow still lands on time.
void FigureDirector::playMoment(FigureNotes& out, Side& who, const FigureCue& cue, double at,
                                double now) {
  const FigureMoment* moment = this->moment(who, cue.play);
  if (moment == nullptr) {
    return;
  }
  const double end = cue.until ? at + *cue.until : animation::EndlessNote;
  const double ahead = at + cue.at - now;
  const double pace = moment->lead > ahead && moment->lead > 0.0
                          ? std::max(ahead / moment->lead, 1.0 / MostHurry)
                          : 1.0;
  for (const FigureNote& note : moment->notes) {
    put(out, who, note, 0.0);
    ActingNote& placed = out.notes.back();
    hurry(placed, pace);
    placed.at += at + cue.at - (moment->lead * pace);
    const float fade = placed.kind == ActingKind::Clip ? placed.clip.fadeOut : 0.0F;
    placed.seconds = std::min(placed.seconds, end - placed.at + static_cast<double>(fade));
    if (placed.at >= end) {
      out.notes.pop_back();
    }
  }
}

FigureNotes FigureDirector::play(std::size_t side, const std::vector<FigureCue>& cues, double at,
                                 double now) {
  Side& who = sides_[side];
  FigureNotes out{.side = side, .notes = {}, .clearAt = 0.0};
  for (const FigureCue& cue : cues) {
    if (cue.play.empty()) {
      put(out, who, cue.note, at);
    } else {
      playMoment(out, who, cue, at, now);
    }
  }
  if (!out.notes.empty()) {
    const double begins = std::ranges::min_element(out.notes, {}, &ActingNote::at)->at;
    out.clearAt = std::max(now, begins - acts_->clearBefore);
    who.busyUntil = std::max(who.busyUntil, endOf(who, out));
  }
  return out;
}

std::vector<FigureNotes> FigureDirector::happens(std::string_view event, std::size_t side,
                                                 double at, double now) {
  std::vector<FigureNotes> out;
  const auto found = acts_->events.find(event);
  if (found == acts_->events.end() || side > 1) {
    return out;
  }
  for (const auto& [who, cues] :
       {std::pair{side, &found->second.own}, std::pair{1 - side, &found->second.other}}) {
    if (FigureNotes notes = play(who, *cues, at, now); !notes.notes.empty()) {
      out.push_back(std::move(notes));
    }
  }
  return out;
}

std::vector<FigureNotes> FigureDirector::rest(double now) {
  if (now < nextRest_) {
    return {};
  }
  for (const std::size_t side : {nextSide_, 1 - nextSide_}) {
    if (now >= sides_[side].busyUntil && now >= sides_[side].quietUntil) {
      return gesture(side, now);
    }
  }
  return {};
}

// In mixed order, none twice until all were seen.
std::vector<FigureNotes> FigureDirector::gesture(std::size_t side, double now) {
  Side& who = sides_[side];
  const FigureCreature* creature = who.cast.creature;
  const FigureMoments& from = creature != nullptr && creature->moments.contains("rest")
                                  ? creature->moments
                                  : acts_->moments;
  const auto rests = from.find("rest");
  if (rests == from.end() || rests->second.empty()) {
    return {};
  }
  if (who.left.empty()) {
    who.left.resize(rests->second.size());
    std::iota(who.left.begin(), who.left.end(), std::size_t{0});
    std::ranges::shuffle(who.left, random_);
  }
  FigureNotes out{.side = side, .notes = {}, .clearAt = now};
  for (const FigureNote& note : rests->second[who.left.back()].notes) {
    put(out, who, note, now);
    out.notes.back().idle = true;
  }
  who.left.pop_back();
  const double end = endOf(who, out);
  who.quietUntil = end + acts_->sameSideAfter;
  nextSide_ = 1 - side;
  nextRest_ = end + static_cast<double>(std::uniform_real_distribution<float>{
                        acts_->restBetween.x, acts_->restBetween.y}(random_));
  std::vector<FigureNotes> all;
  all.push_back(std::move(out));
  return all;
}

} // namespace dwe::game::card_duel
