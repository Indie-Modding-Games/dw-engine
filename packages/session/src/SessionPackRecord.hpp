#pragma once

#include <CoreYaml.hpp>
#include <SaveFile.hpp>
#include <SaveSections.hpp>
#include <SessionRecords.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// The save section with the packs a game was saved with (apps/docs/architecture/save-and-load.md).
inline constexpr std::string_view PacksSectionName = "packs";

struct SavedPack {
  std::string id;
  std::string version;

  friend bool operator==(const SavedPack&, const SavedPack&) = default;
};

// Writes the mounted packs (ids and versions); loading only checks the list.
class PackRecord final : public game::save::SectionSerializer {
public:
  explicit PackRecord(const assets::VirtualFileSystem* files) : files_(files) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override { return {}; }

private:
  const assets::VirtualFileSystem* files_;
};

// The packs a save file was written with; none for a save from before the section.
std::vector<SavedPack> savedPacksOf(const game::save::SaveFile& file);

// The expansions mounted now (`expansion: true` in their pack.yaml) that a save was written without
// and that no pack of the save needs, and the packs that depend on them: what its game must not
// see. Every other pack stays, whether the save lists it or not.
std::vector<std::string> packsUnknownTo(const game::save::SaveFile& file,
                                        const assets::VirtualFileSystem& files);

// A loaded place on an added map (`<pack>:<name>`) whose pack is not mounted, or whose pack no
// longer has it, is dropped, so the field starts at its start map. Whether it was.
bool dropPlaceOffMountedMaps(std::optional<FieldPlace>& place,
                             const assets::VirtualFileSystem& files);

} // namespace dwe::session
