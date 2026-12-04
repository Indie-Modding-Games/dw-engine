#include "flow/new_game/NewGameInterview.hpp"

#include <dwe/session/map_head_lines.hpp>

#include <format>
#include <utility>

namespace dwe::app {

core::Result<std::unique_ptr<NewGameInterview>>
NewGameInterview::create(render::Renderer& renderer, ui::Ui& ui,
                         const assets::VirtualFileSystem& files, NewGameSceneRules rules,
                         game::story::SoundPort* sound,
                         const std::function<void(render::ModelRenderer&)>& prepareModels) {
  auto tables = session::readMapHeadLineTables(files);
  if (!tables) {
    return std::unexpected{tables.error()};
  }
  const auto table = tables->find(rules.lines);
  if (table == tables->end() || table->second.size() <= InterviewLastLine) {
    return core::fail(std::format("new game scene: MAPHEAD has no line table {} with the "
                                  "opening's lines",
                                  rules.lines));
  }
  auto scene = InterviewScene::create(renderer, files, rules, prepareModels);
  if (!scene) {
    return std::unexpected{scene.error()};
  }
  return std::unique_ptr<NewGameInterview>{new NewGameInterview(
      std::move(*scene), ui, std::move(rules), std::move(table->second), sound)};
}

NewGameInterview::NewGameInterview(InterviewScene scene, ui::Ui& ui, NewGameSceneRules rules,
                                   std::vector<std::string> lines, game::story::SoundPort* sound)
    : scene_(std::move(scene)), script_(ui, std::move(rules), std::move(lines), sound) {}

NewGameInterview::~NewGameInterview() {
  script_.close();
}

void NewGameInterview::tick(const input::InputState& input) {
  if (script_.advance()) {
    scene_.turn();
  }
  script_.run(input);
}

void NewGameInterview::update(double frameSeconds, rhi::Extent extent) {
  script_.publish();
  scene_.update(frameSeconds, extent);
}

} // namespace dwe::app
