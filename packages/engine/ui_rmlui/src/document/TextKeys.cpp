#include "document/TextKeys.hpp"

#include <UiBackend.hpp>
#include <UiDocumentNames.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/StringUtilities.h>

#include <cstddef>
#include <format>
#include <utility>

#include "BackendMessages.hpp"
#include "fonts/BidiRuns.hpp"

namespace dwe::ui {

std::string_view trimmed(std::string_view text) {
  constexpr std::string_view Blanks = " \t";
  const std::size_t first = text.find_first_not_of(Blanks);
  if (first == std::string_view::npos) {
    return {};
  }
  return text.substr(first, text.find_last_not_of(Blanks) - first + 1);
}

void applyTextKeys(Rml::Element& root, const HostText& texts) {
  if (const Rml::Variant* key = root.GetAttribute(Rml::String{TextKeyAttribute})) {
    root.SetInnerRML(Rml::StringUtilities::EncodeRml(texts.text(key->Get<Rml::String>())));
  }
  for (int i = 0; i < root.GetNumChildren(); ++i) {
    applyTextKeys(*root.GetChild(i), texts);
  }
}

void applyLanguage(Rml::Element& document, const HostText& texts) {
  applyTextKeys(document, texts);
  if (document.GetAttribute<Rml::String>("lang", "") != texts.language()) {
    document.SetAttribute("lang", Rml::String{texts.language()});
  }
  const bool rightToLeft = isRightToLeftLanguage(texts.language());
  if (rightToLeft && document.GetAttribute<Rml::String>("dir", "") != "rtl") {
    document.SetAttribute("dir", Rml::String{"rtl"});
  } else if (!rightToLeft && document.HasAttribute("dir")) {
    document.RemoveAttribute("dir");
  }
  document.SetClass(Rml::String{MenuArtClass}, texts.language() == MenuArtLanguage);
}

} // namespace dwe::ui
