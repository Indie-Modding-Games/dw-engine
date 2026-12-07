#pragma once

#include <AnimationChibi.hpp>
#include <AnimationPlayer.hpp>
#include <AssetId.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The chibi style (an engine improvement; the original has none): the original game's models are
// chibi already (a big head, short limbs) and are the reference; a model from elsewhere, a mod's or
// an imported one, that is not chibi is drawn with the original's proportions for its body shape
// (animation/chibi.hpp: the detector leaves one already chibi exactly as it is). It changes the
// drawing only: animations, collisions and every size the game reads stay the model's own. Its
// modes: off, or external models (the default). A UI setting saved with the user's settings, and
// the command with the same name that the options send.
inline constexpr std::string_view ChibiStyleSetting = "chibi_style";

// EveryModel is for development only (`--chibi`, for a run): the original's models go through the
// detector too. It is never saved nor offered by the options.
enum class ChibiMode : std::uint8_t { Off, External, EveryModel };

// "off" or "external"; the old "all" (when the original's models were reshaped too) reads as
// external.
[[nodiscard]] std::optional<ChibiMode> parseChibiMode(std::string_view name);
// The name saved and shown: every-model shows as external.
[[nodiscard]] std::string_view chibiModeName(ChibiMode mode);
// The saved mode, or external models when there is none or it is not known.
[[nodiscard]] ChibiMode startChibiMode(const std::optional<std::string>& saved);

// Whether a model comes from the original game: the pack that provides it is one of the engine's
// base or remaster layers. A mod's model, or a mod's replacement of an original one, does not.
[[nodiscard]] bool isOriginalModel(const assets::VirtualFileSystem& files,
                                   const assets::AssetId& model);

// Whether a model is drawn chibi in this mode; never one whose species keeps it out
// (species.yaml `chibi: false`).
[[nodiscard]] constexpr bool drawsChibi(ChibiMode mode, bool originalModel, bool speciesOptsOut) {
  return !speciesOptsOut &&
         (mode == ChibiMode::EveryModel || (mode == ChibiMode::External && !originalModel));
}

// What the style reads: the original's proportions (models/chibi_profile.yaml) and the
// per-species corrections (models/chibi.yaml) of the game pack, and the installed species that
// keep their model out of it (species.yaml `chibi: false`), by the folder of their model. Either
// file is empty when it is missing or wrong (logged); without a profile no model is reshaped.
struct ChibiStyleData {
  animation::ChibiProfile profile;
  animation::ChibiOverrides overrides;
  std::set<std::string, std::less<>> optedOut;
};
[[nodiscard]] ChibiStyleData loadChibiStyleData(const assets::VirtualFileSystem& files);

// The species folder of a species model id (<species folder>/model), or empty.
[[nodiscard]] std::string_view chibiSpeciesOf(const assets::AssetId& model);

// Whether a model's species keeps it out of the style.
[[nodiscard]] bool optsOutOfChibi(const ChibiStyleData& style, const assets::AssetId& model);

// The rig of a model with its species' override, if any; an inactive one for a species that opts
// out. It logs the detector's decision (the
// model's ratios and whether it is chibi already or is reshaped): as information for a model from
// elsewhere, for the original's (`original`) only when debugging.
[[nodiscard]] animation::ChibiRig chibiRigOf(const assets::AssetId& id,
                                             const assets::ModelData& model,
                                             const ChibiStyleData& style, bool original = false);

// One line with a rig's decision and ratios, for the log.
[[nodiscard]] std::string chibiDecision(const assets::AssetId& id, const animation::ChibiRig& rig);

// Scratch for the chibi matrices of one instance at a time, so that drawing allocates nothing once
// warm.
class ChibiJoints {
public:
  // The player's joint matrices drawn chibi; the original's for an inactive rig.
  [[nodiscard]] std::span<const glm::mat4> of(const assets::ModelData& model,
                                              const animation::ChibiRig& rig,
                                              const animation::AnimationPlayer& player);
  // The same for a pose and its joint matrices of the player's model drawn otherwise (a held
  // fighter's clip between ticks, battle_glide.hpp).
  [[nodiscard]] std::span<const glm::mat4> of(const assets::ModelData& model,
                                              const animation::ChibiRig& rig,
                                              std::span<const assets::NodeTransform> pose,
                                              std::span<const glm::mat4> joints);

private:
  std::vector<glm::mat4> world_;
  std::vector<glm::mat4> joints_;
};

} // namespace dwe::app
