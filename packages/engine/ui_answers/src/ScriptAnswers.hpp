#pragma once

#include <UiContractAnswers.hpp>

#include <memory>

namespace dwe::ui_answers {

// The UI API's namespaces (ui/api/*.lua) in a VM of their own, which reads the settings and sends
// the commands through the sources. UiDesc::answers takes it.
[[nodiscard]] core::Result<std::unique_ptr<ui::ContractAnswers>>
scriptAnswers(ui::AnswerSources sources);

} // namespace dwe::ui_answers
