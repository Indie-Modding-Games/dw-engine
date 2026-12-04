#pragma once

#include <LoadReport.hpp>
#include <dwe/content/game_content.hpp>

namespace dwe::app {

// Notes in the load report what the content mount left out (D11): the mods that did not mount or
// failed the mods' check, the UI addon archives that give no addon, the installed species and
// edges left out, and the mods' map spawns whose species is missing. With essentials, also the
// species the base game needs (essentialSpecies), which reads the game's own rules, maps and story.
void reportMount(const content::GameContent& content, modules::LoadReport& report,
                 bool withEssentials);

} // namespace dwe::app
