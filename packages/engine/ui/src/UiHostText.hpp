#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// A placeholder of a text and the value it takes: {name} in the text becomes value.
struct TextArgument {
  std::string_view name;
  std::string value;
};

// The player's texts: a text by key in the current language, the languages and their case rules.
class HostText {
public:
  HostText() = default;
  HostText(const HostText&) = delete;
  HostText& operator=(const HostText&) = delete;
  HostText(HostText&&) = delete;
  HostText& operator=(HostText&&) = delete;
  virtual ~HostText() = default;

  // The text of a key with its placeholders filled; the key itself when the language lacks it.
  [[nodiscard]] virtual std::string text(std::string_view key,
                                         std::span<const TextArgument> arguments) const = 0;
  [[nodiscard]] std::string text(std::string_view key) const { return text(key, {}); }
  // The language of the texts the UI shows, and the ones the player can choose.
  [[nodiscard]] virtual std::string_view language() const = 0;
  [[nodiscard]] virtual std::vector<std::string> languages() const = 0;
  // The language of the texts the game is showing now; empty before the game has any.
  [[nodiscard]] virtual std::string languageInUse() const = 0;
  // A text in capitals or small letters by the rules of a language.
  [[nodiscard]] virtual std::string upperCase(std::string_view text,
                                              std::string_view language) const = 0;
  [[nodiscard]] virtual std::string lowerCase(std::string_view text,
                                              std::string_view language) const = 0;
  // A number as the texts write it.
  [[nodiscard]] virtual std::string numberText(double value) const = 0;
};

} // namespace dwe::ui
