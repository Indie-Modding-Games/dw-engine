#include "movie_screen.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <string_view>
#include <utility>

namespace dwe::app {

namespace {

// The actions that skip a movie. The original reads only Start (mov.c: MOV_playMovie reads
// PadRead & 0x800), here "pause"; on a PC menu, confirm and cancel skip too, as Tab, Return or
// Escape would be the first key a player tries.
constexpr std::array<std::string_view, 4> SkipActions = {"pause", "menu", "confirm", "cancel"};

} // namespace

core::Result<std::unique_ptr<MovieScreen>> MovieScreen::create(render::Renderer& renderer,
                                                               audio::Audio& sound) {
  auto quads = MovieDrawer::create(renderer);
  if (!quads) {
    return std::unexpected{quads.error()};
  }
  return std::make_unique<MovieScreen>(Key{}, renderer, sound, std::move(*quads));
}

MovieScreen::~MovieScreen() {
  stop();
}

bool MovieScreen::play(const assets::VirtualFileSystem& files, const MovieRule& rule) {
  stop();
  auto player = video::MoviePlayer::open(files, rule.file);
  if (!player) {
    core::logWarning("movie '{}' does not play: {}", rule.file, player.error().message);
    core::logDebug("[port:movie] MOV_playMovie (mov.c:225): '{}' is not there, nothing plays",
                   rule.file);
    return false;
  }
  if (auto opened = picture_.open(player->info()); !opened) {
    core::logWarning("movie '{}' does not play: {}", rule.file, opened.error().message);
    return false;
  }
  clock_.start(files, rule.file);
  player_.emplace(std::move(*player));
  file_ = rule.file;
  skippable_ = rule.skippable;
  armed_ = false;
  core::logInfo("movie '{}' starts", rule.file);
  core::logDebug("[port:movie] MOV_playMovie (mov.c:239): '{}' starts, skippable {}, sound {}",
                 rule.file, rule.skippable, clock_.voiced());
  return true;
}

void MovieScreen::tick(const input::InputState& input) {
  if (!player_ || std::ranges::none_of(SkipActions, [&](std::string_view action) {
        return input.wasPressed(action);
      })) {
    armed_ = player_.has_value();
    return;
  }
  // The press that started the movie (the interview's last answer) does not skip it: only a press
  // on a later tick, after one without a press, does.
  if (!armed_) {
    return;
  }
  if (!skippable_) {
    core::logDebug("[port:movie] MOV_playMovie (mov.c:265): a skip at {:.2f} s keeps '{}'",
                   clock_.seconds(), file_);
    return;
  }
  core::logInfo("movie skipped");
  core::logDebug("[port:movie] MOV_playMovie (mov.c:265): a skip key ends '{}' at {:.2f} s", file_,
                 clock_.seconds());
  stop();
}

void MovieScreen::update(double frameSeconds) {
  if (!player_ || !picture_.opened()) {
    return;
  }
  // Bound once: the calls below leave it in place until stop(), which ends the update.
  auto& player = *player_;
  const double clock = clock_.advance(frameSeconds, file_);
  auto changed = player.advanceTo(clock);
  if (!changed) {
    core::logWarning("movie stops: {}", changed.error().message);
    stop();
    return;
  }
  if (*changed) {
    picture_.upload(player);
  }
  if (player.finishedAt(clock)) {
    core::logInfo("movie ends");
    core::logDebug("[port:movie] MOV_readFrame (mov.c:191): '{}' showed its {} frames at {:.2f} s",
                   file_, player.info().shownFrames, clock);
    stop();
    return;
  }
  picture_.place(player);
}

// The original pauses the stream and clears the screen (mov.c: MOV_playMovie, after its loop).
void MovieScreen::stop() {
  clock_.stop();
  picture_.close();
  player_.reset();
}

} // namespace dwe::app
