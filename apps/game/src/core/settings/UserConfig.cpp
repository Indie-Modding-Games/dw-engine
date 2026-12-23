#include "core/settings/UserConfig.hpp"

#include <system_error>

namespace dwe::app {

UserConfig UserConfig::read(const Options& options, bool kept) {
  UserConfig config;
  config.file = kept ? userSettingsFile() : std::nullopt;
  config.settings = config.file ? loadUserSettings(*config.file) : UserSettings{};
  markStylesTold(config.settings);
  if (std::error_code missing; config.file && std::filesystem::exists(*config.file, missing) &&
                               migrateDevOptions(config.settings)) {
    config.save();
  }
  config.display = startDisplay(options.fullscreen, options.vsync, config.settings);
  return config;
}

UserConfig UserConfig::readOnly(const Options& options, const std::filesystem::path& file) {
  UserConfig config;
  config.settings = loadUserSettings(file);
  config.display = startDisplay(options.fullscreen, options.vsync, config.settings);
  return config;
}

void UserConfig::save() const {
  if (file) {
    saveUserSettings(*file, settings);
  }
}

} // namespace dwe::app
