#include "document/ScriptBridge.hpp"

#include <dwe/ui/prompts.hpp>

#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "UiCore.hpp"

namespace dwe::ui {
namespace {

// The commands and reports the documents send and the settings they read.
void bindMessages(ScriptHost& host, UiCore& ui) {
  host.send = [&ui](UiCommand command) { return ui.queue.send(std::move(command)); };
  host.addonCommand = [&ui](std::string_view name) {
    return ui.addons.commandFilter && ui.addons.commandFilter(name);
  };
  host.report = [&ui](UiCommand command) { return ui.queue.report(std::move(command)); };
  host.setting = [&ui](std::string_view name) { return ui.settings.value(name); };
  host.cue = [&ui](std::string_view name) { return ui.queue.cueNamed(name); };
}

// The texts, the prompts of the device in use and the skins.
void bindLook(ScriptHost& host, UiCore& ui) {
  host.prompt = [&ui](std::string_view action) -> std::string {
    return promptLabel(ui.menu.actionMap(), ui.menu.device, ui.menu.family, action,
                       *ui.texts.catalog);
  };
  host.glyph = [&ui](std::string_view action) -> PromptGlyph {
    return promptGlyph(ui.menu.actionMap(), ui.menu.device, ui.menu.family, action,
                       *ui.texts.catalog);
  };
  host.text = [&ui](std::string_view key, std::span<const localization::TextArgument> arguments) {
    return ui.texts.catalog->text(key, arguments);
  };
  host.languages = [&ui]() {
    return std::vector<std::string>{ui.texts.catalog->languages().begin(),
                                    ui.texts.catalog->languages().end()};
  };
  host.skins = [&ui]() { return ui.look.skins.offered(); };
  host.skinNameKey = [&ui](std::string_view id) -> std::string {
    const Skin* skin = ui.look.skins.find(id);
    return skin != nullptr ? skin->nameKey : std::string{};
  };
  host.layout = [&ui](std::string_view screen, std::string_view option) {
    return ui.look.styler.layoutOption(screen, option);
  };
  host.device = [&ui]() -> std::string {
    return ui.menu.device == input::DeviceKind::Gamepad ? "gamepad" : "keyboard_mouse";
  };
  host.gamepadFamily = [&ui]() { return std::string{gamepadFamilyName(ui.menu.family)}; };
}

// The documents a script shows and hides.
void bindDocuments(ScriptHost& host, UiCore& ui) {
  host.show = [&ui](std::string_view name, bool modal, const UiArguments& arguments) {
    showScreen(ui, name, modal, arguments);
  };
  host.hide = [&ui](std::string_view name) { ui.documents.hide(name); };
  host.isVisible = [&ui](std::string_view name) { return ui.documents.isVisible(name); };
}

} // namespace

ScriptHost scriptHostOf(UiCore& ui) {
  ScriptHost host;
  bindMessages(host, ui);
  bindLook(host, ui);
  bindDocuments(host, ui);
  return host;
}

} // namespace dwe::ui
