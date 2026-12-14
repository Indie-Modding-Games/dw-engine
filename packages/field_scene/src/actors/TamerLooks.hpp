#pragma once

#include <CoreError.hpp>
#include <ModelData.hpp>
#include <SessionRecords.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// The tamer's looks (data/tamer_looks, apps/docs/modding/tamer-looks.md): parts per slot that
// change the tamer's model as it loads. Without the table, or with an empty look, the tamer is the
// base model.
namespace dwe::app {

inline constexpr std::string_view TamerLooksId = "data/tamer_looks";
inline constexpr std::array<std::string_view, 9> TamerLookSlots{
    "body", "skin", "hairstyle", "hair_colour", "face", "shirt", "trousers", "shoes", "backpack"};

struct TamerRecolor {
  std::array<std::uint8_t, 3> from{};
  std::array<std::uint8_t, 3> to{};
  // How far (per channel) a texel may be from `from` and still change.
  std::int32_t range = 0;
  // Only the images these materials use; every image when empty.
  std::vector<std::string> materials;
};

struct TamerLookPart {
  std::string id;
  std::string slot;
  // The text key of its name on the look page.
  std::string name;
  // Draws the tamer with this model instead (rigged like the base, with the same clips).
  std::optional<std::string> model;
  // A model rigged to the tamer's skeleton whose primitives join the tamer's.
  std::optional<std::string> add;
  // The tamer's materials, by name, left undrawn.
  std::vector<std::string> hide;
  std::vector<TamerRecolor> recolor;
};

struct TamerLookBook {
  std::vector<TamerLookPart> parts;

  [[nodiscard]] const TamerLookPart* find(std::string_view id) const;
  // The slot's parts, in the table's order.
  [[nodiscard]] std::vector<const TamerLookPart*> partsOf(std::string_view slot) const;
};

core::Result<TamerLookBook> parseTamerLooks(std::string_view yaml);
core::Result<std::optional<TamerLookBook>> loadTamerLooks(const assets::VirtualFileSystem& files);

// The parts a look wears, in slot order; an unknown id or one in the wrong slot is left out.
[[nodiscard]] std::vector<const TamerLookPart*> wornParts(const TamerLookBook& book,
                                                          const session::TamerLook& look);
// The model a worn part draws the tamer with, if one replaces it (the last slot's wins).
[[nodiscard]] std::optional<std::string> lookModel(std::span<const TamerLookPart* const> parts);

using LookModelLoader = std::function<core::Result<assets::ModelData>(std::string_view id)>;
// Dresses a loaded tamer model: the added parts' primitives first, then the hidden materials, then
// the recolours. A part that cannot be added (no model, another skeleton) fails and changes
// nothing of the model.
core::Result<void> dressModel(assets::ModelData& model, std::span<const TamerLookPart* const> parts,
                              const LookModelLoader& load);

} // namespace dwe::app
