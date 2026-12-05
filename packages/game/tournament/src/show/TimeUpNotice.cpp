#include "show/TimeUpNotice.hpp"

namespace dwe::game::tournament {

void TimeUpNotice::tick(bool confirm) {
  if (done_) {
    return;
  }
  if (draw_) {
    // Two frames of the text, then the box until frame 0x3d of its own or a confirm.
    if (frame_ >= 2) {
      boxShown_ = true;
      if (confirm || frame_ - 2 >= SkipFrom) {
        done_ = true;
        return;
      }
    }
    ++frame_;
    return;
  }
  if (frame_ >= WinnerFrames || (frame_ >= SkipFrom && confirm)) {
    done_ = true;
    return;
  }
  if (frame_ == BoxFrame) {
    boxShown_ = true;
  }
  ++frame_;
}

} // namespace dwe::game::tournament
