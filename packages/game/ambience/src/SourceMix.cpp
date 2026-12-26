#include "SourceMix.hpp"

#include <AmbienceSpace.hpp>

#include <algorithm>
#include <array>
#include <functional>

namespace dwe::game::ambience {

namespace {

// Quieter than this is silence: about 60 dB down.
constexpr float Quietest = 0.001F;
// How much louder another place must be to take the turn of one playing.
constexpr float KeepsTurn = 1.25F;
// The seconds a volume or a side takes at most to follow a jump of the player.
constexpr float FollowSeconds = 0.35F;
// The seconds a place takes to follow the sprite it sounds with or without.
constexpr float SpriteFade = 0.5F;
// The seconds the story has to put the sprites of a new map in their state: until then a place that
// follows one does not start.
constexpr float SettleSeconds = 0.5F;
// Two places of one sound play at pitches of their own, so they do not beat together.
constexpr std::array<float, 3> Pitches{1.0F, 0.95F, 1.05F};

} // namespace

void SourceMix::enter(const FieldAmbience& map) {
  since_ = 0.0F;
  std::vector<bool> taken(map.loops.size(), false);
  for (Source& source : sources_) {
    source.place.reset();
    for (std::size_t i = 0; i < map.loops.size() && !source.place; ++i) {
      if (!taken[i] && map.loops[i].sound.file == source.sound.file) {
        source.place = i;
        taken[i] = true;
      }
    }
  }
}

std::vector<SourceMix::Heard> SourceMix::heardAt(const FieldAmbience& map, const HourShares& hours,
                                                 const AmbienceMoment& moment,
                                                 const ClipStates& clips) const {
  std::vector<Heard> heard;
  for (std::size_t i = 0; i < map.loops.size(); ++i) {
    const HeardPlace& place = map.loops[i];
    if (place.sound.shoreWaves && moment.waves) {
      continue;
    }
    const bool plays = std::ranges::any_of(
        sources_, [&](const Source& source) { return source.place == i && source.wanted; });
    if (!plays && followsSprite(place) && since_ < SettleSeconds) {
      continue;
    }
    float open = 0.0F;
    for (std::size_t hour = 0; hour < AmbienceHourCount; ++hour) {
      open += place.hours[hour] ? hours[hour] : 0.0F;
    }
    const PlaceHeard at = heardFrom(place.points, place.radius, moment.listener, *mix_);
    const float level = at.level * place.gain * std::min(open, 1.0F) * open_[i];
    const float score = level * place.sound.gain * (plays ? KeepsTurn : 1.0F);
    if (level > Quietest && clips(place.sound.file) != ClipState::Missing) {
      heard.push_back({.place = i, .level = level, .pan = at.pan, .score = score});
    }
  }
  std::ranges::stable_sort(heard, std::ranges::greater{}, &Heard::score);
  return heard;
}

void SourceMix::followSprites(float seconds, const FieldAmbience& map,
                              const AmbienceMoment& moment) {
  open_.resize(map.loops.size(), 1.0F);
  for (std::size_t i = 0; i < map.loops.size(); ++i) {
    const float now = openNow(map.loops[i], moment) ? 1.0F : 0.0F;
    open_[i] = since_ < SettleSeconds ? now : stepToward(open_[i], now, seconds / SpriteFade);
  }
  since_ += seconds;
}

SourceMix::Source* SourceMix::playing(std::size_t place) {
  const auto found =
      std::ranges::find_if(sources_, [&](const Source& source) { return source.place == place; });
  return found != sources_.end() ? &*found : nullptr;
}

void SourceMix::choose(const FieldAmbience& map, const std::vector<Heard>& heard) {
  for (Source& source : sources_) {
    source.wanted = false;
  }
  const auto most = static_cast<std::size_t>(mix_->sources);
  for (std::size_t i = 0; i < std::min(heard.size(), most); ++i) {
    const Heard& place = heard[i];
    if (Source* source = playing(place.place)) {
      source->wanted = true;
    } else if (sources_.size() < most) {
      const AmbienceSound& sound = map.loops[place.place].sound;
      const auto same = static_cast<std::size_t>(std::ranges::count_if(
          sources_, [&](const Source& other) { return other.sound.file == sound.file; }));
      sources_.push_back({.place = place.place,
                          .sound = sound,
                          .level = place.level,
                          .pan = place.pan,
                          .pitch = Pitches[same % Pitches.size()],
                          .fade = open_[place.place] < 1.0F ? SpriteFade : mix_->mapFade,
                          .id = nextId_++,
                          .wanted = true});
    }
  }
}

void SourceMix::move(float seconds, const std::vector<Heard>& heard, const ClipStates& clips) {
  for (Source& source : sources_) {
    const auto now = std::ranges::find_if(
        heard, [&](const Heard& place) { return source.place == place.place; });
    if (now != heard.end()) {
      source.level = stepToward(source.level, now->level, seconds / FollowSeconds);
      source.pan = stepToward(source.pan, now->pan, 2.0F * seconds / FollowSeconds);
    } else if (source.place) {
      source.level = stepToward(source.level, 0.0F, seconds / FollowSeconds);
    }
    const bool grows = source.wanted && clips(source.sound.file) == ClipState::Ready;
    source.presence = stepToward(source.presence, grows ? 1.0F : 0.0F,
                                 seconds / (grows ? source.fade : mix_->mapFade / 2.0F));
  }
  std::erase_if(sources_, [](const Source& source) {
    return !source.wanted && (source.presence <= 0.0F || source.level <= 0.0F);
  });
}

void SourceMix::update(float seconds, const FieldAmbience& map, const HourShares& hours,
                       const AmbienceMoment& moment, const ClipStates& clips) {
  followSprites(seconds, map, moment);
  const std::vector<Heard> heard = heardAt(map, hours, moment, clips);
  choose(map, heard);
  move(seconds, heard, clips);
}

void SourceMix::addLoops(std::vector<AmbienceLoop>& loops, float wind) const {
  for (const Source& source : sources_) {
    loops.push_back({.id = (source.id * 2) + 1,
                     .file = source.sound.file,
                     .gain = source.presence * source.level * windGain(source.sound, wind),
                     .pan = source.pan,
                     .pitch = source.pitch});
  }
}

} // namespace dwe::game::ambience
