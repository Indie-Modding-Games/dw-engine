# 0027. The launcher on Android, reading the disc on the device

- **Status:** Proposed
- **Date:** 2026-11-29
- **Amends:** [ADR 0013](0013-native-pc-game.md), which left mobile out

## Context

[ADR 0013](0013-native-pc-game.md) made the game a native PC game and left mobile out. Players asked to play on their
phones. The launcher is Tauri 2, which builds Android apps, and `dwx` is portable C++26 with no window or GPU. Running
the game itself on Android is separate work, done by another developer; it needs the player's extracted content on the
device and a launcher to start it from.

## Decision

The launcher builds as an Android APK with the same screens as on PC. It reads the player's disc on the device: the
image is picked with Android's file picker, copied to the app's storage and read by `dwx`, cross-compiled with the
NDK (r30, LLVM 22) and shipped in the APK as `libdwx.so`, which the launcher runs as on PC. The extracted content stays
in the app's private storage, at a fixed path. PC-only parts (downloading the game, updating the launcher, the GPU
check) are hidden on Android. The game plugs in later as an activity of the same app that answers a `PLAY` intent;
until it exists, *Play* says the game is not available on this device yet. The details and the hand-off contract are
in [Android launcher](../architecture/android.md).

## Consequences

- One code base: the launcher's Android parts are `cfg(target_os = "android")` branches and a Gradle project, and
  `dwx` gets a build option that builds only it (`DWE_DWX_ONLY`).
- CI gains an Android workflow on GitHub's runners (`android.yml`, since moved to
  [dw-android](https://github.com/Indie-Modding-Games/dw-android)); the project's containers stay without the SDK.
- Players can prepare their content on a phone before the game runs there.
- Every new launcher feature has to work on Android or be hidden there.

## Alternatives rejected

- **Extracting on a PC and copying the content to the phone:** two devices and a manual step for the player.
- **The game as a second APK:** it could not read the launcher's private storage without a `FileProvider`, and the
  player would install two apps.
- **An Android-only launcher in Kotlin:** a second launcher to keep in step with the PC one.
