#include "core/settings/StyleNotice.hpp"

#include <Ui.hpp>

#include <algorithm>
#include <string>

#include "common.hpp"
#include "software_mode.hpp"

namespace dwe::app {

void StyleNotice::tick(double frameSeconds, bool covered) {
  if (left_ > 0.0) {
    left_ -= std::clamp(frameSeconds, 0.0, MaxFrameSeconds);
    if (left_ <= 0.0) {
      ui_.hide(SoftwareNoticeDocument);
    }
    return;
  }
  if (covered || config_.settings.app.stylesTold.value_or(true)) {
    return;
  }
  config_.settings.app.stylesTold = true;
  config_.save();
  ui_.setSetting(NoticeKindSetting, std::string{StylesNoticeKind});
  ui_.show(SoftwareNoticeDocument);
  left_ = SoftwareNoticeSeconds;
}

} // namespace dwe::app
