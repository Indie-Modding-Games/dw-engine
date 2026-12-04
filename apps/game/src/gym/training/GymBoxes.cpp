#include "GymBoxes.hpp"

#include <dwe/core/log.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/session/gym_field_ports.hpp>

#include <array>
#include <cmath>
#include <format>
#include <string>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {
namespace {

using game::gym::GymStats;

// trn_hud.c: TRN_createPostTrainingStatsBox: the box, and the 10-pixel square round the partner's
// node 1 it grows from (getEntityScreenPos(ENTITY_TABLE[1], 1)).
constexpr game::gym::BoxRect StatsBoxRect{.x = -94, .y = -78, .w = 188, .h = 96};
constexpr std::int32_t GrowFromHalf = 5;
// trn_slots.c: TRN_createSlotMachineBox: the box (SLOTS_UI_START), grown from a 16-pixel square
// 8 left and 6 up of the machine (0xa8 - DRAWING_OFFSET_X, 0x7e - DRAWING_OFFSET_Y).
constexpr game::gym::BoxRect SlotsBoxRect{.x = -82, .y = -87, .w = 164, .h = 90};
constexpr std::int32_t MachineLeft = 8;
constexpr std::int32_t MachineUp = 6;
constexpr std::int32_t MachineSquare = 16;
constexpr std::uint32_t PartnerNode = 1;
// ui.c: createAnimatedUIBox and renderUIBoxAnim: the system sounds 0 and 1 of slot 0.
constexpr std::int32_t BoxSoundSlot = 0;
constexpr std::int32_t BoxOpenSound = 0;
constexpr std::int32_t BoxCloseSound = 1;
// The original's screen is 240 lines tall; getEntityScreenPos counts from its middle.
constexpr double ScreenLines = 240.0;
constexpr double Middle = 0.5;

std::optional<game::gym::Point> pixelsFromMiddle(const FieldFeature& scene,
                                                 std::optional<glm::vec2> fraction) {
  // getEntityScreenPos and worldPosToScreenPos: the original's pixels from the screen's middle.
  const render::MapCamera* camera = scene.parts().view.camera.camera();
  if (camera == nullptr || !fraction || camera->viewportSize().y <= 0.0F) {
    return std::nullopt;
  }
  const double aspect =
      static_cast<double>(camera->viewportSize().x) / static_cast<double>(camera->viewportSize().y);
  return game::gym::Point{
      .x = static_cast<std::int32_t>(std::lround((fraction->x - Middle) * ScreenLines * aspect)),
      .z = static_cast<std::int32_t>(std::lround((fraction->y - Middle) * ScreenLines))};
}

game::gym::BoxRect machineOnScreen(const GymScreenDesc& desc, const game::gym::CourseRun* run) {
  // TRN_createSlotMachineBox: the 16-pixel square at the machine's screen position, 8 left and 6
  // up of it; the screen's middle when it is not in view.
  game::gym::BoxRect square{
      .x = -MachineLeft, .y = -MachineUp, .w = MachineSquare, .h = MachineSquare};
  if (run == nullptr || !run->course().machine) {
    return square;
  }
  const std::optional<glm::vec2> point = desc.scene->parts().view.camera.worldToWindowFraction(
      session::gymWorldOf(*run->course().machine, 0.0F));
  if (const auto at = pixelsFromMiddle(*desc.scene, point)) {
    square.x += at->x;
    square.y += at->z;
  }
  return square;
}

game::gym::BoxRect partnerOnScreen(const GymScreenDesc& desc) {
  // getEntityScreenPos(partner, 1): the 10-pixel square round its node; the screen's middle when
  // the partner is not drawn.
  game::gym::BoxRect square{
      .x = -GrowFromHalf, .y = -GrowFromHalf, .w = 2 * GrowFromHalf, .h = 2 * GrowFromHalf};
  if (const auto at = pixelsFromMiddle(
          *desc.scene,
          desc.scene->parts().battle.fighterViews.fighterNodeOnWindow(std::nullopt, PartnerNode))) {
    square.x += at->x;
    square.y += at->z;
  }
  return square;
}

void playUiSound(session::GameSession& session, std::int32_t sound) {
  if (game::story::SoundPort* port = session.sound(); port != nullptr) {
    port->playSound(BoxSoundSlot, sound);
  }
}

// ui.c: createAnimatedUIBox sounds, and the frame that creates the box draws its first outline.
void openBox(game::gym::GrowingBox& box, game::gym::BoxRect from, game::gym::BoxRect to,
             session::GameSession& session) {
  box.open(from, to);
  playUiSound(session, BoxOpenSound);
  box.tickFrame();
}

} // namespace

GymBoxes::GymBoxes(const GymScreenDesc& desc)
    : desc_(&desc), statsDocument_(*desc.ui, GymStatsDocument),
      slotsDocument_(*desc.ui, GymSlotsDocument) {}

void GymBoxes::tick(double seconds, const game::gym::CourseRun* run) {
  // TRN_createSlotMachineBox and TRN_tickSlotMachine (state 6): the roulette grows out of the
  // course's machine and shrinks back into it once the line was seen.
  const game::gym::SlotMachine* slots =
      run != nullptr && run->slots().has_value() ? &*run->slots() : nullptr;
  if (slots != nullptr && !slots->closing() && slots_.closed()) {
    openBox(slots_, machineOnScreen(*desc_, run), SlotsBoxRect, *desc_->session);
  } else if ((slots == nullptr || slots->closing()) && slots_.opened()) {
    slots_.close(run != nullptr ? std::optional{machineOnScreen(*desc_, run)} : std::nullopt);
    playUiSound(*desc_->session, BoxCloseSound);
  }
  // TRN_createPostTrainingStatsBox and TRN_closeUIBox: the stats grow out of the partner and
  // shrink back into it.
  const bool counting = run != nullptr && run->countup().has_value();
  if (counting && stats_.closed()) {
    openBox(stats_, partnerOnScreen(*desc_), StatsBoxRect, *desc_->session);
  } else if (!counting && stats_.opened()) {
    stats_.close();
    playUiSound(*desc_->session, BoxCloseSound);
  }
  if (stats_.closed() && slots_.closed()) {
    seconds_ = 0.0;
    return;
  }
  const double frameSeconds = 1.0 / desc_->session->clock().rules().framesPerSecond;
  seconds_ += seconds;
  while (seconds_ >= frameSeconds) {
    seconds_ -= frameSeconds;
    stats_.tickFrame();
    slots_.tickFrame();
  }
}

void GymBoxes::publishRecord(const game::gym::CourseRun& run) {
  constexpr std::array<std::string_view, 6> StatNames{"hp",      "mp",    "offense",
                                                      "defense", "speed", "brain"};
  const game::gym::SessionRecord& record = run.record();
  ++sessions_;
  screens::ScreenSettings settings;
  settings.push_back({.name = "gym.session.count", .value = static_cast<double>(sessions_)});
  settings.push_back({.name = "gym.session.course", .value = run.course().id});
  settings.push_back({.name = "gym.session.frames", .value = static_cast<double>(record.frames)});
  settings.push_back(
      {.name = "gym.session.max_offset", .value = static_cast<double>(record.maxOffset)});
  settings.push_back({.name = "gym.session.path", .value = static_cast<double>(record.path)});
  for (std::size_t stat = 0; stat < StatNames.size(); ++stat) {
    const std::int32_t gain = record.award ? record.award->gains.at(stat) : 0;
    settings.push_back({.name = std::format("gym.session.gain.{}", StatNames.at(stat)),
                        .value = static_cast<double>(gain)});
  }
  screens::publish(*desc_->ui, settings, "gym.session.revision");
  const GymStats gains = record.award ? record.award->gains : GymStats{};
  core::logInfo("gym: session {} on {}: {} frames, partner {} from its spot, {} covered, gains "
                "{} {} {} {} {} {}",
                run.course().id, desc_->scene->field().mapId(), record.frames, record.maxOffset,
                record.path, gains[0], gains[1], gains[2], gains[3], gains[4], gains[5]);
}

void GymBoxes::updateSlots(const game::gym::CourseRun* run) {
  if (slots_.closed()) {
    slotsDocument_.hide();
    return;
  }
  const game::gym::SlotMachine* slots =
      run != nullptr && run->slots().has_value() ? &*run->slots() : nullptr;
  const std::optional<game::gym::BoxRect> outline = slots_.outline();
  screens::ScreenSettings settings;
  // ui.c: renderUIBoxAnim draws the outline while the box grows or shrinks; the machine only while
  // it stands.
  const bool standing = slots_.standing() && slots != nullptr;
  settings.push_back(
      {.name = "gym.slots.box.state", .value = outline ? 1.0 : (standing ? 2.0 : 0.0)});
  if (outline) {
    settings.push_back({.name = "gym.slots.box.x", .value = static_cast<double>(outline->x)});
    settings.push_back({.name = "gym.slots.box.y", .value = static_cast<double>(outline->y)});
    settings.push_back({.name = "gym.slots.box.w", .value = static_cast<double>(outline->w)});
    settings.push_back({.name = "gym.slots.box.h", .value = static_cast<double>(outline->h)});
  }
  if (standing) {
    // trn_slots.c: TRN_renderSlotMachine draws each reel from two cells above its line.
    constexpr std::int32_t FirstRow = -2;
    constexpr std::int32_t Rows = 4;
    for (std::size_t reel = 0; reel < game::gym::SlotMachine::Reels; ++reel) {
      for (std::int32_t row = 0; row < Rows; ++row) {
        settings.push_back(
            {.name = screens::listEntryName("gym.slots", reel, std::format("row{}", row)),
             .value = static_cast<double>(slots->symbolAt(reel, FirstRow + row))});
      }
      settings.push_back({.name = screens::listEntryName("gym.slots", reel, "offset"),
                          .value = static_cast<double>(slots->drawnScroll(reel))});
    }
    settings.push_back(
        {.name = "gym.slots.payout", .value = static_cast<double>(slots->payout().value_or(-1))});
  }
  screens::publish(*desc_->ui, settings, "gym.slots.revision");
  slotsDocument_.show(false);
}

void GymBoxes::update(const game::gym::CourseRun* run, const std::vector<GymNotice>& notices) {
  updateSlots(run);
  if (stats_.closed()) {
    if (statsDocument_.shown()) {
      statsDocument_.hide();
      published_ = {};
    }
    return;
  }
  const std::optional<game::gym::StatCountup>* countup = run != nullptr ? &run->countup() : nullptr;
  const bool counting = countup != nullptr && countup->has_value();
  const std::optional<game::gym::BoxRect> outline = stats_.outline();
  const bool standing = stats_.standing() && counting;
  const bool changed = (counting && (published_.shown != (*countup)->shown() ||
                                     published_.notices != notices.size())) ||
                       published_.outline != outline || published_.standing != standing;
  if (changed) {
    screens::ScreenSettings settings;
    // ui.c: renderUIBoxAnim draws the outline while the box grows or shrinks; the box and its
    // contents only while it stands (renderUIBoxStatic).
    const double state = outline ? 1.0 : (standing ? 2.0 : 0.0);
    settings.push_back({.name = "gym.box.state", .value = state});
    if (outline) {
      settings.push_back({.name = "gym.box.x", .value = static_cast<double>(outline->x)});
      settings.push_back({.name = "gym.box.y", .value = static_cast<double>(outline->y)});
      settings.push_back({.name = "gym.box.w", .value = static_cast<double>(outline->w)});
      settings.push_back({.name = "gym.box.h", .value = static_cast<double>(outline->h)});
    }
    if (counting) {
      publishCountup(settings, **countup, notices);
      published_.shown = (*countup)->shown();
    }
    screens::publish(*desc_->ui, settings, "gym.revision");
    published_.notices = notices.size();
    published_.outline = outline;
    published_.standing = standing;
  }
  statsDocument_.show(false);
}

void GymBoxes::publishCountup(screens::ScreenSettings& settings,
                              const game::gym::StatCountup& countup,
                              const std::vector<GymNotice>& notices) const {
  // The brains course's box under the stats (trn_reward.c: TRN_renderNewOrdersBox,
  // TRN_renderMoveLearnedBox).
  settings.push_back({.name = "gym.notice.count", .value = static_cast<double>(notices.size())});
  settings.push_back(
      {.name = "gym.notice.move", .value = !notices.empty() && notices.front().move ? 1.0 : 0.0});
  for (std::size_t index = 0; index < notices.size(); ++index) {
    settings.push_back({.name = screens::listEntryName("gym.notice", index, "text"),
                        .value = notices.at(index).text});
    settings.push_back({.name = screens::listEntryName("gym.notice", index, "row"),
                        .value = static_cast<double>(notices.at(index).row)});
    settings.push_back({.name = screens::listEntryName("gym.notice", index, "order"),
                        .value = notices.at(index).order ? 1.0 : 0.0});
  }
  // trn_hud.c: TRN_renderPostTrainingStatsBox: each stat's value and bar (blue when the session
  // changed it), and the gain left to count.
  const GymStats& shown = countup.shown();
  for (std::size_t stat = 0; stat < shown.size(); ++stat) {
    settings.push_back({.name = screens::listEntryName("gym.stat", stat, "label"),
                        .value = screens::mainLabelKey(screens::StatLabelsBlock, stat)});
    settings.push_back({.name = screens::listEntryName("gym.stat", stat, "value"),
                        .value = static_cast<double>(shown.at(stat))});
    settings.push_back({.name = screens::listEntryName("gym.stat", stat, "gain"),
                        .value = static_cast<double>(countup.left().at(stat))});
    settings.push_back({.name = screens::listEntryName("gym.stat", stat, "changed"),
                        .value = countup.changed().at(stat) ? 1.0 : 0.0});
    settings.push_back({.name = screens::listEntryName("gym.stat", stat, "max"),
                        .value = static_cast<double>(countup.capOf(stat))});
  }
}

} // namespace dwe::app
