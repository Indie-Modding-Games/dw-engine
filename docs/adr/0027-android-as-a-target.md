# 0027. Android as a second target, with one APK for the launcher and the game

- **Status:** Proposed
- **Date:** 2026-11-29
- **Amends:** [ADR 0013](0013-native-pc-game.md), which left mobile out

## Context

[ADR 0013](0013-native-pc-game.md) made the game a native PC game and left mobile out. Players asked to play on their
phones, and most of the engine already fits: SDL3 runs on Android, the renderer is Vulkan, input is action-based
([ADR 0014](0014-gamepads-and-input.md)) and the launcher is Tauri 2, which builds Android apps. What does not fit is
the shape of the PC release: a launcher program that downloads the game and starts it as another program, and a
player who can point it at a disc image on their disk.

## Decision

Android is a second target, after PC. The deliverable is **one APK** with the Tauri launcher as its main activity and
the game as an SDL3 activity in a process of its own, plus `dwx` as a program inside the APK's library folder. The
player picks their disc image with Android's file picker, the app copies it to its private storage and reads it there
with `dwx`, as on PC. The game is built with the NDK's Clang and libc++ (r30, LLVM 22) for `arm64-v8a`, Android 10
(API 29) and later, Vulkan 1.3 or the 1.2 compatible path. Touch gets an on-screen pad as one more device of the
input layer; gamepads work through SDL. The PC experience of ADR 0013 does not change: PC stays the main target and
nothing of it is cut for the phone. The details are in [Android](../architecture/android.md).

## Consequences

- The game and the launcher keep one code base; the Android parts are a platform layer (`#ifdef __ANDROID__` in
  `platform`, `cfg(target_os = "android")` in the launcher) and a Gradle project, not a fork.
- The APK carries the game, so the launcher's download and update of the game, and its own updates, are PC only; an
  Android release ships a new APK.
- CI gains an Android workflow on GitHub's runners (`android.yml`) with the NDK, the SDK and an emulator; the
  project's containers stay without them.
- Every new player-facing feature has to work with touch, or say that it needs a gamepad or a keyboard.
- When the NDK's libc++ lags behind the C++26 the engine uses, the gap is closed with a shim in `core`, a newer NDK
  or our own LLVM build for Android, in that order.

## Alternatives rejected

- **The game as a second APK that the launcher installs:** two installs for the player, and Android asks for
  permission to install apps from unknown sources.
- **Only the game, without the launcher:** the disc import, the settings and the add-on manager would have to be
  written again in the game's UI.
- **An Android-only launcher in Kotlin:** a second launcher to keep in step with the PC one.
- **OpenGL ES for older phones:** a second renderer; phones without Vulkan 1.2 are a shrinking group.
