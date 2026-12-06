#pragma once

#include <ModelRenderer.hpp>
#include <OptionId.hpp>
#include <UpscaleCache.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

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
// once per map by the engine's upscaler and resampled (render::MapHdScenery::Quality).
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

} // namespace dwe::app
