#pragma once

#include <string_view>

// The keys of the screen's texts in the game pack's first_run table, and their arguments.
namespace dwe::app::first_run::keys {

inline constexpr std::string_view LanguageTitle = "language_title";
inline constexpr std::string_view LanguageIntro = "language_intro";
inline constexpr std::string_view LanguageKeys = "language_keys";
inline constexpr std::string_view Title = "title";
inline constexpr std::string_view UpdateTitle = "update_title";
inline constexpr std::string_view Intro = "intro";
inline constexpr std::string_view UpdateIntro = "update_intro";
inline constexpr std::string_view Space = "space";
inline constexpr std::string_view Destination = "destination";
inline constexpr std::string_view ImageLabel = "image_label";
inline constexpr std::string_view Browse = "browse";
inline constexpr std::string_view ImageFilter = "image_filter";
inline constexpr std::string_view DropHint = "drop_hint";
inline constexpr std::string_view Install = "install";
inline constexpr std::string_view Quit = "quit";
inline constexpr std::string_view Cancel = "cancel";
inline constexpr std::string_view Keys = "keys";
inline constexpr std::string_view DrawnClips = "drawn_clips";
inline constexpr std::string_view IdentifyStep = "step.identify";
inline constexpr std::string_view ExtractStepTemplate = "step.{}";
inline constexpr std::string_view RegionTemplate = "region.{}";
inline constexpr std::string_view OtherRegionName = "region.other";

inline constexpr std::string_view MissingFile = "error.missing_file";
inline constexpr std::string_view CannotRead = "error.cannot_read";
inline constexpr std::string_view CueNeedsBin = "error.cue_needs_bin";
inline constexpr std::string_view NotTheGame = "error.not_the_game";
inline constexpr std::string_view OtherRegion = "error.other_region";
inline constexpr std::string_view ExtractFailed = "error.extract_failed";
inline constexpr std::string_view NoTool = "error.no_tool";
inline constexpr std::string_view DetailsLogged = "error.details_logged";

inline constexpr std::string_view FileArgument = "file";
inline constexpr std::string_view RegionArgument = "region";
inline constexpr std::string_view FolderArgument = "folder";

} // namespace dwe::app::first_run::keys
