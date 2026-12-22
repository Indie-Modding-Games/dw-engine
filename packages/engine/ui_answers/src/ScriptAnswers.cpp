#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <ScriptAnswers.hpp>
#include <ScriptLuaStack.hpp>
#include <ScriptVm.hpp>
#include <VirtualFileSystem.hpp>

#include <sol/sol.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "reading/AnswerReader.hpp"

namespace dwe::ui_answers {
namespace {

using ui::AnswerCall;
using ui::AnswerRow;
using ui::UiValue;

// The UI API's scripts (ui_rmlui's documents run the same ones: ScriptLimits.hpp).
constexpr std::string_view ApiFolder = "ui/api/";
// What a double holds exactly.
constexpr double LargestWhole = 9007199254740992.0;

script::ApiValue settingFor(const UiValue& value) {
  return std::visit([](const auto& held) -> script::ApiValue { return held; }, value);
}

// An argument as a script writes it: a whole number without a fraction, so "slot." .. index names
// slot.1.
script::ApiValue argumentFor(const UiValue& value) {
  if (const auto* number = std::get_if<double>(&value);
      number != nullptr && std::trunc(*number) == *number && std::abs(*number) <= LargestWhole) {
    return static_cast<std::int64_t>(*number);
  }
  return settingFor(value);
}

sol::object pushed(lua_State* state, const script::ApiValue& value) {
  script::pushApiValue(state, value);
  return sol::stack::pop<sol::object>(state);
}

std::vector<assets::AssetId> apiScripts(const assets::VirtualFileSystem& files) {
  std::vector<assets::AssetId> scripts;
  for (const assets::AssetId& id : files.ids()) {
    if (id.str().starts_with(ApiFolder)) {
      scripts.push_back(id);
    }
  }
  std::ranges::sort(scripts, {}, &assets::AssetId::str);
  return scripts;
}

class ScriptAnswers final : public ui::ContractAnswers {
public:
  ScriptAnswers(std::unique_ptr<script::ScriptVm> vm, ui::AnswerSources sources)
      : vm_{std::move(vm)}, sources_{std::move(sources)} {}

  // Runs the scripts; one that fails is logged, and only what it answers is missing.
  void load();
  [[nodiscard]] std::span<const ui::UiEventSource> eventSources() const override { return events_; }
  [[nodiscard]] core::Result<std::vector<AnswerRow>> query(const AnswerCall& call) override;
  [[nodiscard]] core::Result<std::optional<std::string>> action(const AnswerCall& call) override;

private:
  void bind(sol::state& lua);
  // What the scripts' function gives for the call; the scope of its values is the caller's.
  [[nodiscard]] core::Result<sol::protected_function_result> run(sol::state& lua,
                                                                 const AnswerCall& call);

  std::unique_ptr<script::ScriptVm> vm_;
  ui::AnswerSources sources_;
  std::vector<ui::UiEventSource> events_;
};

void ScriptAnswers::bind(sol::state& lua) {
  sol::table api = lua.create_named_table("ui");
  api["setting"] = [this](std::string_view name, sol::this_state state) {
    return pushed(state, settingFor(sources_.setting(name)));
  };
  api["send"] = [this](std::string_view command, const sol::object& value) {
    sources_.send(command, valueOf(value));
  };
  api["is_visible"] = [this](std::string_view screen) { return sources_.isOpen(screen); };
  lua["event_source"] = [this](std::string_view setting, std::string_view event,
                               const sol::object& when) {
    ui::UiEventSource source{.setting = std::string{setting}, .event = std::string{event}};
    if (when.valid() && when.get_type() != sol::type::lua_nil) {
      source.when = valueOf(when);
    }
    events_.push_back(std::move(source));
  };
}

void ScriptAnswers::load() {
  if (sources_.texts != nullptr) {
    vm_->bindTexts(*sources_.texts);
  }
  {
    const script::ScriptCall scope{*vm_};
    bind(scope.lua());
  }
  for (const assets::AssetId& id : apiScripts(*sources_.files)) {
    if (auto ran = vm_->runAsset(*sources_.files, id); !ran) {
      core::logError("ui api {}: {}", id.str(), ran.error().message);
    }
  }
}

core::Result<sol::protected_function_result> ScriptAnswers::run(sol::state& lua,
                                                                const AnswerCall& call) {
  const std::size_t dot = call.name.find('.');
  const sol::optional<sol::table> space =
      lua.globals().raw_get<sol::optional<sol::table>>(call.name.substr(0, dot));
  const sol::optional<sol::protected_function> function =
      space && dot != std::string_view::npos
          ? space->raw_get<sol::optional<sol::protected_function>>(call.name.substr(dot + 1))
          : sol::nullopt;
  if (!function) {
    return std::unexpected{core::Error{std::format("the UI API has no {}", call.name)}};
  }
  std::vector<sol::object> arguments;
  arguments.reserve(call.arguments.size());
  for (const UiValue& value : call.arguments) {
    arguments.push_back(pushed(lua, argumentFor(value)));
  }
  sol::protected_function_result answered = (*function)(sol::as_args(arguments));
  if (!answered.valid()) {
    const sol::error error = answered;
    return std::unexpected{core::Error{std::format("{}: {}", call.name, error.what())}};
  }
  return answered;
}

core::Result<std::vector<AnswerRow>> ScriptAnswers::query(const AnswerCall& call) {
  const script::ScriptCall scope{*vm_};
  auto answered = run(scope.lua(), call);
  if (!answered) {
    return std::unexpected{answered.error()};
  }
  const sol::object value = answered->get<sol::object>();
  if (!value.valid() || value.get_type() == sol::type::lua_nil) {
    return std::vector<AnswerRow>{};
  }
  if ((call.result != nullptr) != value.is<sol::table>()) {
    return std::unexpected{core::Error{std::format(
        "{} gives {}", call.name, call.result != nullptr ? "no table" : "a table with no fields")}};
  }
  if (call.result != nullptr) {
    auto rows = AnswerReader{*call.contract}.read(value.as<sol::table>(), *call.result);
    if (!rows) {
      return std::unexpected{core::Error{std::format("{}: {}", call.name, rows.error().message)}};
    }
    return rows;
  }
  return std::vector<AnswerRow>{{.field = 0, .at = {}, .value = valueOf(value)}};
}

core::Result<std::optional<std::string>> ScriptAnswers::action(const AnswerCall& call) {
  const script::ScriptCall scope{*vm_};
  return run(scope.lua(), call)
      .transform([](const sol::protected_function_result& answered) -> std::optional<std::string> {
        if (answered.return_count() > 0 && valueOf(answered.get<sol::object>(0)) == UiValue{true}) {
          return std::nullopt;
        }
        const UiValue reason =
            answered.return_count() > 1 ? valueOf(answered.get<sol::object>(1)) : UiValue{};
        const auto* text = std::get_if<std::string>(&reason);
        return text != nullptr ? *text : std::string{};
      });
}

} // namespace

core::Result<std::unique_ptr<ui::ContractAnswers>> scriptAnswers(ui::AnswerSources sources) {
  auto vm = script::ScriptVm::create();
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  auto answers = std::make_unique<ScriptAnswers>(std::move(*vm), std::move(sources));
  answers->load();
  return answers;
}

} // namespace dwe::ui_answers
