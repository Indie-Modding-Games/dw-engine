# Android launcher

The launcher (`apps/launcher`, Tauri 2) also builds as an Android app. It does on a phone what it does on PC: it reads
the player's own disc image with `dwx`, with the same screens, choices and progress, and keeps the extracted content
ready for the game. Nothing of the original game is in the app. The decision is in
[ADR 0027](../adr/0027-android-as-a-target.md). The game is in the same APK, as a second activity in its own process:
this page ends at the [hand-off](#hand-off-to-the-game), and
[android-launcher-bridge.md](android-launcher-bridge.md) describes the one-app build, the content writes and the game's
side.

## What the APK holds

| Part | On Android | From |
|---|---|---|
| Launcher | `MainActivity`, Tauri's activity with the launcher's web UI | `apps/launcher` (the same crate as on PC, built as `libdwe_launcher.so`) |
| Disc reader | `libdwx.so`: the `dwx` program under a library's name, one per ABI | `apps/dwx`, cross-compiled with the NDK |
| Game | `DweActivity` (SDL, process `:game`) with `libdwe-game.so` and the team's packs | `apps/game`, staged by `scripts/stage_android_game.sh`; a CI APK has none of it |

Android only lets an app run programs from its own library folder, so `dwx` is packaged as `lib/<abi>/libdwx.so` and
the APK keeps its libraries extracted (`useLegacyPackaging`). Android then installs it in the app's
`nativeLibraryDir`, from where the launcher runs it with `std::process::Command`, exactly as on PC: `dwx identify`,
`dwx extract --progress` and `dwx cook-pak --progress`, with the same progress lines.

The extraction is what makes `useLegacyPackaging` necessary. Without it, the libraries stay compressed inside the APK and
Android's linker loads them from there, which is enough for the launcher's own `libdwe_launcher.so` but not for `dwx`: a
program needs a real file on disk to start, and an app may only start one from `nativeLibraryDir`. The setting covers
every library of the APK, so the launcher's is extracted too; installed, the two take about 40 MB (25 MB the launcher,
15 MB `dwx`), against about 20 MB for the compressed APK. Running `dwx` as a library through JNI instead would let both
stay compressed, but it would need a second entry point to `dwx` and lose the separate process that keeps a crash in
`dwx` from closing the launcher.

## The player's disc

The *Install from disc* screen is the PC one. Only how the file arrives changes:

1. **Pick.** The button opens Android's file picker (the Storage Access Framework). Several files may be picked at
   once, so a CUE sheet comes with its BIN files; a single BIN, ISO or a ZIP or 7z archive works as on PC.
2. **Copy.** Android gives the app streams (`content://` addresses), not paths, and a CUE sheet names its BIN files by
   path, so the launcher copies the picked files, by name, into `files/tmp/disc/` first, after checking the free space
   (`GamePlugin.pickedOpen` hands Rust a file descriptor for each address). A CUE sheet whose BIN files were not all
   picked is refused with the missing names. The copy shows as a step of the same progress bar.
3. **Extract.** From there it is the PC flow on the copy: identify, extract, cook `base.pak`, the same errors (another
   region, not the game, a damaged image) and the same results.
4. **Write.** The cooked result is written into `files/content` by `DirectStorage` (hashes, journal, rollback:
   [android-launcher-bridge.md](android-launcher-bridge.md#writing-the-content-directstorage)).
5. **Clean up.** Once the read ends, well or not, the copy is deleted: it is as large as the disc. The install record still names
   it, so when a new `dwx` must read the disc again the launcher shows the PC notice that the disc moved, and the player
   picks it again.

## Where the files live

Everything is in the app's internal storage (`Context.getFilesDir()`, private to the app and removed with it).
`MainActivity` gives the folders to the Rust side through the environment before the launcher starts
(`DWE_ANDROID_FILES`, `DWE_ANDROID_LIBS` and `DWE_ANDROID_GAME`), so finding them needs no JNI. The launcher's data
folder **is** `files/` itself (not a `dwe/` folder inside it), so the launcher and the game read the same layout and an
install that already held the game's data keeps it (decision of 2026-11-30, see the bridge page).

| Path (under `files/`) | What |
|---|---|
| `config/indie-modding-games/dwe-launcher/settings.json` | The launcher's settings (and the add-on and beta-key state) |
| `content/base.pak` | The player's extracted content, cooked (ADR 0017) |
| `content/install.yaml` | The install record: the extractor version and the disc it was read from |
| `packs/` | The team's packs, copied from the APK by `DweActivity` |
| `logs/launcher.log` | The launcher's log; `dwx`'s output goes there too |
| `saves/`, `settings.yaml` | The game's own |
| `tmp/disc/`, `stage/`, `retired/` | The launcher's work while a disc is read and written |
| `game.running` | The game's lock: its pid while it runs |

## Hand-off to the game

The game is an activity of this same app, so it reads `files/content` directly. The contract:

- **Discovery.** The game's activity (`DweActivity`) declares an intent filter with the action
  `org.indiemoddinggames.dwe.action.PLAY` and the category `DEFAULT`. `MainActivity` looks for it in its own package
  (`setPackage`) at start and tells the launcher through `DWE_ANDROID_GAME` (`1` when it is found **and**
  `libdwe-game.so` is in the library folder: an APK built by CI has the launcher and `dwx` only).
- **Play.** With the game found, *Play* (`GamePlugin.launchGame`) starts that activity with the string array extra
  `org.indiemoddinggames.dwe.extra.ARGS`: the command line the PC launcher gives `dwe-game`, namely
  `--content <files>/content`, the graphics flags the player chose (or the automatic preset's) and the extra arguments.
  `DweActivity.getArguments()` hands that array to the game's `main`. The game writes its own saves and settings, as on PC.
- **Without the game.** *Play* is replaced by a disabled *Not available on this device yet* and a notice says the
  disc is read and kept ready. Installing from the disc still works, so the content waits for the game.
- **Exit.** The game reports problems in its own log; quitting goes back to the launcher (`RestartActivity`).

A game shipped as another package could use the same action without `setPackage`, but it could not read the
launcher's private storage: it would need a `FileProvider` grant for `content`. One APK avoids that.

## What is desktop-only

| PC feature | On Android |
|---|---|
| Downloading, updating and rolling back the game | Hidden: there are no game packages for Android to download; the game is in the APK |
| The launcher updating itself | Hidden: the APK is updated as a whole, outside the launcher |
| The GPU check, the graphics steps, the launch mode and the driver pages | Replaced: the phone's declared Vulkan version and its GPU name give the check, and an automatic graphics preset (`graphics_preset.rs`) the flags; no driver pages, no steps |
| Extra arguments and environment variables for the game | The arguments reach the game; environment variables do not (the game starts through an intent) |
| Moving the data folder, opening the logs folder | Disabled: the storage is private and fixed |
| The beta key kept in the system keyring by older launchers | Not read: Android has no such keyring; a key built into the launcher works |
| News, the release check, settings, languages | As on PC |
| Add-ons | Listed, turned on and off and run as on PC; installing one from a file needs the same copy as the disc and comes later |
| The player's custom images | Later: they need a picker for folders |

The launcher's backend decides these per platform (`cfg(target_os = "android")`) and the status it sends the page
says it runs on Android (`platform` is `android-aarch64` or `android-x86_64`), which the page uses to hide what does
not apply. Every new string is in the nine languages.

## Building

`.github/workflows/android.yml` builds the APK on GitHub's runners; the project's containers have no Android SDK. It
runs on pushes to `main` that touch the launcher, `dwx` or their libraries, and by hand (`workflow_dispatch`):

Only the launcher and `dwx` are built there. `scripts/android.sh` builds the whole app on a developer's machine (the engine's
library, the cooked packs and the phone's `dwx`, staged by `scripts/stage_android_game.sh`), so the CI APK has no game.

1. **dwx** (one job per ABI): the NDK and two vcpkg overlay triplets (`arm64-android-libcxx`, `x64-android-libcxx`)
   build only `dwx` and the libraries it needs (`DWE_DWX_ONLY`, with the manifest `tooling/android/vcpkg.json`):
   `core`, `assets`, `scene`, `field` (the map rules the reach check reads), `formats`, libyaml, EnTT, glm, lodepng, cgltf, zstd, Opus, libopusenc, KTX, AV1 and Lua.
2. **apk**: JDK 17, the Android SDK, the Rust Android targets and the Tauri CLI build the launcher
   (`tauri android build --debug`) with `libdwx.so` in `jniLibs`, signed with the debug key and without the Rust debug info. One APK per ABI
   (`arm64-v8a`, `x86_64`) makes the `dwe-android-launcher` artifact.

## The NDK and C++26

`dwx` is C++26 built with Clang and libc++ 22 on PC ([ADR 0002](../adr/0002-cpp26.md)). The NDK ships its own Clang
and libc++ from one LLVM revision; **NDK r30** (`30.0.16248370`, LLVM `clang-r574158c`, the LLVM 22 development
branch) is the one used, with `c++_static` (libc++ linked into `libdwx.so`, as libc++ is linked statically on Linux and
macOS), Android 13 (API 33) as the minimum of the app (the game's) and 16 KB aligned pages. When it lags behind what the code uses, in this
order: a small shim in `core`, as the engine has for floating-point `std::from_chars` on older Apple libc++
(`core/number_text.hpp`); a newer NDK; or our own Clang and libc++ built for Android against the NDK's sysroot, as
`scripts/package/macos_cross_libs.sh` does for Intel Macs.

## Versions and devices

| Item | Choice | Why |
|---|---|---|
| ABI | `arm64-v8a`; `x86_64` for the emulator | Phones are 64-bit ARM; CI's emulator is x86_64 |
| Minimum Android | API 33 (Android 13) | The game needs Vulkan 1.3, which Android 13 phones carry. The launcher alone would work from API 29 (the rule that only the library folder may hold programs is settled there, and `posix_spawn` is in bionic from API 28): the API 29 of ADR 0027 is that of the launcher alone |
| Target | API 37 | The newest, as the Tauri template sets it; the stores ask for at least 35 |
