#include "ambience/NatureAmbience.hpp"

#include <CoreLog.hpp>
#include <MapAmbience.hpp>

#include <format>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

using game::ambience::AmbienceCatalog;
using game::ambience::AmbienceDirector;
using game::ambience::AmbienceLoop;
using game::ambience::AmbienceMoment;

constexpr double ReportSeconds = 0.5;

// The same waves with their places in the pixels of the map's picture.
game::ambience::WavesAhead onPicture(game::ambience::WavesAhead waves, glm::vec2 scale) {
  if (!waves) {
    return waves;
  }
  return {.now = waves.now,
          .between = [between = std::move(waves.between), scale](double after, double until) {
            std::vector<game::ambience::ComingWave> coming = between(after, until);
            for (game::ambience::ComingWave& wave : coming) {
              wave.at *= scale;
            }
            return coming;
          }};
}

} // namespace

NatureAmbience::NatureAmbience(audio::Audio* audio, const assets::VirtualFileSystem& files,
                               std::uint64_t seed, bool reports)
    : files_{&files}, seed_{seed}, voices_{audio, files} {
  if (reports) {
    report_.emplace();
  }
}

void NatureAmbience::stop() {
  voices_.stop();
  if (director_) {
    director_->silence();
  }
  mapId_.clear();
}

void NatureAmbience::setIslandMaps(bool on) {
  if (islandMaps_ != on) {
    islandMaps_ = on;
    mapId_.clear();
  }
}

bool NatureAmbience::enter(std::string_view mapId) {
  if (!catalog_) {
    auto catalog = game::ambience::loadAmbienceCatalog(*files_);
    if (!catalog) {
      core::logWarning("{}", catalog.error().message);
    }
    catalog_ =
        std::make_shared<const AmbienceCatalog>(catalog ? std::move(*catalog) : AmbienceCatalog{});
    director_.emplace(catalog_, seed_);
  }
  if (mapId_ != mapId) {
    mapId_ = mapId;
    const bool silent = !islandMaps_ && !mapId.contains(':');
    director_->enter(silent ? game::ambience::FieldAmbience{}
                            : game::ambience::loadFieldAmbience(*catalog_, *files_, mapId));
  }
  return !catalog_->sounds.empty() || !catalog_->animals.empty();
}

void NatureAmbience::update(std::string_view mapId, double seconds, AmbienceMoment moment,
                            glm::vec2 background) {
  if (!voices_.heard()) {
    if (!mapId_.empty()) {
      stop();
    }
    return;
  }
  if (!enter(mapId)) {
    return;
  }
  const glm::vec2 picture = director_->map().picture;
  if (picture.x > 0.0F && background.x > 0.0F && background.y > 0.0F) {
    const glm::vec2 scale = picture / background;
    moment.listener *= scale;
    moment.waves = onPicture(std::move(moment.waves), scale);
  }
  voices_.update(seconds, moment, *director_);
  if (report_) {
    report(*report_, seconds, moment);
  }
}

void NatureAmbience::report(Report& report, double seconds, const AmbienceMoment& moment) const {
  report.played += seconds;
  if (report.played < report.next) {
    return;
  }
  report.next = report.played + ReportSeconds;
  std::string loops;
  for (const AmbienceLoop& loop : director_->loops()) {
    loops += std::format(" {}={:.3f}/{:+.2f}", loop.file, loop.gain, loop.pan);
  }
  const std::string waves = moment.waves ? std::format(" waves {:.3f}", moment.waves.now) : "";
  core::logDebug(
      "[ambience] {:.2f} s {} at ({:.0f}, {:.0f}) hour {} rain {:.2f} share {:.2f}:{} calls {}{}",
      report.played, mapId_, moment.listener.x, moment.listener.y, std::to_underlying(moment.hour),
      moment.rain, director_->sceneShare(), loops, voices_.callCount(), waves);
}

} // namespace dwe::app
