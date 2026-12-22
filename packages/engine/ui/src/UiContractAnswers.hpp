#pragma once

#include <CoreError.hpp>
#include <UiValue.hpp>

#include <dwe_ui_backend.h>

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
}
namespace dwe::localization {
class Catalog;
}

namespace dwe::ui {

// What the answers read and ask of the game; it all outlives them.
struct AnswerSources {
  const assets::VirtualFileSystem* files = nullptr;
  const localization::Catalog* texts = nullptr;
  std::function<UiValue(std::string_view setting)> setting;
  std::function<void(std::string_view command, const UiValue& value)> send;
  std::function<bool(std::string_view screen)> isOpen;
};

// A query or an action of the contract, asked by its name; `result` when it gives a table.
struct AnswerCall {
  std::string_view name;
  std::span<const UiValue> arguments;
  const dwe_ui_contract* contract = nullptr;
  const dwe_ui_result* result = nullptr;
};

// A value of an answer: its field's place in the contract's result_fields from 1, or 0 for the
// answer itself, and its place in each list around it, from 0. With `count` it is a table instead:
// a list with that many items, or a record (1).
struct AnswerRow {
  std::uint16_t field = 0;
  std::array<std::uint16_t, 3> at{};
  UiValue value{};
  std::optional<std::uint32_t> count{};
};

// What answers a backend's queries and actions and says which settings are events: the UI API's
// own scripts (ui_answers), the ones the documents' namespaces run.
class ContractAnswers {
public:
  ContractAnswers() = default;
  ContractAnswers(const ContractAnswers&) = delete;
  ContractAnswers& operator=(const ContractAnswers&) = delete;
  ContractAnswers(ContractAnswers&&) = delete;
  ContractAnswers& operator=(ContractAnswers&&) = delete;
  virtual ~ContractAnswers() = default;

  [[nodiscard]] virtual std::span<const UiEventSource> eventSources() const = 0;
  // The rows of the answer, each table before what it holds; none when it is nil.
  [[nodiscard]] virtual core::Result<std::vector<AnswerRow>> query(const AnswerCall& call) = 0;
  // Nothing when the game was asked, or why it was not.
  [[nodiscard]] virtual core::Result<std::optional<std::string>> action(const AnswerCall& call) = 0;
};

using AnswersMaker = core::Result<std::unique_ptr<ContractAnswers>> (*)(AnswerSources sources);

} // namespace dwe::ui
