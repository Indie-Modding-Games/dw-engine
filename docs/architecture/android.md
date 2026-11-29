# Android

dwe also runs on Android phones and tablets. As on PC, the player installs one app, brings their own disc image and
the app reads it on the device; nothing of the original game is in the app. The decision is in
[ADR 0027](../adr/0027-android-as-a-target.md); this page says how the pieces fit, how the app is built and what does
not work yet.

## One APK: the launcher and the game

On PC the launcher is a program of its own that downloads the game and starts it as another program. Android has no
separate programs to start, so the APK holds both, as two activities of one app:

| Part | What it is on Android | Where it comes from |
|---|---|---|
| Launcher | `MainActivity`, the Tauri 2 activity with the launcher's web UI | `apps/launcher` (the same crate as on PC, built as `libdwe_launcher.so`) |
| Game | `GameActivity`, an SDL3 activity, in a process of its own (`:game`) | `apps/game` built as `libmain.so` (its `main` is `SDL_main`) plus `libSDL3.so` |
| Disc reader | `libdwx.so`, the `dwx` program under a library's name | `apps/dwx` |
| Team packs | `assets/packs/` in the APK, copied to the app's storage when the app version changes | `content/packs` cooked into `.pak` files, as in a PC package |

The game runs in its own process so a crash of the game never takes the launcher with it, and SDL's global state
never meets the WebView's. **Play** in the launcher asks `MainActivity` (through JNI, from Rust) to start
`GameActivity` with the same command line the PC launcher passes to `dwe-game` (`--content`, `--mods`, the graphics
flags); `GameActivity.getArguments()` hands it to `SDL_main`. When `SDL_main` returns, the activity ends its process,
and the launcher reads `logs/game.log` and the exit code file the game leaves, as it reads the exit code on PC.

The launcher's PC-only parts are left out of the Android build: downloading and updating the game (the game is in the
APK and is updated with it), updating the launcher itself, the system keyring, the driver pages and the system check
that starts the game as a separate program. The APK is updated as a whole, outside the launcher.

## Processor, Android version and graphics

| Item | Choice | Why |
|---|---|---|
| ABI | `arm64-v8a`; `x86_64` only for the emulator in CI | Every phone with a GPU that can run the renderer is 64-bit ARM |
| Minimum Android | API 29 (Android 10) | `posix_spawn` and `aligned_alloc` in bionic (API 28), the rule that only the app's library folder may hold programs (W^X, from API 29) is the only one to follow, and the Vulkan loader takes 1.1 and later |
| Target | API 36 | What the stores ask for new apps |
| Page size | 16 KB aligned libraries | NDK r28 and later align by default; Android 15 devices with 16 KB pages need it |
| Vulkan | 1.3, or 1.2 with `VK_KHR_dynamic_rendering` and `VK_KHR_synchronization2` (the compatible path) | The renderer needs bindless descriptors and buffer device addresses ([ADR 0019](../adr/0019-bindless-descriptors.md)), which Adreno 6xx and later, Mali-G7x and later and Xclipse drivers have. The 1.4 path stays for desktop drivers: the game tries it first, as on PC, and most phones answer with 1.3 |

The game checks the GPU at start exactly as on PC ([graphics diagnosis](graphics-diagnosis.md)): a phone without
the features above gets the same message, not a crash. The software mode with lavapipe is a desktop feature and is
not in the APK. The Android Vulkan profile for 2022 (`VP_ANDROID_baseline_2022`) does not promise buffer device
addresses or descriptor indexing, so the store listing names the GPUs instead of an Android version.

## Toolchain: NDK r30 and C++26

The engine is written in C++26 against Clang and libc++ 22 ([ADR 0002](../adr/0002-cpp26.md)). The NDK ships its
own Clang and libc++ built from the same LLVM revision, so the Android build uses them, with `c++_static` (libc++
linked into each `.so`, as libc++ is linked statically on Linux and macOS):

- **NDK r30** (`30.0.16248370`, LLVM `clang-r574158c`, the LLVM 22 development branch). It knows every language
  feature the engine uses, and its libc++ has the library parts the engine leans on: `std::print`, `std::format`,
  `std::expected`, `std::ranges::to` and `contains`, `std::jthread` and `std::stop_token` (stable since libc++ 20,
  without `-fexperimental-library`) and floating-point `std::from_chars`. The first CI build is the real check; what
  it finds is listed under [What does not work yet](#what-does-not-work-yet).
- The dependencies come from vcpkg with two overlay triplets, `arm64-android-libcxx` and `x64-android-libcxx`
  (`tooling/triplets/`), that chain vcpkg's Android toolchain (the NDK's `android.toolchain.cmake`) with
  `ANDROID_PLATFORM=29` and `ANDROID_STL=c++_static`. SDL3 is the only shared library: SDL's Java activity loads it
  by name.
- On Android the Vulkan loader is the system's `libvulkan.so`, so `vulkan-loader` and the validation layers are not
  installed for Android (`vcpkg.json` platform filters).

When the NDK lags behind what the engine uses, in this order:

1. **A small shim in `core`**, as the engine already does for floating-point `std::from_chars` on older Apple libc++
   (`core/number_text.hpp`): a function of our own behind the same name, chosen at compile time.
2. **A newer NDK** (its canary builds track LLVM's main branch).
3. **Our own Clang and libc++**: LLVM's release built for `aarch64-linux-android29` against the NDK's sysroot, with
   libc++ and libc++abi built by LLVM's runtimes build, as `scripts/package/macos_cross_libs.sh` does for Intel
   Macs. It costs one cached CI job and frees the engine from the NDK's schedule.

## The player's disc

1. **Import.** The launcher's *Install from disc* opens Android's file picker (the Storage Access Framework,
   `ACTION_OPEN_DOCUMENT` with several files allowed, so a CUE sheet and its BIN files come together). Android gives
   the app a stream, not a path, and a CUE sheet names its BIN files by path, so the launcher copies the picked files
   into `files/disc/` in the app's storage and checks the free space first (the image plus the extracted content,
   about 1.5 GB).
2. **Extract.** The launcher runs `libdwx.so identify`, `extract --progress` and `cook-pak` on the copy, exactly as on
   PC. Android only lets an app start programs from its own library folder, so `dwx` is packaged as a library
   (`libdwx.so`) and the APK keeps its libraries extracted (`useLegacyPackaging`), which puts it in
   `nativeLibraryDir` as a file that can be run.
3. **Clean up.** After a good install the copy of the disc is deleted unless the player asks to keep it; the install
   record still names it, and reading the disc again (a new extractor version) asks for it with the picker.

## Storage

Everything lives in the app's internal storage (`Context.getFilesDir()`, private to the app, removed with it):

| Path | What |
|---|---|
| `files/settings.json` | The launcher's settings |
| `files/dwe/content/` | The installed content (`base.pak` and the install record) |
| `files/dwe/logs/` | The launcher's and the game's logs |
| `files/packs/` | The team packs copied from the APK's assets |
| `files/bin/` | Empty: the game's executable folder, so the packs are found next to it as in a PC package |
| `files/disc/` | The copy of the disc while it is read |
| SDL's preference path | The game's saves and settings |

`MainActivity` gives these folders to the Rust side through the environment (`DWE_ANDROID_FILES`,
`DWE_ANDROID_LIBS`) before the launcher starts, so no Rust code needs JNI to find them.

## Controls

Gamepads (Bluetooth or USB) already work: SDL3 reads them on Android as on PC and the input layer maps them to
actions ([ADR 0014](../adr/0014-gamepads-and-input.md), [controls](controls.md)). Touch gets an **on-screen pad**:
a device of the input layer like the keyboard or a gamepad, drawn by the UI over the game, that turns SDL's touch
events into the same actions (stick, the four face buttons, shoulders, Start and Select). The button prompts show it
as the device in use; it hides while a gamepad is used and comes back with the next touch. Android's Back button is
the cancel action. A keyboard and a mouse plugged into a tablet work as on PC.

## Building

`.github/workflows/android.yml` builds the APK on GitHub's runners; the project's containers have no Android SDK.
It runs on pushes to `feat/android` and by hand (`workflow_dispatch`):

1. **game-libs** (one job per ABI): NDK r30 and the vcpkg Android triplet build `libmain.so`, `libSDL3.so` and
   `libdwx.so` (`android-arm64-release` and `android-x64-release` presets). The vcpkg binary cache and ccache are kept
   between runs.
2. **apk**: JDK 17, the Android SDK, the Rust Android targets and the Tauri CLI build the launcher
   (`tauri android build --debug`) with the game's libraries and SDL's Java activity in the same Gradle project, signed
   with the debug key. The APK is uploaded as the `dwe-android-debug` artifact.
3. **smoke**: an `x86_64` emulator (SwiftShader for Vulkan) installs the APK, opens the launcher, starts the game and
   uploads the screenshots as `dwe-android-screens`. Without a disc the game stops at the first-start screen that asks
   for it, which is as far as CI can go.

## What does not work yet

- Online co-op, versus and add-ons that use the network are built but have not been tried on a phone.
- The developer tools (the control socket, F12 reports, the developer menu) need a keyboard.
- The mods folder and the player's custom images need a file picker of their own; they are left out at first.
- A release build signed with the project's key, and publishing it, are a later step.
