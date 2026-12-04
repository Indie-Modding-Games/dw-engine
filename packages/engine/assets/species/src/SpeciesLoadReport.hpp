#pragma once

#include <CatalogNote.hpp>
#include <SpeciesPacks.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/core/error.hpp>

#include <filesystem>
#include <span>
#include <string_view>
#include <vector>

namespace dwe::species {

// The file of the species folder where the game says what it left out, for the launcher.
inline constexpr std::string_view SpeciesLoadReportFile = "load_report.yaml";

// What loading the installed species left out and why (D11): the folders that gave no species,
// the edges two species declare differently, and the edges whose other end the mounted species
// table lacks.
std::vector<CatalogNote> speciesLoadNotes(const SpeciesPacks& packs,
                                          const assets::VirtualFileSystem& files);

// Writes the notes to <folder>/load_report.yaml (format 1: a `notes` list of kind, what and why).
core::Result<void> writeSpeciesLoadReport(const std::filesystem::path& folder,
                                          std::span<const CatalogNote> notes);

// Adds a note to the report the mount wrote, such as a partner a save loaded as a stand-in.
core::Result<void> appendSpeciesLoadReport(const std::filesystem::path& folder,
                                           const CatalogNote& note);

} // namespace dwe::species
