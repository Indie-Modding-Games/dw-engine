#pragma once

#include <dwe/ui/ui.hpp>

#include <algorithm>
#include <concepts>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>

namespace dwe::routing {

// Turns the value a document sends with a command into the handler's argument, or rejects it.
template <class C>
concept ArgumentConverter = requires(const ui::UiValue& value) {
  typename C::Output;
  { C::convert(value) } -> std::same_as<std::optional<typename C::Output>>;
};

template <ArgumentConverter Converter>
struct AsPart {};

template <ArgumentConverter Converter>
inline constexpr AsPart<Converter> as{};

template <class T>
struct NamedValue {
  std::string_view name;
  T value;
};

// The value whose name is the command's text: "confirm" -> MenuAction::Confirm.
template <const auto& Names>
struct NamedValues {
  using Output = std::remove_cvref_t<decltype(Names.front().value)>;

  static std::optional<Output> convert(const ui::UiValue& value) {
    const auto* text = std::get_if<std::string>(&value);
    if (text == nullptr) {
      return std::nullopt;
    }
    const auto found = std::ranges::find(Names, std::string_view{*text}, &NamedValue<Output>::name);
    return found != Names.end() ? std::optional{found->value} : std::nullopt;
  }
};

// The value itself when the document sent one of that kind: a bool, a number (double) or a text.
template <class T>
struct ValueOf {
  using Output = T;

  static std::optional<Output> convert(const ui::UiValue& value) {
    const T* kept = std::get_if<T>(&value);
    return kept != nullptr ? std::optional{*kept} : std::nullopt;
  }
};

} // namespace dwe::routing
