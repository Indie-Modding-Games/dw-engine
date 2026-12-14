#pragma once

namespace dwe::session {
class GameSession;
class MedalsAdapter;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::app {

// The medal grid's medals: every medal of data/medals in the table's order, with its name, lines,
// picture, whether a pack added it and how far each of its award conditions is (`progress`:
// kind=done/goal, comma separated; empty for a base medal).
void publishMedalGrid(ui::Ui& ui, const session::MedalsAdapter* medals,
                      const session::GameSession* session);
// Which of them the player holds, as 0 or 1 in the same order.
void publishMedalsHeld(ui::Ui& ui, const session::MedalsAdapter* medals);

} // namespace dwe::app
