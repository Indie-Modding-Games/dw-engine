#pragma once

#include <UiBackend.hpp>
#include <UiHostText.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/Element.h>

#include <optional>
#include <string_view>

namespace dwe::ui {

// The handler a shown document gets when the language changes.
inline constexpr std::string_view LanguageHandler = "on_language";

// A text without the blanks around it: the original pads map names to centre them in its box.
[[nodiscard]] std::string_view trimmed(std::string_view text);

// Gives every element under root with a TextKeyAttribute the text of its key.
void applyTextKeys(Rml::Element& root, const HostText& texts);

// The texts, the lang attribute and the menu art class of a document in the catalog's language.
void applyLanguage(Rml::Element& document, const HostText& texts);

} // namespace dwe::ui
