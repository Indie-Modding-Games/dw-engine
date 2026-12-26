#pragma once

#include <AudioOutput.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <string_view>

#include "core/settings/OptionContext.hpp"
#include "core/settings/VolumeSetting.hpp"

namespace dwe::app {

// The options of what the game sounds like: the reverb and the music's, the effects' and the
// nature's volumes.
class SoundOptions {
public:
  static constexpr std::string_view Name = "sound_options";
  static constexpr auto routes() {
    using contract::OptionId;
    using S = SoundOptions;
    return routing::commands(
        routing::on<OptionId::Reverb>(&S::volumeOption<&VolumeChanger::changeReverb>),
        routing::on<OptionId::MusicVolume>(&S::volumeOption<&VolumeChanger::changeMusic>),
        routing::on<OptionId::EffectsVolume>(&S::volumeOption<&VolumeChanger::changeEffects>),
        routing::on<OptionId::NatureVolume>(&S::volumeOption<&VolumeChanger::changeNature>));
  }

  SoundOptions(const OptionContext& context, audio::Audio& sound)
      : context_{context}, volumes_{context.config.settings, context.config.file, sound} {}

  void publish() { volumes_.publish(context_.ui); }

private:
  template <void (VolumeChanger::*Change)(const ui::UiValue&, ui::Ui&)>
  void volumeOption(const ui::UiValue& value) {
    (volumes_.*Change)(value, context_.ui);
  }

  OptionContext context_;
  VolumeChanger volumes_;
};

} // namespace dwe::app
