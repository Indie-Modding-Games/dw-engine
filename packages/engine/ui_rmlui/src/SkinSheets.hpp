#pragma once

#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/StyleSheetContainer.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace dwe::ui {

// The style files read so far, each parsed once: most screens share the skin's theme file.
class StyleFiles {
public:
  // Null when unreadable.
  const Rml::SharedPtr<Rml::StyleSheetContainer>& read(const std::string& path) {
    const auto [entry, added] = files_.try_emplace(path);
    if (added) {
      entry->second = Rml::Factory::InstanceStyleSheetFile(path);
    }
    return entry->second;
  }

private:
  std::map<std::string, Rml::SharedPtr<Rml::StyleSheetContainer>> files_;
};

struct ScreenSheet {
  Rml::SharedPtr<Rml::StyleSheetContainer> sheet;
  std::vector<std::string> paths;
};

// What a skin's look was built into, for as long as it is in use.
struct SkinSheets {
  Rml::SharedPtr<Rml::StyleSheetContainer> sprites;
  std::map<std::string, ScreenSheet, std::less<>> screens;
  StyleFiles files;
};

} // namespace dwe::ui
