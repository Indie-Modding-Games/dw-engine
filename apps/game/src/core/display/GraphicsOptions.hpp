#pragma once

#include <OptionId.hpp>
#include <dwe/render/model_renderer.hpp>
#include <dwe/render/upscale_cache.hpp>
#include <dwe/ui/ui.hpp>

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The field's enhanced graphics (apps/docs/architecture/render.md, «Light and color pass»): three
// engine options that change how the field looks and no rule of the game, so all are on by default.
// Each is a UI setting and the command, with the same name, that the pause menu's and the title's
// options send; the game applies it at once and saves it (settings.yaml).
//
// Shadows: off (none), round (the original's round shadow under every character:
// drop_shadow.c: renderDropShadow) or sun (the round one and a soft one the sun casts, longer
// and turning with the game's clock, gone at night and indoors).
inline constexpr std::string_view ShadowsSetting =
    contract::optionName(contract::OptionId::Shadows);
// Enhanced lighting (true or false): the time of day's tint and the maps' point lights.
inline constexpr std::string_view EnhancedLightingSetting =
    contract::optionName(contract::OptionId::EnhancedLighting);
// Vivid colours (true or false): vibrance, a gentle contrast and a soft bloom.
inline constexpr std::string_view VividColorsSetting =
    contract::optionName(contract::OptionId::VividColors);
//
// Sharpness (apps/docs/architecture/high-definition.md, «Sharpness»): three more, also on their
// best by default, that only change how sharp the picture is. HD scenery's quality (smooth or
// upscaled): with «HD scenery» on, the background filtered at the window's resolution, or doubled
// once per map by the engine's upscaler and resampled (render::MapRenderer::SceneryQuality).
inline constexpr std::string_view SceneryQualitySetting =
    contract::optionName(contract::OptionId::SceneryQuality);
// Antialiasing (true or false): the scene drawn with 4x multisampling, smooth model outlines.
inline constexpr std::string_view AntialiasingSetting =
    contract::optionName(contract::OptionId::Antialiasing);
// The models' textures (nearest, smooth or upscaled): the original's texels, filtered with
// mipmaps, or doubled by the upscaler and filtered (render::ModelRenderer::TextureFilter).
inline constexpr std::string_view TextureFilterSetting =
    contract::optionName(contract::OptionId::TextureFilter);
inline constexpr std::string_view RenderScaleSetting =
    contract::optionName(contract::OptionId::RenderScale);
inline constexpr std::string_view FrameLimitSetting =
    contract::optionName(contract::OptionId::FrameLimit);
inline constexpr std::string_view AutoQualitySetting =
    contract::optionName(contract::OptionId::AutoQuality);
// Options › Graphics (apps/docs/architecture/software-mode.md#presets); the preset is "custom" when
// none matches, and the reason is empty when the automatic quality is not choosing.
inline constexpr std::string_view GraphicsPresetSetting =
    contract::optionName(contract::OptionId::GraphicsPreset);
inline constexpr std::string_view GraphicsModeSetting = "graphics.mode";
inline constexpr std::string_view GraphicsGpuSetting = "graphics.gpu";
inline constexpr std::string_view GraphicsAutoReasonSetting = "graphics.auto_reason";

enum class ShadowMode : std::uint8_t { Off, Round, Sun };
enum class SceneryQuality : std::uint8_t { Smooth, Upscaled };
enum class TextureFilter : std::uint8_t { Nearest, Smooth, Upscaled };

[[nodiscard]] std::optional<ShadowMode> parseShadowMode(std::string_view name);
[[nodiscard]] std::string_view shadowModeName(ShadowMode mode);
[[nodiscard]] std::optional<SceneryQuality> parseSceneryQuality(std::string_view name);
[[nodiscard]] std::string_view sceneryQualityName(SceneryQuality quality);
[[nodiscard]] std::optional<TextureFilter> parseTextureFilter(std::string_view name);
[[nodiscard]] std::string_view textureFilterName(TextureFilter filter);
[[nodiscard]] std::optional<int> parseRenderScale(std::string_view name);
[[nodiscard]] std::string renderScaleName(int percent);
[[nodiscard]] std::optional<int> parseFrameLimit(std::string_view name);
[[nodiscard]] std::string frameLimitName(int framesPerSecond);

enum class GraphicsKnob : std::uint8_t {
  Shadows,
  EnhancedLighting,
  VividColors,
  SceneryQuality,
  Antialiasing,
  TextureFilter,
  RenderScale,
  FrameLimit,
  Weather,
  Count,
};
using GraphicsKnobs = std::bitset<static_cast<std::size_t>(GraphicsKnob::Count)>;

[[nodiscard]] constexpr std::size_t knobIndex(GraphicsKnob knob) {
  return static_cast<std::size_t>(knob);
}
[[nodiscard]] GraphicsKnobs unchosenKnobs(const UserSettings& settings);

// The renderer's filter for the option (render::ModelRenderer::TextureFilter).
[[nodiscard]] render::TextureFilter renderTextureFilter(TextureFilter filter);

struct GraphicsOptions;

// Gives a model renderer the options' texture filter: the field's and every 3D figure of the menus
// (the status page's partner and player, the save indicator's figure, the medal, the new game's
// host). It uploads the models' textures again only when the filter changes.
void applyTextureFilter(render::ModelRenderer& models, const GraphicsOptions& options);
// The same, and the upscaler's cache for the textures it loads from now on: for a renderer before
// its first model.
void prepareModels(render::ModelRenderer& models, const GraphicsOptions& options,
                   std::shared_ptr<const render::UpscaleCache> cache);

enum class GraphicsPreset : std::uint8_t { Performance, Balanced, Quality };

[[nodiscard]] std::optional<GraphicsPreset> parseGraphicsPreset(std::string_view name);
[[nodiscard]] std::string_view graphicsPresetName(GraphicsPreset preset);
[[nodiscard]] std::optional<GraphicsPreset> lighterPreset(GraphicsPreset preset);

struct GraphicsOptions {
  ShadowMode shadows = ShadowMode::Sun;
  bool enhancedLighting = true;
  bool vividColors = true;
  SceneryQuality sceneryQuality = SceneryQuality::Upscaled;
  bool antialiasing = true;
  TextureFilter textureFilter = TextureFilter::Upscaled;
  int renderScale = 100;
  int frameLimit = 0;
  bool autoQuality = false;

  friend bool operator==(const GraphicsOptions&, const GraphicsOptions&) = default;
};

// The options a run starts with: the saved ones, the defaults for those not saved. A saved shadow
// mode that is not one is logged and starts with the default.
[[nodiscard]] GraphicsOptions startGraphicsOptions(const UserSettings& settings);

// The preset's look on the given knobs; the frame limit and the automatic quality stay as they are.
// Quality is the default look.
[[nodiscard]] GraphicsOptions withPreset(GraphicsOptions options, GraphicsPreset preset,
                                         GraphicsKnobs knobs);
[[nodiscard]] std::optional<GraphicsPreset> presetOf(const GraphicsOptions& options);

// The low-performance preset (--low-performance, apps/docs/architecture/render.md): every heavy
// option off, for weak GPUs and old iGPUs that drop frames or crash on the enhanced look. The
// player can still turn each one back on in the menus; this only changes what a run starts with.
[[nodiscard]] GraphicsOptions potatoGraphicsOptions();

// The options with a command line's --graphics on top: a comma-separated list of
// shadows=off|round|sun, lighting=on|off, colors=on|off, scenery=smooth|upscaled, aa=on|off,
// textures=nearest|smooth|upscaled, scale=100|75|50, fps=off|30|60 and auto=on|off. Nothing when
// the text is not one.
[[nodiscard]] std::optional<GraphicsOptions> withGraphicsFlag(GraphicsOptions options,
                                                              std::string_view text);

// The options GraphicsChanger::change takes.
inline constexpr auto GraphicsOptionIds = std::to_array<contract::OptionId>({
    contract::OptionId::Shadows,
    contract::OptionId::EnhancedLighting,
    contract::OptionId::VividColors,
    contract::OptionId::SceneryQuality,
    contract::OptionId::Antialiasing,
    contract::OptionId::TextureFilter,
    contract::OptionId::RenderScale,
    contract::OptionId::FrameLimit,
    contract::OptionId::GraphicsPreset,
    contract::OptionId::AutoQuality,
});

// Changes the options while the game runs, publishes them to the UI and saves them with the other
// settings.
class GraphicsChanger {
public:
  // settingsFile is where the choices are saved; nothing for runs that must not touch the user's
  // settings (autotests). The settings must outlive the changer.
  GraphicsChanger(UserSettings& settings, std::optional<std::filesystem::path> settingsFile,
                  GraphicsOptions start);

  [[nodiscard]] const GraphicsOptions& options() const { return options_; }

  // Changes one of the GraphicsOptionIds (a value of the wrong kind or an unknown mode changes
  // nothing) and publishes what is in use.
  void change(contract::OptionId option, const ui::UiValue& value, ui::Ui& ui);
  // Publishes the nine settings.
  void publish(ui::Ui& ui) const;

  void setAutomatic(GraphicsKnobs knobs) { automatic_ = knobs; }
  [[nodiscard]] GraphicsKnobs automatic() const { return automatic_; }
  void release(GraphicsKnob knob) { automatic_.reset(knobIndex(knob)); }
  void applyAutomatic(const GraphicsOptions& tuned, ui::Ui& ui);
  // The automatic quality's own preset, for a weak graphics card (GraphicsOptions.cpp).
  [[nodiscard]] std::optional<GraphicsPreset> automaticPreset() const { return automaticPreset_; }
  void setAutomaticPreset(GraphicsPreset preset) { automaticPreset_ = preset; }

private:
  void save();

  UserSettings* settings_;
  std::optional<std::filesystem::path> settingsFile_;
  GraphicsOptions options_;
  GraphicsKnobs automatic_;
  std::optional<GraphicsPreset> automaticPreset_;
};

} // namespace dwe::app
