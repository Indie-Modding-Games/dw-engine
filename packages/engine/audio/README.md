# audio

Sound: the output to the device, the mixer, the voices, the music and the volumes. The game thread asks through
`Audio` and the mixer applies the orders on the audio thread. Depends on `assets`, `core` and `platform` (`systems`
layer, target `dwe::audio`). Documentation: [modules/engine/audio](https://indie-modding-games.github.io/dw-engine/modules/engine/audio).

## Public files

- `Audio.hpp`: `Audio`, the game thread's side: voices, music, volumes and reverb
- `AudioClip.hpp`: `Clip`, a playable sound, and `checkClip`
- `AudioMixing.hpp`: the mixer's constants, the buses and the volume controls
- `AudioOutput.hpp`: the `Output` interface, `NullOutput` and `openDeviceOutput` (SDL)
- `AudioVoice.hpp`: `PlayRequest` and `VoiceId`
- `AudioWavOutput.hpp`: an output that writes the mix to a WAV file
- `EffectBank.hpp`: the sound bank that turns sound ids into voices
- `SoundFont.hpp`: a SoundFont loaded for the music synthesizer

## Diagram

```mermaid
graph LR
  Game -->|play, setVolume| Audio
  Audio -->|orders| Mixer
  Mixer -->|ends, positions| Audio
  Mixer --> VoicePlayer
  Mixer --> MusicPlayer
  Mixer --> ChipReverb
  Mixer -->|frames| Output
```

## Build

```sh
packages/tooling/dev.sh build --filter audio
packages/tooling/dev.sh test --filter audio       # its tests (ctest label audio)
packages/tooling/dev.sh test --filter ...audio    # and those of everything that depends on it
```
