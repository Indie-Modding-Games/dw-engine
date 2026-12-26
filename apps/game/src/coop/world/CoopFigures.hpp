#pragma once

#include <CoopProtocol.hpp>
#include <CoreMath.hpp>
#include <FigureStore.hpp>
#include <Figures.hpp>

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// A map's figures in a shared game: the host says where each one stands, and every game, the one
// that asked included, moves it when the host's change arrives.
namespace dwe::app {

struct CoopWorldView;

[[nodiscard]] game::coop::WorldEdit coopFigureMove(std::int32_t figure, glm::ivec2 point);
[[nodiscard]] game::coop::WorldEdit coopFiguresHome();
// Where a MapFigure edit sends its figure, in the original's x and z.
[[nodiscard]] glm::ivec2 coopFigurePoint(const game::coop::WorldEdit& edit);
// A MapFigure or a MapFiguresHome.
[[nodiscard]] bool isCoopFigureEdit(const game::coop::WorldEdit& edit);

// The map the figures of the map this game stands on belong to, and the one an edit there is told
// under: that one for a figure's, else the map itself.
[[nodiscard]] const std::string& coopFiguresMap(const CoopWorldView& view);
[[nodiscard]] const std::string& coopMapOf(const CoopWorldView& view,
                                           const game::coop::WorldEdit& edit);
// The edits of figures, and the rest, each in their order.
struct CoopSplitEdits {
  std::vector<game::coop::WorldEdit> figures;
  std::vector<game::coop::WorldEdit> others;
};
[[nodiscard]] CoopSplitEdits splitCoopEdits(std::span<const game::coop::WorldEdit> edits);

// A guest's question of where the figures of the map it stands on are: asked under the map they
// belong to, with the number of the one it stands on.
[[nodiscard]] game::coop::WorldEdit coopFiguresAsk(std::string_view standingOn);

// Every figure of the map, as edits that bring any other game's copy of it to the same places.
[[nodiscard]] std::vector<game::coop::WorldEdit>
coopFiguresNow(const game::field::Figures& figures);

// Whether the host lets a guest's edit move a figure: on the host's own map, to a free place; on
// another, by its `live` edits, to a point where no other figure stands.
[[nodiscard]] bool coopFigureMayMove(const game::field::Figures& figures,
                                     const game::coop::WorldEdit& edit);
[[nodiscard]] bool coopFigureMayMove(std::span<const game::coop::WorldEdit> live,
                                     const game::coop::WorldEdit& edit);

// Moves the figure on the map this game stands on; `atOnce` for what happened before it arrived.
void applyCoopFigureEdit(game::field::Figures& figures, const game::coop::WorldEdit& edit,
                         bool atOnce);
// Keeps the edits of a map this game is not on, for when it goes there.
void keepCoopFigureEdits(game::field::FigureStore* store, std::string_view mapId,
                         std::span<const game::coop::WorldEdit> edits);

} // namespace dwe::app
