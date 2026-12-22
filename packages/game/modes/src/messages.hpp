#pragma once

#include <string_view>

// The error and log messages of the game modes, as std::format templates for core::formatMessage.
namespace dwe::game::modes::messages {

inline constexpr std::string_view ModeText = "a game mode";
// The manifest's id is not its folder's (the id, the folder).
inline constexpr std::string_view ModeIdNotFolder = "the mode's id '{}' must be its folder's, '{}'";
inline constexpr std::string_view ModeBadId =
    "'{}' is not a mode id: a-z, 0-9 and '_', starting with a letter";
inline constexpr std::string_view ModeEmptyText = "the text is empty";
// `ruleset` is not among `rulesets` (the ruleset).
inline constexpr std::string_view ModeRulesetNotListed =
    "the ruleset '{}' must also be one of rulesets";
inline constexpr std::string_view ModeOptionsNotMapping =
    "options must be a mapping of option names to values";
inline constexpr std::string_view ModeBadOption =
    "'{}' is not an option name: a-z, 0-9 and '_', starting with a letter";
inline constexpr std::string_view ModeOptionNotScalar =
    "the option '{}' must be fixed to one value";
inline constexpr std::string_view ModeRulesetTwice = "the ruleset '{}' is listed twice";
inline constexpr std::string_view ModeBadBattle = "'{}' is no battle system (classic or folder)";
inline constexpr std::string_view ModeBattleTwice = "the battle system '{}' is listed twice";
inline constexpr std::string_view ModeBattleNotListed =
    "the mode's battle system '{}' is not one of its battles";
inline constexpr std::string_view ModeBadEntry =
    "'{}' is not an entry: field, or a screen's name (a-z, 0-9 and '_', starting with a letter)";
// A mode names a ruleset no pack has (the mode, the ruleset).
inline constexpr std::string_view ModeNoRuleset = "mode '{}': no pack has the ruleset '{}'";
// A mode left out of the catalog (the mode, the reason).
inline constexpr std::string_view ModeSkipped = "modes: the mode '{}' is left out: {}";
inline constexpr std::string_view ModesFound = "modes: {} game modes ({})";

} // namespace dwe::game::modes::messages
