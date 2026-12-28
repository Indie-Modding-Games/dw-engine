#pragma once

#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapSigns.hpp>
#include <RenderMapScene.hpp>
#include <SignWords.hpp>
#include <VirtualFileSystem.hpp>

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
  // The words of the renewed map shown, and what they are written on.
  signs::SignOverlay words;
  signs::WordsGround wordsGround;
};

class FieldSigns {
public:
  FieldSigns(FieldCore& core, FieldSignsState& state) : core_(core), state_(state) {}
  // Whether the signs painted in the maps are written in the player's language (the pause menu's
  // "Translated signs"; docs/modules/engine/signs.md). The map shown follows at the next tick.
  void setTranslatedSigns(bool translated) { state_.translatedSigns = translated; }
  // The map's signs: what the language and the option want now, painted into `images` (copies of
  // signsOriginal_), and the map shown brought to it when they change.
  [[nodiscard]] std::string signsKey() const;
  void paintSigns(assets::MapImages& images);
  void followSigns();
  // The words over a renewed map, in the player's language whatever the option says: its pictures
  // have none of their own.
  [[nodiscard]] assets::Image paintWords();
  // A map entered: its signs as the packs paint them kept, and painted into `scene`'s images.
  void enterSigns(const std::string& mapId, render::MapSceneData& scene);

private:
  FieldCore& core_;
  FieldSignsState& state_;
};

} // namespace dwe::app
