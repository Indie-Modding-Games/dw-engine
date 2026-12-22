#include <DweUiBackend.hpp>
#include <RunningRecording.hpp>
#include <StandInBasePacks.hpp>
#include <Ui.hpp>
#include <UiContractAnswers.hpp>
#include <UiContractKeys.hpp>
#include <UiTableBackend.hpp>

#include <doctest/doctest.h>
#include <dwe_ui_contract.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ContractDesc.hpp"

namespace dwe::contract {
namespace {

using ui_backend::RunningRecording;

// How often the answers below were asked, and whether they are alive.
struct Asked {
  int queries = 0;
  int actions = 0;
  int alive = 0;
};

// Answers whether the pause menu is open to every query, so each one reaches the screens.
class ScreenAnswers final : public ui::ContractAnswers {
public:
  explicit ScreenAnswers(ui::AnswerSources sources) : sources_{std::move(sources)} {
    ++asked.alive;
  }
  ~ScreenAnswers() override { --asked.alive; }
  ScreenAnswers(const ScreenAnswers&) = delete;
  ScreenAnswers& operator=(const ScreenAnswers&) = delete;
  ScreenAnswers(ScreenAnswers&&) = delete;
  ScreenAnswers& operator=(ScreenAnswers&&) = delete;

  static inline Asked asked;

  [[nodiscard]] std::span<const ui::UiEventSource> eventSources() const override { return {}; }
  [[nodiscard]] core::Result<std::vector<ui::AnswerRow>>
  query(const ui::AnswerCall& /*call*/) override {
    ++asked.queries;
    return std::vector<ui::AnswerRow>{
        {.field = 0, .at = {}, .value = sources_.isOpen("pause_menu")}};
  }
  [[nodiscard]] core::Result<std::optional<std::string>>
  action(const ui::AnswerCall& /*call*/) override {
    ++asked.actions;
    sources_.send("quit", {});
    return std::nullopt;
  }

private:
  ui::AnswerSources sources_;
};

core::Result<std::unique_ptr<ui::ContractAnswers>> screenAnswers(ui::AnswerSources sources) {
  return std::make_unique<ScreenAnswers>(std::move(sources));
}

// What the host gave a backend that asked it for one of each.
struct Given {
  int query = -1;
  int action = -1;
  int command = -1;
  int report = -1;
  int setting = -1;
  std::string speaker{};
  std::string error{};
};

dwe_ui_key keyOf(std::uint8_t kind, std::string_view name) {
  const std::optional<dwe_ui_key> key = ui::ContractKeys{&dwe_ui_contract_table}.key(kind, name);
  REQUIRE_MESSAGE(key.has_value(), std::string{name});
  return *key;
}

Given askForOneOfEach(const dwe_ui_host& host) {
  Given given;
  dwe_ui_value value = ui_backend::noValue();
  dwe_ui_field row{};
  std::uint32_t rows = 0;
  const dwe_ui_host_contract& game = *host.game;
  given.setting = game.setting(host.user, keyOf(DWE_UI_K_SETTING, "bird.speaker"), &value);
  given.speaker = ui_backend::textOf(value);
  given.query =
      game.query(host.user, keyOf(DWE_UI_K_QUERY, "dialog.is_open"), nullptr, 0, &row, 1, &rows);
  std::uint32_t length = 0;
  const char* error = host.last_error(host.user, &length);
  given.error = {error, length};
  given.action =
      game.action(host.user, keyOf(DWE_UI_K_ACTION, "story.advance"), nullptr, 0, nullptr);
  given.command = game.command(host.user, keyOf(DWE_UI_K_COMMAND, "quit"), &value, 0);
  given.report = game.report(host.user, keyOf(DWE_UI_K_REPORT, "pause_menu.portrait"), &value);
  game.cue(host.user, DWE_UI_CUE_CONFIRM);
  return given;
}

std::unique_ptr<ui::Ui> answeredUi(const test_support::StandInBasePacks& packs) {
  ui::UiDesc desc = descOver(packs.files());
  desc.answers = &screenAnswers;
  auto made = ui::createUi(desc, ui::tableBackend(&RunningRecording::entry<>));
  REQUIRE_MESSAGE(made.has_value(), made.error().message);
  (*made)->setSetting("bird.speaker", std::string{"carrier"});
  return std::move(*made);
}

void checkRefused(const Given& last) {
  CHECK(last.setting == 1);
  CHECK(last.speaker == "carrier");
  CHECK(last.query == 0);
  CHECK(last.error.contains("closing"));
  CHECK(last.action == 0);
  CHECK(last.command == 0);
  CHECK(last.report == 0);
}

} // namespace

TEST_CASE("a backend that asks and acts from its destroy is refused and reads its settings") {
  ScreenAnswers::asked = {};
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  std::unique_ptr<ui::Ui> made = answeredUi(packs);

  const Given running = askForOneOfEach(*RunningRecording::host());
  CHECK(running.query == 1);
  CHECK(running.action == 1);
  CHECK(running.command == 1);
  CHECK(running.report == 1);
  CHECK(running.setting == 1);
  CHECK(ScreenAnswers::asked.alive == 1);

  Given last;
  int alive = -1;
  RunningRecording::atDestroy([&](const dwe_ui_host& host) {
    last = askForOneOfEach(host);
    alive = ScreenAnswers::asked.alive;
  });
  made.reset();
  checkRefused(last);
  CHECK(alive == 0);
  CHECK(ScreenAnswers::asked.queries == 1);
  CHECK(ScreenAnswers::asked.actions == 1);
}

TEST_CASE("a backend that asks for the first time from its destroy starts no answers") {
  ScreenAnswers::asked = {};
  const test_support::StandInBasePacks packs{DWE_GAME_PACK};
  std::unique_ptr<ui::Ui> made = answeredUi(packs);
  Given last;
  RunningRecording::atDestroy([&last](const dwe_ui_host& host) { last = askForOneOfEach(host); });
  made.reset();
  checkRefused(last);
  CHECK(ScreenAnswers::asked.queries == 0);
  CHECK(ScreenAnswers::asked.alive == 0);
}

} // namespace dwe::contract
