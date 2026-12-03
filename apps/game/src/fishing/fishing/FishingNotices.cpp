#include "FishingNotices.hpp"

#include <utility>

namespace dwe::app {
namespace {

constexpr std::string_view NoticeTextSetting = "fishing_notice.text";
constexpr std::string_view NoticeItemSetting = "fishing_notice.item";
constexpr std::string_view NoticeSizeSetting = "fishing_notice.size";

} // namespace

void FishingNotices::showNext() {
  if (shown_ || waiting_.empty()) {
    return;
  }
  const FishingNotice notice = std::move(waiting_.front());
  waiting_.pop_front();
  ui_->setSetting(NoticeItemSetting, notice.item);
  ui_->setSetting(NoticeSizeSetting, static_cast<double>(notice.size));
  ui_->setSetting(NoticeTextSetting, notice.text);
  ui_->show(FishingNoticeDocument, true);
  shown_ = true;
  target_ = notice.target;
}

void FishingNotices::answer() {
  ui_->hide(FishingNoticeDocument);
  shown_ = false;
  showNext();
}

void FishingNotices::clear() {
  waiting_.clear();
  if (shown_) {
    ui_->hide(FishingNoticeDocument);
    shown_ = false;
  }
}

} // namespace dwe::app
