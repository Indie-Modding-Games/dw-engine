#include <Notebook.hpp>

#include <optional>
#include <string>

#include "story_game_context.hpp"

namespace dwe::session {

namespace {

using script::ApiCall;
using script::ApiValue;

std::string stateName(const Notebook* notebook) {
  switch (notebook != nullptr ? notebook->state() : NotebookState::Off) {
  case NotebookState::Waiting:
    return "waiting";
  case NotebookState::Owned:
    return "owned";
  case NotebookState::Off:
    break;
  }
  return "off";
}

ApiValue textOrNil(const std::optional<std::string>& text) {
  return text ? ApiValue{*text} : ApiValue{};
}

} // namespace

core::Result<void> publishNotebookOrders(script::ApiRegistry& api, StoryGameContext& context) {
  const StoryGameContext* game = &context;
  return publishOrders(
      api, {{notebook_api::State,
             [game](const ApiCall&) -> core::Result<ApiValue> {
               return ApiValue{stateName(game->desc.notebook)};
             }},
            {notebook_api::Give,
             [game](const ApiCall&) -> core::Result<ApiValue> {
               Notebook* notebook = game->desc.notebook;
               return notebook != nullptr ? done(notebook->give()) : ApiValue{};
             }},
            {notebook_api::Hint,
             [game](const ApiCall&) -> core::Result<ApiValue> {
               const Notebook* notebook = game->desc.notebook;
               const auto next = notebook != nullptr ? notebook->hint() : std::nullopt;
               return next ? ApiValue{next->text} : ApiValue{};
             }},
            {notebook_api::TellHint, [game](const ApiCall&) -> core::Result<ApiValue> {
               Notebook* notebook = game->desc.notebook;
               return notebook != nullptr ? textOrNil(notebook->tellHint()) : ApiValue{};
             }}});
}

} // namespace dwe::session
