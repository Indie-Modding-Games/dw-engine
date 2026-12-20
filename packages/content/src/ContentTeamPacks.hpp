#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::content {

// Where the team's packs are looked for, in order (apps/docs/modules/apps/content.md).
[[nodiscard]] std::vector<std::filesystem::path>
teamPacksCandidates(const std::optional<std::filesystem::path>& executableFolder);

// The first candidate that has a game pack; else the last candidate (./packs when there is none).
// A package ships the team's packs cooked into .pak archives
// (packages/tooling/package/cook_team_packs.sh) and a package build looks only for those; a
// development build takes a folder or an archive.
[[nodiscard]] std::filesystem::path teamPacksFolder();

// The folder of the UI's packs (the classic UI, dw-ui-classic) that a development build mounts with
// the team's packs of the source tree: givenUiPacksFolder, else the folder the build names (the
// submodule the source tree pins). A package build has none: it ships the UI's packs with the
// team's packs.
[[nodiscard]] std::optional<std::filesystem::path> uiPacksFolder();

// The folder of UI packs a development build is given in the DWE_UI_PACKS environment variable,
// such as a checkout of dw-ui-classic being edited: mounted even over a content folder with its own
// packs, and its packs replace the ones of the same name.
[[nodiscard]] std::optional<std::filesystem::path> givenUiPacksFolder();

// Whether a folder holds the team's game pack, as teamPacksFolder looks for it.
[[nodiscard]] bool hasTeamGamePack(const std::filesystem::path& folder);

// Reads a file of one of the team's packs in a folder of them (teamPacksFolder()): pack is its
// folder or archive name and path is relative to the pack's root. From the pack's folder if there
// is one and a development build takes it, else from the pack's .pak archive.
[[nodiscard]] core::Result<std::vector<std::byte>>
readTeamPackFile(const std::filesystem::path& packs, std::string_view pack, std::string_view path);

// Lists the files of one of the team's packs under a folder of it (relative to the pack's root),
// as readTeamPackFile finds the pack: paths relative to that folder, with '/' between folders, in
// no particular order.
[[nodiscard]] core::Result<std::vector<std::string>>
listTeamPackFiles(const std::filesystem::path& packs, std::string_view pack,
                  std::string_view folder);

} // namespace dwe::content
