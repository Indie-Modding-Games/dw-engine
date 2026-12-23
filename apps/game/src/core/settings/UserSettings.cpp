#include "UserSettings.hpp"

#include <CoreLog.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <Platform.hpp>
#include <YamlReader.hpp>

#include <format>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <variant>

#include "UserSettingsFields.hpp"
#include "common.hpp"
#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

// The settings file in the game's user data folder (common.hpp).
constexpr std::string_view SettingsFileName = "settings.yaml";

struct FieldReader {
  assets::YamlReader& reader;
  const core::YamlNode& node;
  UserSettings& settings;

  void operator()(const SettingMember<std::string>& field) const {
    settingIn(settings, field) = reader.text(node);
  }
  void operator()(const SettingMember<bool>& field) const {
    settingIn(settings, field) = reader.boolean(node);
  }
  void operator()(const SettingMember<int>& field) const {
    settingIn(settings, field) = reader.integer<int>(node);
  }
  void operator()(const SettingMember<float>& field) const {
    settingIn(settings, field) = reader.number(node);
  }
};

std::optional<std::string> scalarText(const std::optional<std::string>& value) {
  return value;
}
std::optional<std::string> scalarText(const std::optional<bool>& value) {
  return value.transform([](bool on) { return std::string{on ? "true" : "false"}; });
}
std::optional<std::string> scalarText(const std::optional<int>& value) {
  return value.transform([](int number) { return std::to_string(number); });
}
std::optional<std::string> scalarText(const std::optional<float>& value) {
  return value.transform([](float number) { return std::format("{}", number); });
}

} // namespace

core::Result<UserSettings> parseUserSettings(std::string_view yaml) {
  auto tree = core::parseYaml(yaml);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  assets::YamlReader reader;
  UserSettings settings;
  if (!tree->isMapping()) {
    reader.fail(*tree, messages::UserSettingsWhat);
    return reader.finish(std::move(settings), messages::UserSettingsContext);
  }
  for (const UserSettingField& field : userSettingFields()) {
    if (const core::YamlNode* node = tree->find(field.key)) {
      std::visit(FieldReader{.reader = reader, .node = *node, .settings = settings}, field.member);
    }
  }
  return reader.finish(std::move(settings), messages::UserSettingsContext);
}

core::Result<std::string> formatUserSettings(const UserSettings& settings) {
  core::YamlNode root = core::YamlNode::mapping();
  for (const UserSettingField& field : userSettingFields()) {
    const std::optional<std::string> text = std::visit(
        [&settings](const auto& member) { return scalarText(settingIn(settings, member)); },
        field.member);
    if (text) {
      root.set(std::string{field.key}, core::YamlNode::scalar(*text));
    }
  }
  return core::emitYaml(root);
}

bool migrateDevOptions(UserSettings& settings) {
  AppSettings& app = settings.app;
  if (app.devOptionsMoved.value_or(false)) {
    return false;
  }
  app.devOptionsMoved = true;
  if (app.freeExploration.value_or(false)) {
    app.freeExploration = false;
  }
  if (app.devTools.value_or(false)) {
    app.devTools = false;
  }
  return true;
}

void markStylesTold(UserSettings& settings) {
  AppSettings& app = settings.app;
  if (!app.stylesTold) {
    app.stylesTold = !app.devOptionsMoved.value_or(false);
  }
}

std::optional<std::filesystem::path> userSettingsFile() {
  auto folder = platform::userDataFolder(UserDataOrganization, UserDataApplication);
  if (!folder) {
    core::logWarning(messages::NoUserSettingsFolder, folder.error().message);
    return std::nullopt;
  }
  return *folder / SettingsFileName;
}

UserSettings loadUserSettings(const std::filesystem::path& file) {
  std::error_code error;
  if (!std::filesystem::exists(file, error)) {
    return {};
  }
  std::ifstream stream{file, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  if (!stream) {
    core::logWarning(messages::CannotReadUserSettings, assets::pathText(file),
                     messages::CannotOpenFile);
    return {};
  }
  auto settings = parseUserSettings(text);
  if (!settings) {
    core::logWarning(messages::CannotReadUserSettings, assets::pathText(file),
                     settings.error().message);
    return {};
  }
  return std::move(*settings);
}

void saveUserSettings(const std::filesystem::path& file, const UserSettings& settings) {
  auto text = formatUserSettings(settings);
  if (!text) {
    core::logWarning(messages::CannotWriteUserSettings, assets::pathText(file),
                     text.error().message);
    return;
  }
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream << *text;
  if (!stream) {
    core::logWarning(messages::CannotWriteUserSettings, assets::pathText(file),
                     messages::CannotOpenFile);
  }
}

} // namespace dwe::app
