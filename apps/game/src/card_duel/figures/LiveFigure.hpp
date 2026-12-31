#pragma once

#include <CoreError.hpp>
#include <FigureActing.hpp>
#include <ModelData.hpp>
#include <Renderer.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "card_duel/CardDuelActors.hpp"
#include "card_duel/figures/FigureGeometry.hpp"
#include "card_duel/figures/FigureStage.hpp"

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

// One creature of a duel table that acts, drawn under the light of its table.
class LiveFigure {
public:
  static core::Result<std::unique_ptr<LiveFigure>>
  create(render::Renderer& renderer, const std::function<void(render::ModelRenderer&)>& prepare);

  // Puts the creature of a side on the table; `creature` may be null (a plain body).
  core::Result<void> load(const assets::VirtualFileSystem& files,
                          const game::card_duel::FigureTable& table, std::size_t side,
                          const game::card_duel::FigureCreature* creature, std::uint32_t seed);
  void unload();

  [[nodiscard]] animation::FigureActing* acting() { return acting_ ? &*acting_ : nullptr; }
  [[nodiscard]] const glm::vec4& region() const { return region_; }
  [[nodiscard]] FigureStage& stage() { return *stage_; }
  // Moves it on and adds what draws it.
  void draw(double seconds, std::vector<render::TextureScene>& scenes);

private:
  explicit LiveFigure(std::unique_ptr<FigureStage> stage) : stage_{std::move(stage)} {}
  void keepInside();
  void blink();

  std::unique_ptr<FigureStage> stage_;
  std::unique_ptr<assets::ModelData> data_;
  std::optional<animation::FigureActing> acting_;
  std::optional<game::card_duel::FigureEyelids> eyelids_;
  std::vector<std::size_t> eyeImages_;
  animation::Eyelids lids_ = animation::Eyelids::Open;
  game::card_duel::FigureTable table_;
  std::size_t side_ = 0;
  glm::vec4 region_{0.0F};
  FigureReach rest_;
  std::vector<glm::vec3> points_;
};

} // namespace dwe::app
