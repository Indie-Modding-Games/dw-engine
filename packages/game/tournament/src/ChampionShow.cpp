#include <ChampionShow.hpp>

namespace dwe::game::tournament {

namespace {

// STD_initializeChampionScene: the partner's feet and the podium 30 up, facing 0x200.
constexpr std::int32_t StartY = -0x1e;
constexpr std::int32_t PartnerYaw = 0x200;
// STD_tickChampionScene: the lift starts at frame 0x61, 25 a frame for the partner and the podium;
// the camera circles for 0x4f frames, and the scene ends 21 frames into the climb.
constexpr std::int32_t LiftFrom = 0x61;
constexpr std::int32_t LiftStep = 0x19;
constexpr std::int32_t OrbitFrames = 0x50;
constexpr std::int32_t ClimbFrames = 0x15;

} // namespace

ChampionShow::ChampionShow(ShowBody partner)
    : camera_(partner), partner_{.y = StartY, .yaw = PartnerYaw, .clip = StanceClip, .starts = 0} {}

void ChampionShow::tick(bool poseEnded) {
  if (done_) {
    return;
  }
  if (fade_.tick()) {
    tickScene(poseEnded);
  }
}

void ChampionShow::tickScene(bool poseEnded) {
  switch (state_) {
  case 0:
    ++timer_;
    letters_.spinIn(timer_);
    if (timer_ >= LiftFrom) {
      timer_ = 0;
      ++state_;
      partner_.play(StanceClip);
    }
    return;
  case 1:
    ++timer_;
    letters_.sink();
    partner_.y -= LiftStep;
    if (timer_ >= OrbitFrames) {
      partner_.play(PoseClip);
      timer_ = 0;
      ++state_;
      return;
    }
    camera_.circle(timer_, partner_.y);
    return;
  default:
    if (poseEnded) {
      camera_.climb(timer_);
      ++timer_;
    }
    done_ = timer_ >= ClimbFrames;
    return;
  }
}

LetterScene ChampionShow::letters() const {
  if (!fade_.inScene()) {
    return {.letters = {}, .projection = ChampionProjection, .wipe = {}};
  }
  return letters_.scene();
}

} // namespace dwe::game::tournament
