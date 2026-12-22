#pragma once

#include <DweUiBackend.hpp>
#include <UiContractAnswers.hpp>
#include <UiContractCrossing.hpp>
#include <UiContractStore.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::ui {

// The settings the answers read, where their commands go and how values reach the backend.
struct AnswerGame {
  ContractStore& store;
  ContractCrossing& crossing;
};

// The host's queries, actions and events for a backend of the C table. The answers start the first
// time a backend asks for something, so a UI that has its own costs nothing.
class AnswerDesk {
public:
  AnswerDesk() = default;
  AnswerDesk(AnswersMaker maker, const assets::VirtualFileSystem* files,
             const localization::Catalog* texts)
      : maker_{maker}, files_{files}, texts_{texts} {}

  // How the answers learn whether a screen is shown.
  void setScreens(std::function<bool(std::string_view)> isOpen) { isOpen_ = std::move(isOpen); }

  // Ends the answers and what they reach of the screens; every later question is refused, with a
  // line in the log.
  void close();

  // The answer's rows, valid until the next one.
  [[nodiscard]] core::Result<std::span<const dwe_ui_field>>
  query(const AnswerGame& game, const dwe_ui_key& key, std::span<const dwe_ui_value> arguments);
  // Nothing when the game was asked, or why it was not, valid until the next one.
  [[nodiscard]] core::Result<std::optional<std::string_view>>
  action(const AnswerGame& game, const dwe_ui_key& key, std::span<const dwe_ui_value> arguments);
  // The events a change of a setting to `value` fires.
  [[nodiscard]] std::vector<std::string_view>
  eventsOf(const AnswerGame& game, std::string_view setting, const UiValue& value);

private:
  // A query or an action the contract knows, ready to ask.
  struct Question {
    ContractAnswers& desk;
    std::string name;
    std::vector<UiValue> given;
  };
  [[nodiscard]] core::Result<Question> question(const AnswerGame& game, std::uint8_t kind,
                                                const dwe_ui_key& key,
                                                std::span<const dwe_ui_value> arguments);
  // The answers, made on the first call; why not when they cannot be.
  [[nodiscard]] core::Result<ContractAnswers*> answers(const AnswerGame& game);

  AnswersMaker maker_ = nullptr;
  const assets::VirtualFileSystem* files_ = nullptr;
  const localization::Catalog* texts_ = nullptr;
  std::function<bool(std::string_view)> isOpen_;
  std::optional<core::Result<std::unique_ptr<ContractAnswers>>> answers_;
  std::multimap<std::string, UiEventSource, std::less<>> events_;
  std::vector<AnswerRow> rows_;
  std::vector<dwe_ui_field> fields_;
  std::string reason_;
};

} // namespace dwe::ui
