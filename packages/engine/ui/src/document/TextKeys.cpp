#include "document/TextKeys.hpp"

#include <dwe/ui/ui.hpp>

#include <RmlUi/Core/StringUtilities.h>

#include <cstddef>
#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {

std::string_view trimmed(std::string_view text) {
  constexpr std::string_view Blanks = " \t";
  const std::size_t first = text.find_first_not_of(Blanks);
  if (first == std::string_view::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(Blanks) - first + 1);
}

void applyTextKeys(Rml::Element& root, const localization::Catalog& texts) {
  if (const Rml::Variant* key = root.GetAttribute(Rml::String{TextKeyAttribute})) {
    root.SetInnerRML(Rml::StringUtilities::EncodeRml(texts.text(key->Get<Rml::String>())));
  }
  for (int i = 0; i < root.GetNumChildren(); ++i) {
    applyTextKeys(*root.GetChild(i), texts);
  }
}

void applyLanguage(Rml::Element& document, const localization::Catalog& texts) {
  applyTextKeys(document, texts);
  if (document.GetAttribute<Rml::String>("lang", "") != texts.language()) {
    document.SetAttribute("lang", texts.language());
  }
  document.SetClass(Rml::String{MenuArtClass}, texts.language() == MenuArtLanguage);
}

core::Result<void> UiTexts::load(const UiDesc& desc) {
  if (desc.texts != nullptr) {
    catalog = desc.texts;
    return {};
  }
  auto loaded = localization::Catalog::load(*desc.files, localization::FallbackLanguage);
  if (!loaded) {
    return core::fail(std::format(messages::NoTexts, loaded.error().message));
  }
  own = std::move(*loaded);
  catalog = &*own;
  return {};
}

} // namespace dwe::ui
