#pragma once

#include <AnimationPlayer.hpp>
#include <CharacterModel.hpp>
#include <ModelData.hpp>
#include <RaiseTable.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

#include "figures/FigureTexture.hpp"

namespace dwe::app {

// A separate menu instance: loading and posing it never touches the field actor. The original poses
// the partner in the first frame of its idle (game_menu.c: renderDigiviceEntity); here it plays a
// clip the game picks (the status page: its idle, or the gesture of its need).
class PartnerPortrait {
public:
  static core::Result<std::unique_ptr<PartnerPortrait>> create(render::Renderer& renderer);
  // `scale` is the species' size in the field (a ruleset's species patches: field_scale). With the
  // partner's animations, a clip the model lacks plays the nearest it has, as on the field.
  core::Result<void> load(const assets::VirtualFileSystem& files, std::string_view species,
                          const assets::RaiseRow& raise, float scale = 1.0F,
                          const assets::CharacterModel* partnerClips = nullptr);
  // Its texture and models (the graphics options' texture filter: applyTextureFilter).
  [[nodiscard]] auto& figure(this auto& self) { return *self.figure_; }
  // Plays this clip (an original animation id) from now on, from its start when it changes; a clip
  // the model lacks plays its idle. A clip that does not repeat starts again once it ends.
  void play(std::uint32_t clip);
  // Moves the clip on by these seconds and draws the model.
  render::TextureScene scene(double seconds = 0.0);
  void clear();

private:
  explicit PartnerPortrait(std::unique_ptr<FigureTexture> figure);

  // The model's data outlives the player that poses it and the figure's model.
  std::unique_ptr<assets::ModelData> data_;
  std::optional<animation::AnimationPlayer> pose_;
  std::unique_ptr<FigureTexture> figure_;
  std::uint32_t clip_ = 0;
  glm::mat4 world_{1.F};
  std::vector<glm::mat4> joints_;
};

} // namespace dwe::app
