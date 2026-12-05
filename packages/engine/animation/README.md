# animation

Plays the animations of the models `assets` loads: it samples the clips, blends the poses, makes the partner clips
from a donor's and reshapes a model to the original's proportions (the chibi style). Depends on `assets` and `core`
(`systems` layer, target `dwe::animation`). Documentation: [modules/engine/animation](https://indie-modding-games.github.io/dw-engine/modules/engine/animation).

## Public files

- `AnimationChibi.hpp`: the chibi style: classify a model's body, measure it, build its rig and pose it
- `AnimationClipSampling.hpp`: sampling a clip into node transforms, joint matrices and root motion
- `AnimationClipSynthesis.hpp`: `addPartnerClips`, the partner's clips made from a donor's
- `AnimationPlayer.hpp`: `AnimationPlayer`, the clip being played, its fades and the skinned pose

## Diagram

```mermaid
graph LR
  Game -->|play, advance| AnimationPlayer
  AnimationPlayer --> ClipClock
  AnimationPlayer --> PoseFade
  AnimationPlayer --> SkinPose
  AnimationPlayer -->|sampleClip| AnimationClipSampling
  Game -->|buildChibiRig| AnimationChibi
  AnimationChibi --> ChibiDetect --> ChibiFit --> ChibiFloor
  Game -->|addPartnerClips| AnimationClipSynthesis
  AnimationClipSynthesis --> SynthesisRetarget
  AnimationClipSynthesis --> SynthesisProcedural
```

## Build

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter animation
packages/tooling/dev.sh test --filter animation       # its tests (ctest label animation)
packages/tooling/dev.sh test --filter ...animation    # and those of everything that depends on it
```
