#include <cstdio>
#include <filesystem>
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

constexpr std::string_view DefaultOutFolder = "content/base";
constexpr std::string_view DefaultLanguage = "en";

void printUsage() {
  std::println(stderr, "Usage:");
  std::println(stderr, "  dwx ui-chart-detail <original-executable> <new-output.yaml>");
  std::println(stderr, "  dwx ui-chart <original-executable> <new-output.yaml>");
  std::println(stderr, "  dwx verify <file>");
  std::println(
      stderr,
      "      Hashes a disc image or an executable and says which known release it belongs to.");
  std::println(stderr, "  dwx identify <image.cue|image.bin|image.iso>");
  std::println(
      stderr,
      "      Says whether dwx extract supports the disc: prints \"supported <version>\" (exit 0),");
  std::println(
      stderr,
      "      \"other-version <version>\" for another region's release (exit 3) or \"unknown -\" (exit 1).");
  std::println(stderr, "  dwx extract --list [--verify-image] <image.cue|image.bin|image.iso>");
  std::println(
      stderr,
      "      Lists every file of the disc (by sector) with its size and SHA-1, identifies the");
  std::println(
      stderr,
      "      version by its executable and checks the executable's file table against the disc.");
  std::println(stderr, "      --verify-image also hashes the whole image file (slow).");
  std::println(
      stderr,
      "  dwx extract [--out <folder>] [--force] [--progress] <image.cue|image.bin|image.iso>");
  std::println(
      stderr,
      "      Writes the base pack (default content/base) and its coverage report, then checks that");
  std::println(
      stderr,
      "      the engine mounts it and opens every asset. A folder that dwx did not write is refused");
  std::println(stderr, "      unless --force, which writes into it without deleting anything.");
  std::println(
      stderr,
      "      --progress prints \"progress <percent> <step>\" lines on the standard error as it goes.");
  std::println(stderr, "  dwx extract --cache <folder> <image.cue|image.bin|image.iso>");
  std::println(
      stderr,
      "      Prints the content folder of the disc in a dev cache, extracting it there first when it is");
  std::println(
      stderr,
      "      not there yet. Entries are named by the image's SHA-1 and the extractor version; nothing");
  std::println(stderr,
               "      else goes to the standard output. The game uses it with --dev-assets.");
  std::println(stderr, "  dwx cook <pack folder> -o <folder> [--progress]");
  std::println(
      stderr,
      "      Cooks a pack into the forms the game loads: PNG to KTX2 with mipmaps, binary glTF checked,");
  std::println(
      stderr,
      "      WAV to Opus, Y4M movies to AV1, everything else copied. A folder from an earlier cook is");
  std::println(
      stderr,
      "      updated: only what changed is cooked again. A folder that dwx cook did not write is");
  std::println(stderr, "      refused. --progress prints \"progress <percent> cook\" lines.");
  std::println(stderr, "  dwx convert-script <script/dg/<n>.yaml|script/maphead.yaml> -o <folder>");
  std::println(
      stderr,
      "      Converts a script listing, such as one a mod edited, to the Lua module that dwx extract");
  std::println(
      stderr,
      "      writes for it: <name>.lua, its line map <name>_lines.yaml and its texts <name>_texts.yaml.");
  std::println(
      stderr,
      "  dwx export-images <content folder> [--with <folder>]... [--language <code>] -o <folder>");
  std::println(
      stderr,
      "      Writes the images a player can replace, as a custom image pack names them: the map");
  std::println(
      stderr,
      "      backgrounds and every image of texture/ once per palette, plus maps.tsv with the map");
  std::println(
      stderr,
      "      names in the language given (default en). --with reads the packs of another folder too.");
  std::println(stderr,
               "  dwx evolution-guide <content folder> <new-output.md> [--language <en|es>]");
  std::println(
      stderr,
      "      Writes every species' evolution requirements as Markdown tables, from the evolution and");
  std::println(
      stderr,
      "      species tables of the content, in English (default) or Spanish. An existing output");
  std::println(stderr, "      file is never replaced.");
  std::println(
      stderr,
      "  dwx script-warps <content folder> [--with <folder>]... [--rules <id>] [-o <file>]");
  std::println(
      stderr,
      "      Derives field/script_warps from the story Lua of the packs (story/<n>.lua and its line");
  std::println(
      stderr,
      "      map), so map changes a mod edits in Lua reach the field. With -o writes it there; without,");
  std::println(
      stderr,
      "      compares it with the packs' field/script_warps (exit 1 when they differ). The transport");
  std::println(stderr,
               "      menu's destinations come from rules/<id>/bird_transport (default original).");
  std::println(stderr, "  dwx pack <pack folder> -o <file.pak> [--progress]");
  std::println(stderr,
               "      Writes a pack as a single .pak archive and checks that it reads back.");
  std::println(stderr, "      --progress prints \"progress <percent> pack\" lines.");
  std::println(stderr, "  dwx cook-pak <pack folder> -o <file.pak> [--progress]");
  std::println(
      stderr,
      "      Cooks a pack and packs it into a .pak archive in one go, as the launcher installs the base");
  std::println(
      stderr,
      "      pack: cooks into <file.pak>.cook, writes <file.pak>.partial, checks that every entry reads");
  std::println(
      stderr,
      "      back and the engine opens every asset, and only then names it <file.pak> and removes the");
  std::println(
      stderr,
      "      cooked folder. The pack itself is never changed. --progress prints \"progress <percent>");
  std::println(stderr, "      <step>\" lines (cook, pack, check, done) for the whole job.");
  std::println(stderr, "  dwx upscale <recipe.yaml> <pack folder|content folder> -o <folder>");
  std::println(
      stderr,
      "      Grows the indexed images a recipe selects with the built-in index_scale step (pixel-art");
  std::println(
      stderr,
      "      neighbour rules on palette indices, no network, the same bytes on every machine) and");
  std::println(
      stderr,
      "      writes them, with their metadata, as a remaster pack named after the recipe, such as");
  std::println(
      stderr,
      "      dwx upscale packages/content/enhance/ui_original.recipe.yaml <content> -o <content>/ui_original");
  std::println(
      stderr,
      "  dwx validate [--schemas <folder>] [--with <folder>]... [--engine] <pack folder|content folder>");
  std::println(
      stderr,
      "      Checks a pack, or every pack of a folder, before the engine loads them: each YAML");
  std::println(
      stderr,
      "      document against its JSON Schema (default: the schemas folder next to the packs, or a");
  std::println(
      stderr,
      "      folder up when there is none), the assets they name, the models against their");
  std::println(stderr, "      contracts and that every asset opens.");
  std::println(
      stderr,
      "      --with mounts the game's own packs at another folder too (checked with the rest, as the");
  std::println(
      stderr,
      "      game's), for packs that need them: dwx validate --with <content>/base <mod folder>");
  std::println(
      stderr,
      "      The packs are checked as the game loads a mod: only the mods and user layers, and none");
  std::println(
      stderr,
      "      of the base's rights. --engine checks them as the game's own packs instead, such as");
  std::println(stderr,
               "      dwx validate --engine --with <content>/base packages/content/packs/game.");
  std::println(
      stderr,
      "Exit codes: 0 known and consistent (or written), 1 unknown or inconsistent, 2 error, 3 another "
      "region's release (identify).");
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

// dwx export-images <content folder> [--with <folder>]... [--language <code>] -o <folder>.
int runExportImages(std::span<char*> options) {
  std::vector<std::filesystem::path> folders(1);
  bool hasContent = false;
  std::optional<std::filesystem::path> out;
  std::string language{DefaultLanguage};
  for (std::size_t i = 0; i < options.size(); ++i) {
    const std::string_view option{options[i]};
    const bool hasValue = i + 1 < options.size();
    if ((option == "-o" || option == "--out") && hasValue) {
      out = options[++i];
    } else if (option == "--with" && hasValue) {
      folders.emplace_back(options[++i]);
    } else if (option == "--language" && hasValue) {
      language = options[++i];
    } else if (!hasContent && !option.starts_with('-')) {
      folders.front() = option;
      hasContent = true;
    } else {
      printUsage();
      return ExitFailed;
    }
  }
  if (!hasContent || !out) {
    printUsage();
    return ExitFailed;
  }
  return exportImagesCommand(folders, *out, language);
}

int runScriptWarps(std::span<char*> options) {
  std::vector<std::filesystem::path> folders(1);
  bool hasContent = false;
  ScriptWarpsOutputs outputs;
  std::string rules{DefaultTransportRules};
  for (std::size_t i = 0; i < options.size(); ++i) {
    const std::string_view option{options[i]};
    const bool hasValue = i + 1 < options.size();
    if ((option == "-o" || option == "--out") && hasValue) {
      outputs.warps = options[++i];
    } else if (option == "--spawns" && hasValue) {
      outputs.spawns = options[++i];
    } else if (option == "--with" && hasValue) {
      folders.emplace_back(options[++i]);
    } else if (option == "--rules" && hasValue) {
      rules = options[++i];
    } else if (!hasContent && !option.starts_with('-')) {
      folders.front() = option;
      hasContent = true;
    } else {
      printUsage();
      return ExitFailed;
    }
  }
  if (!hasContent) {
    printUsage();
    return ExitFailed;
  }
  return scriptWarpsCommand(folders, outputs, rules);
}

} // namespace

} // namespace dwe::dwx

int main(int argc, char** argv) {
  using namespace dwe::dwx;
  const std::span arguments{argv, static_cast<std::size_t>(argc)};
  const std::string_view command = arguments.size() > 1 ? arguments[1] : "";
  if (command == "ui-chart-detail" && arguments.size() == 4) {
    return extractUiChartDetail(arguments[2], arguments[3]);
  }
  if (command == "ui-chart" && arguments.size() == 4) {
    return extractUiChart(arguments[2], arguments[3]);
  }
  if (command == "verify" && arguments.size() == 3) {
    return verify(arguments[2]);
  }
  if (command == "identify" && arguments.size() == 3) {
    return identify(arguments[2]);
  }
  if (command == "extract") {
    bool list = false;
    bool verifyImage = false;
    bool force = false;
    bool progress = false;
    std::optional<std::filesystem::path> out;
    std::optional<std::filesystem::path> cache;
    std::vector<std::string_view> paths;
    const auto options = arguments.subspan(2);
    for (std::size_t i = 0; i < options.size(); ++i) {
      const std::string_view option{options[i]};
      if (option == "--list") {
        list = true;
      } else if (option == "--verify-image") {
        verifyImage = true;
      } else if (option == "--force") {
        force = true;
      } else if (option == "--progress") {
        progress = true;
      } else if (option == "--out" && i + 1 < options.size()) {
        out = options[++i];
      } else if (option == "--cache" && i + 1 < options.size()) {
        cache = options[++i];
      } else {
        paths.push_back(option);
      }
    }
    // --cache picks the folder itself and prints only it: it goes with no other option.
    const bool optionsAgree =
        (!cache || (!list && !verifyImage && !force && !out)) && (!progress || (!cache && !list));
    if (paths.size() == 1 && optionsAgree) {
      const std::filesystem::path image{paths.front()};
      if (cache) {
        return extractToCache(image, *cache);
      }
      return list ? listDisc(image, verifyImage)
                  : extractDisc(image, out.value_or(DefaultOutFolder), force, progress);
    }
  }
  if ((command == "cook" || command == "pack" || command == "cook-pak") &&
      (arguments.size() == 5 ||
       (arguments.size() == 6 && std::string_view{arguments[5]} == "--progress"))) {
    const std::string_view option{arguments[3]};
    if (option == "-o" || option == "--out") {
      const std::filesystem::path folder{arguments[2]};
      const std::filesystem::path out{arguments[4]};
      const bool progress = arguments.size() == 6;
      if (command == "cook-pak") {
        return cookPak(folder, out, progress);
      }
      return command == "cook" ? cook(folder, out, progress) : pack(folder, out, progress);
    }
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
  if (command == "upscale" && arguments.size() == 6) {
    const std::string_view option{arguments[4]};
    if (option == "-o" || option == "--out") {
      return upscale(arguments[2], arguments[3], arguments[5]);
    }
  }
  if (command == "convert-script" && arguments.size() == 5) {
    const std::string_view option{arguments[3]};
    if (option == "-o" || option == "--out") {
      return convertScript(std::filesystem::path{arguments[2]},
                           std::filesystem::path{arguments[4]});
    }
  }
  if (command == "validate") {
    std::optional<std::filesystem::path> schemas;
    std::vector<std::filesystem::path> withFolders;
    std::vector<std::string_view> folders;
    dwe::assets::PackOrigin origin = dwe::assets::PackOrigin::Mod;
    const auto options = arguments.subspan(2);
    bool usable = true;
    for (std::size_t i = 0; i < options.size(); ++i) {
      const std::string_view option{options[i]};
      if (option == "--schemas") {
        usable = usable && i + 1 < options.size();
        if (usable) {
          schemas = options[++i];
        }
      } else if (option == "--engine") {
        origin = dwe::assets::PackOrigin::Engine;
      } else if (option == "--with") {
        usable = usable && i + 1 < options.size();
        if (usable) {
          withFolders.emplace_back(options[++i]);
        }
      } else {
        folders.push_back(option);
      }
    }
    if (usable && folders.size() == 1) {
      return validate(std::filesystem::path{folders.front()}, schemas, withFolders, origin);
    }
  }
  printUsage();
  return ExitFailed;
}
