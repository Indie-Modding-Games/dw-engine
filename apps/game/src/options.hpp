#pragma once

#include <StoryScenes.hpp>

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "options/ContentOptions.hpp"
#include "options/DevViewOptions.hpp"
#include "options/LookOptions.hpp"
#include "options/OnlineOptions.hpp"
#include "options/StartOptions.hpp"
#include "options/ToolOptions.hpp"

namespace dwe::app {

// What the command line asks for (see Usage). With no view option the game starts in the field.
struct Options : ContentOptions,
                 LookOptions,
                 StartOptions,
                 ToolOptions,
                 OnlineOptions,
                 DevViewOptions {};

inline constexpr std::string_view Usage =
    "dwe-game [--content <folder>] [--mods <folder>]... [--species <folder>] [--load-report <file>] [--dev-assets] [--ruleset <id>] [--battle classic|folder] [--story-stage <id>|all] "
    "[--saves <folder>] [--save-packs] [--reports <folder>] [--versus-server <url>] [--size "
    "<width>x<height>] "
    "[--fullscreen] [--no-vsync] [--tuning] [--explore] [--chibi] [--start <map>[,<exit>]] [--time day|dusk|night] [--weather <kind>] [--season <season>] [--lang "
    "<language>] "
    "[--text-font modern|original|classic] [--ui-skin <id>] [--safe-ui] [--graphics <option>=<value>[,...]] "
    "[--compatible] [--vulkan13] [--low-performance] [--software-mode auto|on|off] [--phone-memory <MiB>] "
    "[--new-game | --load <slot>] [--mode <id>] "
    "[--new-game-chain original|seeded] [--clock-speed <x>] "
    "[--seed <n>] [--original-rolls <state>] [--autotest <route.yaml> [--shots <folder>] [--skip-steps <kind>[,<kind>...]]] [--trace <file>] [--drawn-clips <file.pak>] [--audio-capture <file.wav>] "
    "[--control <socket|tcp:port> [--control-paused]] | "
    "--list-saves | --check-content <folder> [--mods <folder>]... | --check-system | --launcher-flags | --dump-signs <map>[,<map>...] --shots <folder> [--lang <language>] | --test-scene [--texture-churn] | --map <id>[,<id>...] "
    "[--focus <x>,<z>] | --ui-demo [--ui-demo-fishing] [--ui-demo-player] [--ui-demo-chart <layout.yaml>] [--ui-demo-chart-detail <layout.yaml>] [--ui-demo-chart-all-raised] [--ui-demo-bag-size <10|20|30>] "
    "[--virtual-gamepad <file>] | --model-viewer [character or species model id...] [--viewer-yaw <degrees>] [--viewer-frame <units>]";

inline constexpr std::string_view RulesetOption = "--ruleset";
inline constexpr std::string_view ModeOption = "--mode";
inline constexpr std::string_view BattleOption = "--battle";
inline constexpr std::string_view StoryStageOption = "--story-stage";
inline constexpr std::string_view NewGameChainOption = "--new-game-chain";

// A new game's chain by its name in --new-game-chain and in a route's new_game: original or
// seeded.
std::optional<session::NewGameChain> newGameChainNamed(std::string_view name);
inline constexpr std::string_view CheckSystemOption = "--check-system";
inline constexpr std::string_view TuningOption = "--tuning";
inline constexpr std::string_view SafeUiOption = "--safe-ui";
inline constexpr std::string_view CompatibleOption = "--compatible";
inline constexpr std::string_view Vulkan13Option = "--vulkan13";
inline constexpr std::string_view LowPerformanceOption = "--low-performance";
// Accepted and ignored: launchers up to 0.1.13 may still pass it.
inline constexpr std::string_view RetiredRdna2SafeOption = "--rdna2-safe";
inline constexpr std::string_view ExploreOption = "--explore";
inline constexpr std::string_view ChibiOption = "--chibi";
inline constexpr std::string_view LanguageOption = "--lang";
inline constexpr std::string_view SeedOption = "--seed";
inline constexpr std::string_view OriginalRollsOption = "--original-rolls";

inline constexpr std::string_view ContentOption = "--content";
inline constexpr std::string_view SavesOption = "--saves";
inline constexpr std::string_view SavePacksOption = "--save-packs";
inline constexpr std::string_view ReportsOption = "--reports";
inline constexpr std::string_view ModsOption = "--mods";
inline constexpr std::string_view SpeciesOption = "--species";
inline constexpr std::string_view LoadReportOption = "--load-report";
inline constexpr std::string_view LauncherFlagsOption = "--launcher-flags";

// The options a launcher may pass. --launcher-flags prints them after LauncherFlagsHeader, so a
// launcher passes a newer one only to a game that takes it (an older game refuses the question).
inline constexpr std::string_view LauncherFlagsHeader = "dwe-launcher-flags 1";
inline constexpr std::array LauncherFlags{
    ContentOption,    SavesOption,      ReportsOption,  ModsOption,           SpeciesOption,
    LoadReportOption, CompatibleOption, Vulkan13Option, LowPerformanceOption, ModeOption};

// The answer to --launcher-flags: the header and one flag a line.
std::string launcherFlagsText();

// Reads the command line; logs what is wrong and gives nothing for a bad one.
std::optional<Options> parseOptions(std::span<char* const> arguments);

} // namespace dwe::app
