#pragma once

#include <Battle.hpp>
#include <BattleCombatant.hpp>
#include <TournamentMatchShow.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
struct ModelData;
} // namespace dwe::assets

namespace dwe::app {

// The first `count` letters (UTF-8 characters) of `text`, as an arena's intro spells a name.
[[nodiscard]] std::string firstLetters(std::string_view text, std::int32_t count);
[[nodiscard]] std::int32_t letterCount(std::string_view text);

// An arena intro's fighter (std_main.c: STD_runIntro, vs_intro.c: VS__runIntro): it starts at
// `start`, `walkIn` back from where the match starts, and ends posed in its first technique's clip.
[[nodiscard]] game::tournament::IntroFighter introFighterOf(const game::battle::Combatant& fighter,
                                                            std::string_view name,
                                                            game::tournament::ArenaPoint start,
                                                            std::int32_t yaw, std::int32_t walkIn,
                                                            const assets::ModelData* model);

// STD_setupMoveExecution: whether the fighter's technique started since `last` (its attack frame
// seen last, kept up to date) and may take the arena's camera; the flattened fighter's shot never
// does (STD_startQueuedMove skips it).
[[nodiscard]] bool techniqueStarted(const game::battle::Fighter& fighter,
                                    const game::battle::Battle& fight,
                                    std::optional<std::int32_t>& last);

} // namespace dwe::app
