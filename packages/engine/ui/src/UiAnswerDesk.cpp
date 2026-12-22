#include <CoreLog.hpp>
#include <UiAnswerDesk.hpp>
#include <UiContractLookup.hpp>
#include <UiContractValue.hpp>

#include <algorithm>
#include <format>
#include <iterator>
#include <utility>

namespace dwe::ui {
namespace {

std::vector<UiValue> plainArguments(ContractCrossing& crossing,
                                    std::span<const dwe_ui_value> given) {
  std::vector<UiValue> made;
  made.reserve(given.size());
  std::ranges::transform(given, std::back_inserter(made), [&crossing](const dwe_ui_value& value) {
    return crossing.types().plain({}, value);
  });
  return made;
}

// The name of a query or an action by its key; none for a key of another kind.
core::Result<std::string> nameOf(const ContractStore& store, std::uint8_t kind,
                                 const dwe_ui_key& key) {
  std::string name = store.keys().name(key);
  if (name.empty() || store.keys().key(kind, name) != std::optional{key}) {
    return std::unexpected{core::Error{
        std::format("entry {} is no {}", key.entry, kind == DWE_UI_K_QUERY ? "query" : "action")}};
  }
  return name;
}

dwe_ui_field fieldOf(const AnswerGame& game, const dwe_ui_key& query, const AnswerRow& row) {
  dwe_ui_field made{.key = {.entry = row.field, .index = {row.at[0], row.at[1], row.at[2]}},
                    .value = ui_backend::noValue()};
  if (row.count) {
    made.value.kind = DWE_UI_V_TABLE;
    made.value.v.u = *row.count;
    return made;
  }
  const dwe_ui_contract* contract = game.store.keys().table();
  const ContractKind kind = row.field == 0
                                ? kindOf(contract, query.entry)
                                : kindOf(*contract, contract->result_fields[row.field - 1]);
  made.value = game.crossing.value(kind, cValueOf(row.value));
  return made;
}

void send(ContractStore& store, std::string_view command, const UiValue& value) {
  const std::optional<dwe_ui_key> key = store.keys().key(DWE_UI_K_COMMAND, command);
  if (!key || !store.command(*key, cValueOf(value), false)) {
    core::logWarning("ui: the command {} does not reach the game", command);
  }
}

// The answers of a UI that is closing: none.
class ClosedAnswers final : public ContractAnswers {
public:
  [[nodiscard]] std::span<const UiEventSource> eventSources() const override { return {}; }
  [[nodiscard]] core::Result<std::vector<AnswerRow>> query(const AnswerCall& call) override {
    return std::unexpected{refused(call)};
  }
  [[nodiscard]] core::Result<std::optional<std::string>> action(const AnswerCall& call) override {
    return std::unexpected{refused(call)};
  }

private:
  static core::Error refused(const AnswerCall& call) {
    std::string why = std::format("the UI is closing, so {} is not answered", call.name);
    core::logWarning("ui: {}", why);
    return core::Error{std::move(why)};
  }
};

} // namespace

void AnswerDesk::close() {
  events_.clear();
  answers_ = std::make_unique<ClosedAnswers>();
  isOpen_ = nullptr;
}

core::Result<ContractAnswers*> AnswerDesk::answers(const AnswerGame& game) {
  if (!answers_) {
    if (maker_ == nullptr) {
      return std::unexpected{core::Error{"the host answers no queries"}};
    }
    answers_ = maker_(
        {.files = files_,
         .texts = texts_,
         .setting = [store = &game.store](std::string_view name) { return store->setting(name); },
         .send = [store = &game.store](std::string_view name,
                                       const UiValue& value) { send(*store, name, value); },
         .isOpen = [this](std::string_view screen) { return isOpen_ && isOpen_(screen); }});
    if (!*answers_) {
      core::logError("ui: no answers for the backend: {}", answers_->error().message);
    } else {
      for (const UiEventSource& source : (**answers_)->eventSources()) {
        events_.emplace(source.setting, source);
      }
    }
  }
  if (!*answers_) {
    return std::unexpected{answers_->error()};
  }
  return (**answers_).get();
}

core::Result<AnswerDesk::Question> AnswerDesk::question(const AnswerGame& game, std::uint8_t kind,
                                                        const dwe_ui_key& key,
                                                        std::span<const dwe_ui_value> arguments) {
  auto name = nameOf(game.store, kind, key);
  if (!name) {
    return std::unexpected{name.error()};
  }
  const auto desk = answers(game);
  if (!desk) {
    return std::unexpected{desk.error()};
  }
  return Question{
      .desk = **desk, .name = std::move(*name), .given = plainArguments(game.crossing, arguments)};
}

core::Result<std::span<const dwe_ui_field>>
AnswerDesk::query(const AnswerGame& game, const dwe_ui_key& key,
                  std::span<const dwe_ui_value> arguments) {
  const auto asked = question(game, DWE_UI_K_QUERY, key, arguments);
  if (!asked) {
    return std::unexpected{asked.error()};
  }
  auto rows = asked->desk.query({.name = asked->name,
                                 .arguments = asked->given,
                                 .contract = game.store.keys().table(),
                                 .result = resultOf(game.store.keys().table(), key.entry)});
  if (!rows) {
    return std::unexpected{rows.error()};
  }
  rows_ = std::move(*rows);
  fields_.clear();
  std::ranges::transform(rows_, std::back_inserter(fields_),
                         [&](const AnswerRow& row) { return fieldOf(game, key, row); });
  return std::span<const dwe_ui_field>{fields_};
}

core::Result<std::optional<std::string_view>>
AnswerDesk::action(const AnswerGame& game, const dwe_ui_key& key,
                   std::span<const dwe_ui_value> arguments) {
  const auto asked = question(game, DWE_UI_K_ACTION, key, arguments);
  if (!asked) {
    return std::unexpected{asked.error()};
  }
  auto refused = asked->desk.action({.name = asked->name, .arguments = asked->given});
  if (!refused) {
    return std::unexpected{refused.error()};
  }
  if (!*refused) {
    return std::nullopt;
  }
  reason_ = std::move(**refused);
  return std::string_view{reason_};
}

std::vector<std::string_view> AnswerDesk::eventsOf(const AnswerGame& game, std::string_view setting,
                                                   const UiValue& value) {
  std::vector<std::string_view> fired;
  if (maker_ == nullptr || !answers(game)) {
    return fired;
  }
  const auto [first, last] = events_.equal_range(setting);
  for (auto source = first; source != last; ++source) {
    if (!source->second.when || *source->second.when == value) {
      fired.push_back(source->second.event);
    }
  }
  return fired;
}

} // namespace dwe::ui
