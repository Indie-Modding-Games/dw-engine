#include <LocalizationTextCase.hpp>

#include <algorithm>
#include <array>
#include <span>
#include <string_view>

#include "host/HostBindings.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t MostArguments = 32;

using TextArguments = std::span<const localization::TextArgumentView>;

// Whether a request is the one whose long text the state keeps.
bool sameRequest(const HostState::LongText& kept, std::string_view key, TextArguments arguments) {
  if (kept.key != key || kept.arguments.size() != 2 * arguments.size()) {
    return false;
  }
  for (std::size_t index = 0; index < arguments.size(); ++index) {
    if (kept.arguments[2 * index] != arguments[index].name ||
        kept.arguments[(2 * index) + 1] != arguments[index].value) {
      return false;
    }
  }
  return true;
}

void keepLongText(HostState& state, std::string_view key, TextArguments arguments,
                  std::string text) {
  HostState::LongText& kept = state.longText.emplace();
  kept.key = key;
  for (const localization::TextArgumentView& argument : arguments) {
    kept.arguments.emplace_back(argument.name);
    kept.arguments.emplace_back(argument.value);
  }
  kept.text = std::move(text);
}

std::uint32_t text(void* user, const char* key, std::uint32_t length,
                   const HostTextArgument* arguments, std::uint32_t count, char* out,
                   std::uint32_t capacity) {
  std::array<localization::TextArgumentView, MostArguments> borrowed{};
  const std::size_t used = std::min<std::size_t>(count, MostArguments);
  for (std::size_t index = 0; index < used; ++index) {
    const HostTextArgument& argument = arguments[index];
    borrowed.at(index) = {.name = hostView(argument.name, argument.name_length),
                          .value = hostView(argument.value, argument.value_length)};
  }
  HostState& state = hostState(user);
  if (state.texts == nullptr) {
    return hostWritten(hostView(key, length), out, capacity);
  }
  const TextArguments passed{borrowed.data(), used};
  if (state.longText && sameRequest(*state.longText, hostView(key, length), passed)) {
    const std::string kept = std::move(state.longText->text);
    state.longText.reset();
    return hostWritten(kept, out, capacity);
  }
  std::string filled = state.texts->textBorrowed(hostView(key, length), passed);
  const std::uint32_t written = hostWritten(filled, out, capacity);
  if (filled.size() > capacity) {
    keepLongText(state, hostView(key, length), passed, std::move(filled));
  }
  return written;
}

const char* language(void* user, std::uint32_t* length) {
  const localization::Catalog* texts = hostState(user).texts;
  return hostLent(texts != nullptr ? std::string_view{texts->language()} : std::string_view{},
                  length);
}

std::uint32_t languageCount(void* user) {
  const localization::Catalog* texts = hostState(user).texts;
  return texts != nullptr ? static_cast<std::uint32_t>(texts->languages().size()) : 0U;
}

const char* languageName(void* user, std::uint32_t index, std::uint32_t* length) {
  return hostLent(hostState(user).texts->languages()[index], length);
}

std::uint32_t languageInUse(void* /*user*/, char* out, std::uint32_t capacity) {
  const localization::Catalog* catalog = localization::catalogInUse();
  return hostWritten(catalog != nullptr ? std::string_view{catalog->language()}
                                        : std::string_view{},
                     out, capacity);
}

std::uint32_t upperCase(void* /*user*/, const char* text, std::uint32_t length,
                        const char* language, std::uint32_t languageLength, char* out,
                        std::uint32_t capacity) {
  return hostWritten(
      localization::upperCase(hostView(text, length), hostView(language, languageLength)), out,
      capacity);
}

std::uint32_t lowerCase(void* /*user*/, const char* text, std::uint32_t length,
                        const char* language, std::uint32_t languageLength, char* out,
                        std::uint32_t capacity) {
  return hostWritten(
      localization::lowerCase(hostView(text, length), hostView(language, languageLength)), out,
      capacity);
}

std::uint32_t numberText(void* /*user*/, double value, char* out, std::uint32_t capacity) {
  return hostWritten(localization::numberText(value), out, capacity);
}

constexpr HostTextTable TextTable{.size = sizeof(HostTextTable),
                                  .text = text,
                                  .language = language,
                                  .language_count = languageCount,
                                  .language_name = languageName,
                                  .language_in_use = languageInUse,
                                  .upper_case = upperCase,
                                  .lower_case = lowerCase,
                                  .number_text = numberText};

int isDown(void* user, const char* action, std::uint32_t length) {
  return hostState(user).input.isDown(hostView(action, length)) ? 1 : 0;
}

int wasPressed(void* user, const char* action, std::uint32_t length) {
  return hostState(user).input.wasPressed(hostView(action, length)) ? 1 : 0;
}

std::uint32_t device(void* user) {
  return hostState(user).input.deviceInUse().device == UiDevice::Gamepad ? HostDeviceGamepad
                                                                         : HostDeviceKeyboardMouse;
}

const char* gamepadFamily(void* user, std::uint32_t* length) {
  return hostLent(hostState(user).input.deviceInUse().family, length);
}

std::uint32_t promptLabel(void* user, const char* action, std::uint32_t length, char* out,
                          std::uint32_t capacity) {
  return hostWritten(hostState(user).input.promptLabel(hostView(action, length)), out, capacity);
}

void promptGlyph(void* user, const char* action, std::uint32_t length, HostPromptGlyph* glyph) {
  HostState& state = hostState(user);
  state.glyph = state.input.promptGlyph(hostView(action, length));
  const PromptGlyph& kept = state.glyph;
  *glyph = {.kind = static_cast<std::uint32_t>(kept.kind),
            .face = static_cast<std::uint32_t>(kept.face),
            .touch = kept.touch ? 1U : 0U,
            .control = kept.control.data(),
            .control_length = hostLength(kept.control),
            .label = kept.label.data(),
            .label_length = hostLength(kept.label),
            .position = kept.position.data(),
            .position_length = hostLength(kept.position),
            .shape = kept.shape.data(),
            .shape_length = hostLength(kept.shape),
            .symbol = kept.symbol.data(),
            .symbol_length = hostLength(kept.symbol)};
}

std::uint32_t controlsRevision(void* user) {
  return hostState(user).input.deviceInUse().controls;
}

constexpr HostInputTable InputTable{.size = sizeof(HostInputTable),
                                    .is_down = isDown,
                                    .was_pressed = wasPressed,
                                    .device = device,
                                    .gamepad_family = gamepadFamily,
                                    .prompt_label = promptLabel,
                                    .prompt_glyph = promptGlyph,
                                    .controls_revision = controlsRevision};

double nowSeconds(void* user) {
  return hostState(user).time.seconds();
}

const char* lastError(void* user, std::uint32_t* length) {
  return hostLent(hostState(user).error, length);
}

} // namespace

const HostTextTable& hostTextTable() {
  return TextTable;
}

const HostInputTable& hostInputTable() {
  return InputTable;
}

HostTables hostTables(HostState& state, const dwe_ui_contract* contract) {
  return {.size = sizeof(HostTables),
          .abi = HostTablesAbi,
          .caps = HostCapsAlways | (state.gfx.draws() ? std::uint64_t{HostCapGpuDraw} : 0U) |
                  (state.gfx.takesCursor() ? std::uint64_t{HostCapCursor} : 0U),
          .user = &state,
          .contract = contract,
          .log = &hostLogTable(),
          .game = &hostContractTable(),
          .files = &hostFilesTable(),
          .text = &hostTextTable(),
          .input = &hostInputTable(),
          .gfx = &hostGfxTable(),
          .now_seconds = nowSeconds,
          .last_error = lastError};
}

} // namespace dwe::ui
