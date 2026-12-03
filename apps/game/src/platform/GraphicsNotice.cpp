#include "platform/GraphicsNotice.hpp"

#include <dwe/core/log.hpp>
#include <dwe/rhi/system_check.hpp>

#include <algorithm>
#include <cstdlib>
#include <format>
#include <string>
#include <string_view>
#include <utility>

#include "common.hpp"

namespace dwe::app {

void logDiagnosis(std::optional<rhi::StartFailure> failure) {
  const rhi::SystemFacts facts = rhi::gatherSystemFacts(std::move(failure));
  core::logInfo("{}{}", rhi::DiagnosisLogPrefix, rhi::diagnosisJson(facts, rhi::diagnose(facts)));
}

// The launcher's first reason, else in the compatible mode the game's own diagnosis.
std::optional<NoticeReason> noticeReason(bool compatible) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once at start; nothing sets it.
  if (const char* passed = std::getenv(GraphicsReasonVariable.data()); passed != nullptr) {
    return parseNoticeReason(passed);
  }
  if (!compatible) {
    return std::nullopt;
  }
  const rhi::Diagnosis diagnosis = rhi::diagnose(rhi::gatherSystemFacts());
  const auto found = std::ranges::find_if(diagnosis.reasons, [](const rhi::Reason& reason) {
    return reason.severity != rhi::Severity::Info;
  });
  if (found == diagnosis.reasons.end()) {
    return std::nullopt;
  }
  return NoticeReason{.code = found->code, .params = found->params};
}

void showGraphicsNotice(ui::Ui& ui, bool compatible, const std::optional<NoticeReason>& reason) {
  ui.setSetting(NoticeKindSetting, std::string{compatible ? "compatible" : "software"});
  ui.setSetting(NoticeReasonSetting, reason ? reason->code : std::string{});
  for (const std::string_view key : NoticeParams) {
    ui.setSetting(std::format("software_notice.{}", key),
                  std::string{reason ? reason->param(key) : std::string_view{}});
  }
  ui.show(SoftwareNoticeDocument);
}

} // namespace dwe::app
