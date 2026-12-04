#pragma once

#include <dwe/assets/map_document.hpp>
#include <dwe/assets/map_images.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/render/map_scene.hpp>
#include <dwe/signs/map_signs.hpp>

#include <string>

namespace dwe::app {

struct FieldCore;

struct FieldSignsState {
  explicit FieldSignsState(const assets::VirtualFileSystem& files) : signs{files} {}
  signs::MapSigns signs;
  // The map shown as its files have it, its sprites, and the key of the signs painted into it.
  std::string signsMap;
  assets::MapImages signsOriginal;
  assets::MapObjects signsObjects;
  std::string signsKey;
  bool translatedSigns = true;
};

class FieldSigns {
public:
  FieldSigns(FieldCore& core, FieldSignsState& state) : core_(core), state_(state) {}
  // Whether the signs painted in the maps are written in the player's language (the pause menu's
  // "Translated signs"; apps/docs/modules/engine/signs.md). The map shown follows at the next tick.
  void setTranslatedSigns(bool translated) { state_.translatedSigns = translated; }
  // The map's signs: what the language and the option want now, painted into `images` (copies of
  // signsOriginal_), and the map shown brought to it when they change.
  [[nodiscard]] std::string signsKey() const;
  void paintSigns(assets::MapImages& images);
  void followSigns();
  // A map entered: its signs as the packs paint them kept, and painted into `scene`'s images.
  void enterSigns(const std::string& mapId, render::MapSceneData& scene);

private:
  FieldCore& core_;
  FieldSignsState& state_;
};

} // namespace dwe::app
