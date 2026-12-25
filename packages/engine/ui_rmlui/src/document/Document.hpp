#pragma once

#include <SplitPlacement.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/StyleSheetContainer.h>

#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>

#include "safe_area/SafeAreaLayout.hpp"

namespace dwe::ui {

class ScriptedDocument;

// A document the UI loaded, by the name it knows it by.
struct Document {
  ScriptedDocument* element = nullptr;
  // The document shown, and the screen's own one, which a skin may replace.
  AssetId asset;
  AssetId screenAsset;
  // The document's own style sheet, under the skin's.
  Rml::SharedPtr<Rml::StyleSheetContainer> ownSheet;
  std::string path;
  // What the document and its skin's look were read from, and what they held, for hot reload.
  std::map<std::string, std::size_t> documentFiles;
  std::map<std::string, std::size_t> files;
  std::optional<Placement> placement;
  SafeAreaPlacement safeArea{};
};

using DocumentMap = std::map<std::string, Document, std::less<>>;

} // namespace dwe::ui
