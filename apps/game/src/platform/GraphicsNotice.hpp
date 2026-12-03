#pragma once

#include <dwe/rhi/gpu_diagnosis.hpp>
#include <dwe/ui/ui.hpp>

#include <optional>

#include "software_mode.hpp"

namespace dwe::app {

// The launcher reads this log line (apps/docs/architecture/graphics-diagnosis.md).
void logDiagnosis(std::optional<rhi::StartFailure> failure);

// The launcher's first reason, else in the compatible mode the game's own diagnosis.
std::optional<NoticeReason> noticeReason(bool compatible);

void showGraphicsNotice(ui::Ui& ui, bool compatible, const std::optional<NoticeReason>& reason);

} // namespace dwe::app
