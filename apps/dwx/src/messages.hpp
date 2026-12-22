#pragma once

#include <string_view>

// The messages of dwx. Templates take their arguments in the order of their placeholders.
namespace dwe::dwx::messages {

// dwx validate: a translation that differs from the reference language (assets::checkTranslations).
inline constexpr std::string_view TranslationProblem = "the translation {} {}";

// dwx extract: the card game's disc of a version whose tables are not located yet.
inline constexpr std::string_view CardDiscVersion =
    "the card game's {} release is not supported yet; only the US release can be extracted";

// dwx extract: the engine cannot mount the pack just written, or open one of its assets.
inline constexpr std::string_view EngineCheckFailed = "engine check failed: {}";

// dwx extract --cache: the dev cache of extracted discs.
inline constexpr std::string_view CacheExtracting =
    "dev cache: extracting {} into {} (extractor version {}); the first time for a disc this takes a few minutes and "
    "about 1.5 GB for the whole game";
inline constexpr std::string_view CacheCardDisc =
    "dev cache: it holds the first game's disc only; extract the card game's disc with dwx extract";
inline constexpr std::string_view CacheWritten = "dev cache: {} written (extractor version {})";
inline constexpr std::string_view CacheIncompleteEntry =
    "dev cache: {} is not a complete entry (a link, a file or a folder without its record); extracting it again";
inline constexpr std::string_view CacheCannotSync = "dev cache: cannot flush {} to the disk";
inline constexpr std::string_view CacheReady = "dev cache: {} is ready (extractor version {})";
inline constexpr std::string_view CacheRemovedStale =
    "dev cache: removed {}, made by an older extractor version";
inline constexpr std::string_view CacheOldPartials =
    "dev cache: temporary folders older than {} h, left by stopped extractions; delete them by hand while no "
    "extraction is running: {}";
inline constexpr std::string_view CacheRecordComment =
    "Written by dwx extract --cache: the disc and the extractor "
    "version of this entry.";
inline constexpr std::string_view CacheCannotCreate = "cannot create {}: {}";
inline constexpr std::string_view CacheCannotList = "cannot list {}: {}";
inline constexpr std::string_view CacheCannotWrite = "cannot write {}";
inline constexpr std::string_view CacheCannotRename = "cannot move {} to {}: {}";
inline constexpr std::string_view CacheCannotRemove = "cannot remove {}: {}";

// dwx validate: an id that no entry of the table it names has (the schema's entryReference), with
// the path and the table.
inline constexpr std::string_view EntryReferenceUnknown =
    "{}: '{}' is no entry of {}, as the packs compose it";

// dwx validate: a schema whose entryReference names no content table.
inline constexpr std::string_view EntryReferenceTable =
    "{}: the schema's entryReference '{}' is no content table";

// dwx export-images: the images a player can replace (export_images.hpp).
inline constexpr std::string_view ExportNotIndexed = "{} has palettes but is no indexed PNG: {}";
inline constexpr std::string_view ExportOutputTaken =
    "{} is neither empty nor an export of images; pick another folder";
inline constexpr std::string_view ExportCannotReplace = "cannot write the export to {}: {}";

// dwx evolution-guide: the requirements table of the user's content (evolution_guide.hpp).
inline constexpr std::string_view GuideOutputTaken = "{} already exists; pick another file";
inline constexpr std::string_view GuideCannotWrite = "cannot write {}";
inline constexpr std::string_view GuideLanguage = "the guide has no '{}' version; use en or es";

// dwx upscale: the built-in index_scale step and the recipe it runs (upscale_recipe.hpp).
inline constexpr std::string_view IndexScaleUnsupported =
    "index_scale cannot grow an image {}x in {} mode";
inline constexpr std::string_view IndexScaleBadImage =
    "index_scale: an image of {}x{} pixels with {} indices";
inline constexpr std::string_view UpscaleRecipeVersion = "the recipe version must be {}";
inline constexpr std::string_view UpscaleBadId =
    "the id must be 1 to 64 lowercase letters, digits or underscores";
inline constexpr std::string_view UpscaleAssetType =
    "dwx upscale only runs recipes of asset_type ui or icon";
inline constexpr std::string_view UpscaleImageTwice = "{} is selected twice";
inline constexpr std::string_view UpscaleNoImages = "select.include names no image";
inline constexpr std::string_view UpscaleOnlyIndexScale = "dwx upscale runs one step, builtin {}";
inline constexpr std::string_view UpscaleStepScale =
    "the step's scale {} is not the recipe's scale {}";
inline constexpr std::string_view UpscaleUnknownMode = "the mode must be edge or nearest";
inline constexpr std::string_view UpscaleScaleUnsupported =
    "index_scale cannot reach scale {} in this mode (edge: 1, 2, 3, 4, 6 or 8; nearest: 1 to 8)";
inline constexpr std::string_view UpscaleNoPacks = "{} has no pack to read the images from";
inline constexpr std::string_view UpscaleImageMissing = "no pack provides {} as a PNG";
inline constexpr std::string_view UpscaleNotIndexed = "{} is not an indexed PNG: {}";
inline constexpr std::string_view UpscaleBadMetadata = "{} is not a YAML mapping";
inline constexpr std::string_view UpscalePackDescription =
    "Written by dwx upscale with the recipe {}: images grown {}x";
inline constexpr std::string_view UpscaleOutputTaken =
    "{} exists and is not the remaster pack {} that this recipe writes; remove it or pick another folder";
inline constexpr std::string_view BundledRecipeBroken = "a recipe built into dwx does not read: {}";
inline constexpr std::string_view UpscaleCannotReplace = "cannot put the upscaled pack at {}: {}";
inline constexpr std::string_view UpscaleCannotResolve = "cannot resolve {}: {}";
inline constexpr std::string_view UpscaleOutputOverlaps =
    "the output folder {} and the pack {} must not hold each other";
inline constexpr std::string_view UpscalePartialTaken =
    "{} exists and is not a run of this recipe left half written; remove it or pick another folder";

// dwx script-warps: field/script_warps from the story Lua (script_warps_command.hpp).
inline constexpr std::string_view ScriptWarpsUnreadable =
    "these story modules do not read, so their map changes would be missing:{}";
inline constexpr std::string_view ScriptWarpsScriptTwice =
    "{} returns script {}, which another module returns too";
inline constexpr std::string_view ScriptWarpsNoLineMap = "there is no {}";
inline constexpr std::string_view ScriptWarpsNoOffsets =
    "{}: its line map is not used ({}), so its records have no offsets";
inline constexpr std::string_view ScriptWarpsPatched =
    "{}: patched by {}, so its records have no offsets (a patch's lines have none)";
inline constexpr std::string_view ScriptWarpsBadPatches =
    "these story patches cannot be followed, so their map changes would be missing:{}";
inline constexpr std::string_view ScriptWarpsNoTransport =
    "there is no {}, so the transport menu's map changes are left out";
inline constexpr std::string_view ScriptWarpsBadTransport =
    "{}: {} must be a list of map, entry, trigger and cost";
inline constexpr std::string_view ScriptWarpsUnknownMap =
    "{}: a destination goes to the map {}, which no pack has";
inline constexpr std::string_view ScriptWarpsUnreadMaps =
    "these maps cannot be read, so their NPCs' sections are not told apart from other sections:{}";
inline constexpr std::string_view ScriptWarpsCannotWrite = "cannot write {}";
inline constexpr std::string_view ScriptWarpsWritten =
    "Wrote {}: {} map changes from {} story modules";
inline constexpr std::string_view ScriptWarpsMatch =
    "{} matches the story Lua: {} map changes from {} story modules";
inline constexpr std::string_view ScriptWarpsDiffer =
    "{} does not match the story Lua; write it again with -o. {}";
inline constexpr std::string_view NpcSpawnsWritten =
    "Wrote {}: {} NPC spawns from {} story modules";
inline constexpr std::string_view NpcSpawnsMatch =
    "{} matches the story Lua: {} NPC spawns from {} story modules";
inline constexpr std::string_view NpcSpawnsDiffer =
    "{} does not match the story Lua; write it again with --spawns. {}";
inline constexpr std::string_view NpcSpawnsNotPacked =
    "the packs have no {} (extracted by an older dwx), so it is not compared";
inline constexpr std::string_view ScriptWarpsDifferAt =
    "First difference, line {}:\n  packs: {}\n  Lua:   {}";
inline constexpr std::string_view ValidateSpeciesLeftOut = "the game leaves this species out: {}";
inline constexpr std::string_view WalkTargetNearEdge =
    "the player {} to ({}, {}), {} units from the edge of its cell; a walk ends only in that cell, "
    "so aim at least {} units inside it, such as its centre ({}, {})";

} // namespace dwe::dwx::messages
