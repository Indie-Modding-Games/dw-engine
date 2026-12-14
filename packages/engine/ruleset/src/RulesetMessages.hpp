#pragma once

#include <CoreMessage.hpp>

#include <string_view>

namespace dwe::ruleset::messages {

using core::formatMessage;

// The error messages of the ruleset module, as std::format templates for core::formatMessage.

// Where a problem is.
inline constexpr std::string_view InFile = "{}: {}";
inline constexpr std::string_view AtNode = "{}: line {}, column {}: {}";
inline constexpr std::string_view AtPath = "{}.{}: {}";
inline constexpr std::string_view TunedValue = "{}.{} = {}: {}";

// Names and documents.
inline constexpr std::string_view BadName =
    "{} '{}' must be lowercase letters, digits and underscores";
inline constexpr std::string_view NotInPacks = "{} {} is in no pack";
inline constexpr std::string_view NoSection = "ruleset {} has no section '{}'";
inline constexpr std::string_view NoKey = "there is no '{}'";

// The manifest.
inline constexpr std::string_view RulesetIdText = "ruleset id";
inline constexpr std::string_view RulesetText = "ruleset";
inline constexpr std::string_view SectionText = "section";
inline constexpr std::string_view TableRoleText = "table role";
inline constexpr std::string_view ManifestText = "a ruleset manifest";
inline constexpr std::string_view WrongId = "the id must be '{}', the name of the ruleset's folder";
inline constexpr std::string_view BadExtends =
    "extends must name a ruleset: lowercase letters, digits and underscores";
inline constexpr std::string_view TablesNotMapping =
    "tables must be a mapping of a role to an asset id";
inline constexpr std::string_view BadTable = "table {}: {}";
inline constexpr std::string_view MissingTable = "table {}: {} is in no pack";
inline constexpr std::string_view BadSection =
    "section '{}' must be lowercase letters, digits and underscores, and not "
    "'{}'";
inline constexpr std::string_view RepeatedSection = "section '{}' is listed twice";
inline constexpr std::string_view SectionsFromNotMapping =
    "sections_from must be a mapping of a section to the ruleset whose folder has its file";
inline constexpr std::string_view BadSectionOwner =
    "sections_from: section '{}' must name a ruleset: lowercase letters, digits and underscores";
inline constexpr std::string_view BadScript =
    "script '{}' must be a .lua file of the ruleset's folder";
inline constexpr std::string_view MissingScript = "script '{}' is in no pack";
inline constexpr std::string_view ExtendsCycle = "ruleset {} extends itself through {}";
inline constexpr std::string_view ExtendsTooDeep =
    "ruleset {}: more than {} rulesets extend each other";

// Patches.
inline constexpr std::string_view PatchWithoutBase =
    "section patch '{}': no ruleset of the chain defines the section";
inline constexpr std::string_view BadPatchRole =
    "table patch '{}': only the digimon, raise, moves, items and item_effects tables take patches";
inline constexpr std::string_view PatchNotMapping =
    "a table patch is a mapping of a table's sections to lists of rows";
inline constexpr std::string_view PatchUnknownSection =
    "'{}' is not a section of entries of the {} table";
inline constexpr std::string_view PatchRowsNotList = "a patched section is a list of rows";
inline constexpr std::string_view PatchRowWithoutKey = "a patch row names its entry with '{}'";
inline constexpr std::string_view PatchRowIndex = "a patch row cannot change an entry's index";
inline constexpr std::string_view PatchUnknownEntry = "the {1} table has no entry '{0}'";
inline constexpr std::string_view PatchedFile = "{} (patched by {})";
inline constexpr std::string_view PatchedNotSaved =
    "section '{}' is patched by a ruleset: change its patch file instead";

// The clock section.
inline constexpr std::string_view ClockSectionText = "the clock section";
inline constexpr std::string_view NotPositive = "{} must be more than zero";
inline constexpr std::string_view OutOfRange = "{} must be 0 to {}";

// Quirks.
inline constexpr std::string_view QuirksText = "quirks";

// Values and section files.
inline constexpr std::string_view NotOneLine = "the value does not fit on one line: {}";
inline constexpr std::string_view ShapeChanged =
    "{}: only values can be written back in place, not a change of shape";
inline constexpr std::string_view NotInPlace =
    "{}: the value at line {} is not on one line of the file";
inline constexpr std::string_view NotOnDisk =
    "{} is not a file on disk (an archived pack cannot be written)";
inline constexpr std::string_view WriteFailed = "could not write {}";
inline constexpr std::string_view RootPath = "(root)";

// Strategies.
inline constexpr std::string_view MissingStrategy = "{} is missing";
inline constexpr std::string_view StrategyNotName = "{} must name a {}";
inline constexpr std::string_view UnknownStrategy = "unknown {} '{}'; known: {}";
inline constexpr std::string_view NameSeparator = ", ";

} // namespace dwe::ruleset::messages
