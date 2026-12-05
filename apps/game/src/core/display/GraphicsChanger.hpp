#pragma once

#include <GraphicsOptions.hpp>
#include <OptionId.hpp>
#include <Ui.hpp>

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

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

enum class GraphicsPreset : std::uint8_t { Performance, Balanced, Quality };

[[nodiscard]] std::optional<GraphicsPreset> parseGraphicsPreset(std::string_view name);
[[nodiscard]] std::string_view graphicsPresetName(GraphicsPreset preset);
[[nodiscard]] std::optional<GraphicsPreset> lighterPreset(GraphicsPreset preset);

// The options a run starts with: the saved ones, the defaults for those not saved. A saved shadow
// mode that is not one is logged and starts with the default.
[[nodiscard]] GraphicsOptions startGraphicsOptions(const UserSettings& settings);

// The preset's look on the given knobs; the frame limit and the automatic quality stay as they are.
// Quality is the default look.
[[nodiscard]] GraphicsOptions withPreset(GraphicsOptions options, GraphicsPreset preset,
                                         GraphicsKnobs knobs);
[[nodiscard]] std::optional<GraphicsPreset> presetOf(const GraphicsOptions& options);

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
