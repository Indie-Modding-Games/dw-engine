#pragma once

#include <UiHostTables.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// A placeholder of a text and the value it takes: {name} in the text becomes value. Both are
// borrowed for the call.
struct TextArgument {
  std::string_view name;
  std::string_view value;
};

// The player's texts over the host's text table: a text by key in the current language, the
// languages and their case rules.
class HostText {
public:
  explicit HostText(const HostTables& host) : host_{&host} {}

  // The text of a key with its placeholders filled; the key itself when the language lacks it.
  [[nodiscard]] std::string text(std::string_view key,
                                 std::span<const TextArgument> arguments) const;
  [[nodiscard]] std::string text(std::string_view key) const { return text(key, {}); }
  // The language of the texts the UI shows, and the ones the player can choose.
  [[nodiscard]] std::string_view language() const;
  [[nodiscard]] std::vector<std::string> languages() const;
  // The language of the texts the game is showing now; empty before the game has any.
  [[nodiscard]] std::string languageInUse() const;
  // A text in capitals or small letters by the rules of a language.
  [[nodiscard]] std::string upperCase(std::string_view text, std::string_view language) const;
  [[nodiscard]] std::string lowerCase(std::string_view text, std::string_view language) const;
  // A number as the texts write it.
  [[nodiscard]] std::string numberText(double value) const;

private:
  const HostTables* host_;
};

} // namespace dwe::ui
