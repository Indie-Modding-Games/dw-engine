#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

#include "UserSettings.hpp"

namespace dwe::app {

// A setting of settings.yaml: its key and the UserSettings field it fills, by the field's type.
using UserSettingMember =
    std::variant<std::optional<std::string> UserSettings::*, std::optional<bool> UserSettings::*,
                 std::optional<int> UserSettings::*, std::optional<float> UserSettings::*>;

struct UserSettingField {
  std::string_view key;
  UserSettingMember member;
};

// Every setting of the file, in the order the file writes them.
[[nodiscard]] std::span<const UserSettingField> userSettingFields();

} // namespace dwe::app
