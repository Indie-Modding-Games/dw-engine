#include "table/RmlUiTable.hpp"

#include <DweUiBackend.hpp>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

namespace dwe::ui::rmlui_table {

Instance::Instance(std::unique_ptr<RmlUiBackend> made, const dwe_ui_host& host)
    : backend_{std::move(made)}, host_{&host}, keys_{host.contract} {
  backend_->routeMessages(this);
}

Instance::~Instance() {
  backend_->routeMessages(nullptr);
}

std::optional<dwe_ui_key> Instance::keyFor(std::uint8_t kind, std::string_view name) {
  std::optional<dwe_ui_key> key = keys_.key(kind, name);
  if (!key && host_->log != nullptr && !unknown_.contains(name)) {
    unknown_.emplace(name);
    const std::string message = "ui: the contract has no " + std::string{name};
    host_->log->write(host_->user, DWE_UI_LOG_WARNING, message.data(),
                      static_cast<std::uint32_t>(message.size()));
  }
  return key;
}

SendResult Instance::command(const UiCommand& command, bool fromAddon) {
  const std::optional<dwe_ui_key> key = keyFor(DWE_UI_K_COMMAND, command.name);
  if (!key || host_->game == nullptr) {
    return fromAddon ? SendResult::Refused : SendResult::Sent;
  }
  const dwe_ui_value value = cValueOf(command.value);
  if (host_->game->command(host_->user, *key, &value, fromAddon ? 1 : 0) != 0) {
    return SendResult::Sent;
  }
  return fromAddon ? SendResult::Refused : SendResult::Full;
}

bool Instance::report(const UiCommand& report) {
  const std::optional<dwe_ui_key> key = keyFor(DWE_UI_K_REPORT, report.name);
  if (!key || host_->game == nullptr) {
    return true;
  }
  const dwe_ui_value value = cValueOf(report.value);
  return host_->game->report(host_->user, *key, &value) != 0;
}

void Instance::cue(UiCue cue) {
  if (host_->game != nullptr && host_->game->cue != nullptr) {
    host_->game->cue(host_->user, static_cast<std::uint32_t>(cue));
  }
}

bool pointerEvent(FrameCalls& frame, std::uint32_t type, float x, float y, std::uint32_t button,
                  float dx, float dy) {
  switch (type) {
  case DWE_UI_EV_POINTER_MOVE:
    return frame.handleEvent(PointerMoved{.x = x, .y = y});
  case DWE_UI_EV_POINTER_DOWN:
  case DWE_UI_EV_POINTER_UP:
    return frame.handleEvent(PointerButtonChanged{.button = static_cast<PointerButton>(button),
                                                  .down = type == DWE_UI_EV_POINTER_DOWN});
  case DWE_UI_EV_WHEEL:
    return frame.handleEvent(WheelMoved{.x = dx, .y = dy});
  case DWE_UI_EV_FOCUS_LOST:
    return frame.handleEvent(InputFocusLost{});
  default:
    return false;
  }
}

std::uint32_t written(std::string_view text, char* out, std::uint32_t cap) {
  if (out != nullptr && text.size() <= cap) {
    std::memcpy(out, text.data(), text.size());
  }
  return static_cast<std::uint32_t>(text.size());
}

std::uint32_t writtenLines(std::span<const std::string> lines, char* out, std::uint32_t cap) {
  std::string joined;
  for (const std::string& line : lines) {
    if (!joined.empty()) {
      joined += '\n';
    }
    joined += line;
  }
  return written(joined, out, cap);
}

UiArguments argumentsOf(const dwe_ui_named_value* values, std::uint32_t count) {
  UiArguments arguments;
  for (const dwe_ui_named_value& value : std::span{values, values == nullptr ? 0U : count}) {
    arguments.insert_or_assign(std::string{viewOf(value.name)}, uiValueOf(value.value));
  }
  return arguments;
}

Result<UiAddon> addonOf(const dwe_ui_addon_desc& desc) {
  UiAddon addon{.folder = std::string{viewOf(desc.folder)},
                .id = std::string{viewOf(desc.id)},
                .name = std::string{viewOf(desc.name)},
                .version = std::string{viewOf(desc.version)},
                .uiApi = {.minimum = {.major = desc.ui_api.minimum.major,
                                      .minor = desc.ui_api.minimum.minor,
                                      .patch = desc.ui_api.minimum.patch},
                          .below = {.major = desc.ui_api.below.major,
                                    .minor = desc.ui_api.below.minor,
                                    .patch = desc.ui_api.below.patch}},
                .type = desc.type == 1 ? UiAddonType::Plugin : UiAddonType::Ui,
                .screens = {},
                .documents = {},
                .backend = {}};
  for (std::uint32_t at = 0; at < desc.screen_count; ++at) {
    auto document = AssetId::parse(viewOf(desc.screen_documents[at]));
    if (!document) {
      return std::unexpected{document.error()};
    }
    addon.screens.insert_or_assign(std::string{viewOf(desc.screen_names[at])}, *document);
  }
  for (std::uint32_t at = 0; at < desc.document_count; ++at) {
    auto document = AssetId::parse(viewOf(desc.documents[at]));
    if (!document) {
      return std::unexpected{document.error()};
    }
    addon.documents.push_back(std::move(*document));
  }
  return addon;
}

} // namespace dwe::ui::rmlui_table
