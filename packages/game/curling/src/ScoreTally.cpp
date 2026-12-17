#include <CurlingScoreTally.hpp>

namespace dwe::game::curling {

namespace {

using stone_state::Blinking;

// A scoring stone blinks 8 times, 10 frames apart after 12.
constexpr std::int32_t BlinkFirst = 0xB;
constexpr std::int32_t BlinkGap = 10;
constexpr std::int32_t BlinkCount = 7;
// The minigame's sounds.
constexpr std::int32_t TallyBank = 8;
constexpr std::int32_t RingSound = 5;
constexpr std::int32_t MinusRingSound = 6;

std::int32_t thrownCount(const Rink& rink) {
  return rink.teams().at(PlayerTeam).thrown + rink.teams().at(OpponentTeam).thrown;
}

std::size_t scoringTeam(const Stone& stone) {
  return (stone.ring & ring_code::Opponent) != 0 ? 1 : 0;
}

} // namespace

void ScoreTally::registerThrown(const Rink& rink, StoneRef stone) {
  stone_ = thrownCount(rink);
  order_.at(static_cast<std::size_t>(stone_)) = stone;
  shown_ = -1;
}

Stone& ScoreTally::at(Rink& rink, std::int32_t order) const {
  return rink.stone(order_.at(static_cast<std::size_t>(order)));
}

bool ScoreTally::tick(const CurlingButtons& buttons, Rink& rink, EventLog& events) {
  if (buttons.confirmPressed) {
    skip_ = true;
  }
  if (skip_ && (step_ == 2 || step_ == 1)) {
    countAll(rink);
    return true;
  }
  if (shown_ != stone_ && !findNextScoring(rink)) {
    skip_ = false;
    return true;
  }
  if (step_ == 0) {
    const Stone& stone = at(rink, stone_);
    if (stone.ring != stone.previousRing) {
      events.camera(stone.position);
    }
    step_ = 1;
  }
  if (step_ == 1) {
    countStone(rink, events);
  }
  if (step_ == 2 && stone_ >= 0) {
    return blinkStone(rink);
  }
  return false;
}

// Skipped: every stone counts at once.
void ScoreTally::countAll(Rink& rink) {
  AllTeams& teams = rink.teams();
  teams.at(PlayerTeam).score = 0;
  teams.at(OpponentTeam).score = 0;
  for (stone_ = thrownCount(rink) - 1; stone_ >= 0; --stone_) {
    const Stone& stone = at(rink, stone_);
    const std::int32_t ring = stone.ring & ring_code::Mask;
    if (stone.state > 0 && ring != 0) {
      teams.at(scoringTeam(stone)).score += rink.points(ring);
    }
  }
  for (Team& team : teams) {
    for (Stone& stone : team.stones) {
      if (stone.state >= Blinking) {
        stone.state -= Blinking;
      }
    }
  }
  blinks_ = 0;
  frames_ = 0;
  skip_ = false;
  step_ = 0;
}

// The next stone back in the throw order that rests in a ring; false when none is left.
bool ScoreTally::findNextScoring(Rink& rink) {
  for (; stone_ >= 0; --stone_) {
    if ((at(rink, stone_).ring & ring_code::Mask) != 0) {
      shown_ = stone_;
      step_ = 0;
      return true;
    }
  }
  return false;
}

void ScoreTally::countStone(Rink& rink, EventLog& events) {
  const Stone& stone = at(rink, stone_);
  const std::size_t team = scoringTeam(stone);
  const std::int32_t ring = stone.ring & ring_code::Mask;
  rink.teams().at(team).score += rink.points(ring);
  step_ = 2;
  if (stone.ring != stone.previousRing && ring != 0) {
    events.sound(TallyBank, ring == ring_code::Minus ? MinusRingSound : RingSound);
    events.emit(CurlingEvent::Kind::Tally, static_cast<std::int32_t>(team), ring);
  }
}

// A stone that newly scored blinks, then the tally steps back to the stone before it.
bool ScoreTally::blinkStone(Rink& rink) {
  Stone& stone = at(rink, stone_);
  if (stone.ring == stone.previousRing || (stone.ring & ring_code::Mask) == 0) {
    --stone_;
  } else if (frames_++ >= BlinkFirst) {
    stone.state += stone.state < Blinking ? Blinking : -Blinking;
    frames_ -= BlinkGap;
    if (blinks_++ >= BlinkCount) {
      blinks_ = 0;
      step_ = 4;
      --stone_;
    }
  }
  return stone_ < 0;
}

std::uint32_t ScoreTally::litRing(const Rink& rink) const {
  // The original reads the slot before the order's first when none is left (-1); here nothing.
  if (stone_ < 0) {
    return 0;
  }
  const Stone& stone = rink.stone(order_.at(static_cast<std::size_t>(stone_)));
  const std::int32_t ring = stone.ring & ring_code::Mask;
  if (stone.ring != stone.previousRing && stone.state <= Blinking && ring != 0 &&
      ring <= rink.markedRings()) {
    return 1U << static_cast<std::uint32_t>(ring - 1);
  }
  return 0;
}

} // namespace dwe::game::curling
