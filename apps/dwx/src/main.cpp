#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "cook_pak.hpp"
#include "disc_cache.hpp"
#include "dwx.hpp"
#include "evolution_guide.hpp"
#include "export_images.hpp"
#include "script_warps_command.hpp"
#include "story_conversion.hpp"
#include "upscale.hpp"
#include "validate.hpp"

namespace dwe::dwx {

namespace {

constexpr std::string_view DefaultLanguage = "en";

// What dwx prints when the command line is not one it knows.
constexpr std::string_view UsageText = R"(Usage:
  dwx ui-chart-detail <original-executable> <new-output.yaml>
  dwx ui-chart <original-executable> <new-output.yaml>
  dwx verify <file>
      Hashes a disc image or an executable and says which known release it belongs to.
  dwx identify <image.cue|image.bin|image.iso>
      Says whether dwx extract supports the disc: prints "supported <version>" (exit 0),
      "other-version <version>" for another region's release (exit 3) or "unknown -" (exit 1).
      The card game's disc adds a third word: "supported us duel", "other-version jp duel".
  dwx extract --list [--verify-image] <image.cue|image.bin|image.iso>
      Lists every file of the disc (by sector) with its size and SHA-1, identifies the
      version by its executable and checks the executable's file table against the disc.
      --verify-image also hashes the whole image file (slow).
  dwx extract [--out <folder>] [--force] [--progress] <image.cue|image.bin|image.iso>
      Writes the base pack (default content/base) and its coverage report, then checks that
      the engine mounts it and opens every asset. The card game's disc gives the duel_base
      pack instead (default content/duel_base); a folder holding another pack is refused. A folder that dwx did not
      write is refused unless --force, which writes into it without deleting anything.
      --progress prints "progress <percent> <step>" lines on the standard error as it goes.
  dwx extract --cache <folder> <image.cue|image.bin|image.iso>
      Prints the content folder of the disc in a dev cache, extracting it there first when it is
      not there yet. Entries are named by the image's SHA-1 and the extractor version; nothing
      else goes to the standard output. The game uses it with --dev-assets.
  dwx cook <pack folder> -o <folder> [--progress]
      Cooks a pack into the forms the game loads: PNG to KTX2 with mipmaps, binary glTF checked,
      WAV to Opus, Y4M movies to AV1, everything else copied. A folder from an earlier cook is
      updated: only what changed is cooked again. A folder that dwx cook did not write is
      refused. --progress prints "progress <percent> cook" lines.
  dwx convert-script <script/dg/<n>.yaml|script/maphead.yaml> -o <folder>
      Converts a script listing, such as one a mod edited, to the Lua module that dwx extract
      writes for it: <name>.lua, its line map <name>_lines.yaml and its texts <name>_texts.yaml.
  dwx export-images <content folder> [--with <folder>]... [--language <code>] -o <folder>
      Writes the images a player can replace, as a custom image pack names them: the map
      backgrounds and every image of texture/ once per palette, plus maps.tsv with the map
      names in the language given (default en). --with reads the packs of another folder too.
  dwx evolution-guide <content folder> <new-output.md> [--language <en|es>]
      Writes every species' evolution requirements as Markdown tables, from the evolution and
      species tables of the content, in English (default) or Spanish. An existing output
      file is never replaced.
  dwx script-warps <content folder> [--with <folder>]... [--rules <id>] [-o <file>]
      Derives field/script_warps from the story Lua of the packs (story/<n>.lua and its line
      map), so map changes a mod edits in Lua reach the field. With -o writes it there; without,
      compares it with the packs' field/script_warps (exit 1 when they differ). The transport
      menu's destinations come from rules/<id>/bird_transport (default original).
  dwx pack <pack folder> -o <file.pak> [--progress]
      Writes a pack as a single .pak archive and checks that it reads back.
      --progress prints "progress <percent> pack" lines.
  dwx cook-pak <pack folder> -o <file.pak> [--progress]
      Cooks a pack and packs it into a .pak archive in one go, as the launcher installs the base
      pack: cooks into <file.pak>.cook, writes <file.pak>.partial, checks that every entry reads
      back and the engine opens every asset, and only then names it <file.pak> and removes the
      cooked folder. The pack itself is never changed. --progress prints "progress <percent>
      <step>" lines (cook, pack, check, done) for the whole job.
  dwx upscale <recipe.yaml> <pack folder|content folder> -o <folder>
      Grows the indexed images a recipe selects with the built-in index_scale step (pixel-art
      neighbour rules on palette indices, no network, the same bytes on every machine) and
      writes them, with their metadata, as a remaster pack named after the recipe, such as
      dwx upscale packages/content/enhance/ui_original.recipe.yaml <content> -o <content>/ui_original
  dwx validate [--schemas <folder>] [--with <folder>]... [--engine] <pack folder|content folder>
      Checks a pack, or every pack of a folder, before the engine loads them: each YAML
      document against its JSON Schema (default: the schemas folder next to the packs, or a
      folder up when there is none), the assets they name, the models against their
      contracts and that every asset opens.
      --with mounts the game's own packs at another folder too (checked with the rest, as the
      game's), for packs that need them: dwx validate --with <content>/base <mod folder>
      The packs are checked as the game loads a mod: only the mods and user layers, and none
      of the base's rights. --engine checks them as the game's own packs instead, such as
      dwx validate --engine --with <content>/base packages/content/packs/game.
Exit codes: 0 known and consistent (or written), 1 unknown or inconsistent, 2 error, 3 another region's release (identify).
)";

// Walks a command's options in order: each option, then the value after it when it takes one.
class OptionReader {
public:
  explicit OptionReader(std::span<char*> options) : options_{options} {}

  [[nodiscard]] bool more() const { return next_ < options_.size(); }
  std::string_view option() { return options_[next_++]; }
  // Whether something follows the option just read, to be its value.
  [[nodiscard]] bool hasValue() const { return more(); }
  // Whether the option just read is one of names and has its value after it.
  [[nodiscard]] bool takesValue(std::string_view option,
                                std::initializer_list<std::string_view> names) const {
    return hasValue() && std::ranges::find(names, option) != names.end();
  }
  const char* value() { return options_[next_++]; }

private:
  std::span<char*> options_;
  std::size_t next_ = 0;
};

void printUsage() {
  std::print(stderr, "{}", UsageText);
}

// dwx evolution-guide <content folder> <new-output.md> [--language <code>].
int runEvolutionGuide(std::span<char*> options) {
  std::vector<std::filesystem::path> paths;
  std::string language{DefaultLanguage};
  for (std::size_t i = 0; i < options.size(); ++i) {
    const std::string_view option{options[i]};
    if (option == "--language" && i + 1 < options.size()) {
      language = options[++i];
    } else if (!option.starts_with('-') && paths.size() < 2) {
      paths.emplace_back(option);
    } else {
      printUsage();
      return ExitFailed;
    }
  }
  if (paths.size() != 2) {
    printUsage();
    return ExitFailed;
  }
  return evolutionGuideCommand(paths[0], paths[1], language);
}

// The content folder of a command and the --with folders under it, in mount order.
struct ContentFolders {
  std::vector<std::filesystem::path> folders{1};
  bool hasContent = false;

  // Takes --with <folder> or the content folder; false for any other option.
  bool take(std::string_view option, OptionReader& reader) {
    if (option == "--with" && reader.hasValue()) {
      folders.emplace_back(reader.value());
      return true;
    }
    if (hasContent || option.starts_with('-')) {
      return false;
    }
    folders.front() = option;
    hasContent = true;
    return true;
  }
};

// dwx export-images <content folder> [--with <folder>]... [--language <code>] -o <folder>.
int runExportImages(std::span<char*> options) {
  ContentFolders content;
  std::optional<std::filesystem::path> out;
  std::string language{DefaultLanguage};
  for (OptionReader reader{options}; reader.more();) {
    const std::string_view option = reader.option();
    if (reader.takesValue(option, {"-o", "--out"})) {
      out = reader.value();
    } else if (reader.takesValue(option, {"--language"})) {
      language = reader.value();
    } else if (!content.take(option, reader)) {
      printUsage();
      return ExitFailed;
    }
  }
  if (!content.hasContent || !out) {
    printUsage();
    return ExitFailed;
  }
  return exportImagesCommand(content.folders, *out, language);
}

int runScriptWarps(std::span<char*> options) {
  ContentFolders content;
  ScriptWarpsOutputs outputs;
  std::string rules{DefaultTransportRules};
  for (OptionReader reader{options}; reader.more();) {
    const std::string_view option = reader.option();
    if (reader.takesValue(option, {"-o", "--out"})) {
      outputs.warps = reader.value();
    } else if (reader.takesValue(option, {"--spawns"})) {
      outputs.spawns = reader.value();
    } else if (reader.takesValue(option, {"--rules"})) {
      rules = reader.value();
    } else if (!content.take(option, reader)) {
      printUsage();
      return ExitFailed;
    }
  }
  if (!content.hasContent) {
    printUsage();
    return ExitFailed;
  }
  return scriptWarpsCommand(content.folders, outputs, rules);
}

// The options of dwx extract.
struct ExtractOptions {
  bool list = false;
  bool verifyImage = false;
  bool force = false;
  bool progress = false;
  std::optional<std::filesystem::path> out;
  std::optional<std::filesystem::path> cache;
  std::vector<std::string_view> paths;

  // --cache picks the folder itself and prints only it: it goes with no other option.
  [[nodiscard]] bool agree() const {
    return (!cache || (!list && !verifyImage && !force && !out)) &&
           (!progress || (!cache && !list));
  }
};

ExtractOptions readExtractOptions(std::span<char*> options) {
  ExtractOptions read;
  for (OptionReader reader{options}; reader.more();) {
    const std::string_view option = reader.option();
    if (option == "--list") {
      read.list = true;
    } else if (option == "--verify-image") {
      read.verifyImage = true;
    } else if (option == "--force") {
      read.force = true;
    } else if (option == "--progress") {
      read.progress = true;
    } else if (reader.takesValue(option, {"--out"})) {
      read.out = reader.value();
    } else if (reader.takesValue(option, {"--cache"})) {
      read.cache = reader.value();
    } else {
      read.paths.push_back(option);
    }
  }
  return read;
}

// dwx extract [--list [--verify-image]] [--force] [--progress] [--out <folder>] <image>, or
// dwx extract --cache <folder> <image>.
std::optional<int> runExtract(std::span<char*> arguments) {
  const ExtractOptions options = readExtractOptions(arguments);
  if (options.paths.size() != 1 || !options.agree()) {
    return std::nullopt;
  }
  const std::filesystem::path image{options.paths.front()};
  if (options.cache) {
    return extractToCache(image, *options.cache);
  }
  return options.list ? listDisc(image, options.verifyImage)
                      : extractDisc(image, options.out.value_or(std::filesystem::path{}),
                                    options.force, options.progress);
}

bool isOutOption(std::string_view option) {
  return option == "-o" || option == "--out";
}

// dwx cook|pack|cook-pak <folder> -o <out> [--progress].
std::optional<int> runCook(std::string_view command, std::span<char*> arguments) {
  const bool progress = arguments.size() == 6 && std::string_view{arguments[5]} == "--progress";
  if ((arguments.size() != 5 && !progress) || !isOutOption(arguments[3])) {
    return std::nullopt;
  }
  const std::filesystem::path folder{arguments[2]};
  const std::filesystem::path out{arguments[4]};
  if (command == "cook-pak") {
    return cookPak(folder, out, progress);
  }
  return command == "cook" ? cook(folder, out, progress) : pack(folder, out, progress);
}

// The options of dwx validate.
struct ValidateOptions {
  std::optional<std::filesystem::path> schemas;
  std::vector<std::filesystem::path> withFolders;
  std::vector<std::string_view> folders;
  assets::PackOrigin origin = assets::PackOrigin::Mod;
  bool usable = true;
};

ValidateOptions readValidateOptions(std::span<char*> options) {
  ValidateOptions read;
  for (std::size_t i = 0; i < options.size(); ++i) {
    const std::string_view option{options[i]};
    const bool takesValue = option == "--schemas" || option == "--with";
    read.usable = read.usable && (!takesValue || i + 1 < options.size());
    if (option == "--engine") {
      read.origin = assets::PackOrigin::Engine;
    } else if (!takesValue) {
      read.folders.push_back(option);
    } else if (read.usable && option == "--schemas") {
      read.schemas = options[++i];
    } else if (read.usable) {
      read.withFolders.emplace_back(options[++i]);
    }
  }
  return read;
}

// dwx validate [--schemas <folder>] [--engine] [--with <folder>]... <folder>.
std::optional<int> runValidate(std::span<char*> arguments) {
  const ValidateOptions options = readValidateOptions(arguments);
  if (!options.usable || options.folders.size() != 1) {
    return std::nullopt;
  }
  return validate(std::filesystem::path{options.folders.front()}, options.schemas,
                  options.withFolders, options.origin);
}

// The commands that take a fixed number of arguments.
std::optional<int> runFixedCommand(std::string_view command, std::span<char*> arguments) {
  const std::size_t count = arguments.size();
  if (command == "ui-chart-detail" && count == 4) {
    return extractUiChartDetail(arguments[2], arguments[3]);
  }
  if (command == "ui-chart" && count == 4) {
    return extractUiChart(arguments[2], arguments[3]);
  }
  if (command == "verify" && count == 3) {
    return verify(arguments[2]);
  }
  if (command == "identify" && count == 3) {
    return identify(arguments[2]);
  }
  if (command == "upscale" && count == 6 && isOutOption(arguments[4])) {
    return upscale(arguments[2], arguments[3], arguments[5]);
  }
  if (command == "convert-script" && count == 5 && isOutOption(arguments[3])) {
    return convertScript(std::filesystem::path{arguments[2]}, std::filesystem::path{arguments[4]});
  }
  return std::nullopt;
}

// Runs the command, or gives nothing when the command line is not one dwx knows.
std::optional<int> runCommand(std::span<char*> arguments) {
  const std::string_view command = arguments.size() > 1 ? arguments[1] : "";
  if (command == "extract") {
    return runExtract(arguments.subspan(2));
  }
  if (command == "cook" || command == "pack" || command == "cook-pak") {
    return runCook(command, arguments);
  }
  if (command == "validate") {
    return runValidate(arguments.subspan(2));
  }
  if (command == "evolution-guide") {
    return runEvolutionGuide(arguments.subspan(2));
  }
  if (command == "export-images") {
    return runExportImages(arguments.subspan(2));
  }
  if (command == "script-warps") {
    return runScriptWarps(arguments.subspan(2));
  }
  return runFixedCommand(command, arguments);
}

} // namespace

} // namespace dwe::dwx

int main(int argc, char** argv) {
  const std::span arguments{argv, static_cast<std::size_t>(argc)};
  if (const auto exit = dwe::dwx::runCommand(arguments)) {
    return *exit;
  }
  dwe::dwx::printUsage();
  return dwe::dwx::ExitFailed;
}
