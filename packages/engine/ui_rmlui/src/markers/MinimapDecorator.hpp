#pragma once

#include <UiBackend.hpp>
#include <UiHostLog.hpp>
#include <UiHostText.hpp>
#include <UiMinimap.hpp>

#include <RmlUi/Core/ElementDocument.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "minimap_disc.hpp"
#include "rml_interfaces.hpp"
#include "whole_words.hpp"

namespace dwe::ui {

// The map the minimap shows: its layout, the generated image's source (with the prefix), the text
// key of its name and how far it sees, in world units from the disc's centre to its rim.
struct MinimapShown {
  MinimapLayout layout;
  std::string source;
  std::string mapNameKey;
  float viewRadius = MinimapMinViewRadius;
};

// The round minimap's decorator (`decorator: minimap-disc`) and the map it shows. Registered once
// RmlUi starts (its property parsers are RmlUi's), it outlives Rml::Shutdown.
class MinimapDecorator {
public:
  explicit MinimapDecorator(const HostLog& log) : log_{&log} {}
  ~MinimapDecorator() = default;
  MinimapDecorator(const MinimapDecorator&) = delete;
  MinimapDecorator& operator=(const MinimapDecorator&) = delete;
  MinimapDecorator(MinimapDecorator&&) = delete;
  MinimapDecorator& operator=(MinimapDecorator&&) = delete;

  void install();
  // The images of the player's marker, the enemies' dots and the items' marks.
  static void addMarkerImages(TextureSources& sources);
  // Shows a map's minimap in place of the one shown; a map without a walkable cell shows none.
  void show(const MinimapGrid& grid, std::string_view mapNameKey, TextureSources& sources);
  // Writes the map's name in a document's name element, if it has one.
  void showName(Rml::ElementDocument& document, const HostText& texts,
                WholeWords& wholeWords) const;
  // Centres the disc on the player.
  void follow(const MinimapMarker& player);
  [[nodiscard]] const MinimapShown* shown() const { return shown_ ? &*shown_ : nullptr; }

private:
  const HostLog* log_;
  MinimapDiscState disc_;
  std::unique_ptr<MinimapDiscInstancer> instancer_;
  std::optional<MinimapShown> shown_;
  int generation_ = 0;
};

} // namespace dwe::ui
