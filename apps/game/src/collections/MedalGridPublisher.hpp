#pragma once

#include <cstddef>
#include <vector>

namespace dwe::assets {
struct MedalTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
class MedalsAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// The medals of the table the grid shows, by their place in it: all but those of a game option
// (assets::MedalEntry::option) whose setting is off.
[[nodiscard]] std::vector<std::size_t> offeredMedals(const assets::MedalTable& table,
                                                     const ui::Ui& ui);
// The medal grid's medals: every offered medal of data/medals in the table's order, with its
// name, lines, picture, whether a pack added it and how far each of its award conditions is
// (`progress`: kind=done/goal, comma separated; empty for a base medal).
void publishMedalGrid(ui::Ui& ui, const session::MedalsAdapter* medals,
                      const session::GameSession* session);
// Which of them the player holds, as 0 or 1 in the same order.
void publishMedalsHeld(ui::Ui& ui, const session::MedalsAdapter* medals);

} // namespace dwe::app
