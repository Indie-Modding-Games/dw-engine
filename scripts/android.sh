#!/usr/bin/env bash
# One command for the Android build of the app: ONE app (package org.indiemoddinggames.dwe, ADR
# 0027) that holds the Tauri launcher (its home Activity) and the SDL engine (DweActivity,
# process :game). It compiles the engine's library (cmake, the android-arm64-release preset),
# stages it with the team's cooked packs and the phone's dwx, builds
# the APK with the launcher's Gradle project (apps/launcher/src-tauri/gen/android, which also
# compiles the engine's Java), installs it over the one on the phone and starts it. It removes the
# traps of doing it by hand: the NDK path cmake wants (Windows form) is not the one the packager
# wants (shell form), a build that fails quietly leaves the old APK, two builds at once break each
# other, and the APK is not checked against its inputs.
#
#   scripts/android.sh [command] [options]
#
#   doctor      check the tools (SDK, NDK, JDK, cmake, dwx, adb, cargo, Tauri CLI) and say what is
#               missing; builds nothing
#   build       compile libdwe-game.so and the phone's dwx (cmake --build, targets game and
#               dwx_cli)
#   package     stage the engine's pieces and build the APK (Gradle through the Tauri CLI),
#               checking it is newer than its inputs
#   install     install the APK over the app on the phone (adb install -r: files/content, saves
#               and packs stay), connecting over Wi-Fi if no device is listed
#   run         start the app (the launcher) on the phone and say whether it is alive after a few
#               seconds
#   log         the app's own lines of the phone's log
#   all         build + package + install + run (the default)
#
#   --serial <id>   the device (also ANDROID_SERIAL); needed only when more than one is connected
#   --release       (kept for compatibility: the one APK is a debug build signed with the debug key)
#   --no-run        with all/install: do not start the app
#   --dwx <path>    a dwx that runs on this machine (also DWE_DWX); looked for in the host builds
#                   when not given
#
# Besides the Android tools it needs cargo with the aarch64-linux-android target (rustup) and the
# Tauri CLI (`cargo tauri`, `tauri` on the PATH, DWE_TAURI_CLI=<path>, or ~/.dwe-tools/tauri-cli
# from `npm install @tauri-apps/cli@2`). It installs only this app's package, over itself: never a
# clear or an uninstall. The older packages of this work (com.indiemoddinggames.dwe,
# org.indie_modding_games.dwe_launcher) are not touched; they are orphaned, and only the user
# removes them.
#
# Environment: ANDROID_HOME / ANDROID_SDK_ROOT (or Android Studio's folder), DWE_ANDROID_NDK /
# ANDROID_NDK_HOME (the newest NDK of the SDK otherwise), VCPKG_ROOT for cmake. A second run while
# one is going stops at once.
set -euo pipefail

# Git Bash on Windows rewrites arguments that look like paths; the packager passes real Windows
# paths to the SDK tools.
unset MSYS_NO_PATHCONV

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
preset=android-arm64-release
build="$root/build/$preset"
lib="$build/apps/game/libdwe-game.so"
package_name=org.indiemoddinggames.dwe
# The launcher's Activity is the app's home; the Kotlin and the Java share the package (namespace of
# the Gradle project).
activity=org.indiemoddinggames.dwe.MainActivity
launcher_dir="$root/apps/launcher"
launcher_target="$root/build/launcher-android"
launcher_apk_dir="$launcher_dir/src-tauri/gen/android/app/build/outputs/apk/universal/debug"

command_name=all
serial="${ANDROID_SERIAL:-}"
run_after=1
dwx="${DWE_DWX:-}"
need_value() { [[ "$2" -ge 2 ]] || {
  echo "$1 needs a value (see --help)" >&2
  exit 2
}; }
for arg in "$@"; do
  case "$arg" in -h | --help)
    sed -n '2,/^set -euo/p' "${BASH_SOURCE[0]}" | sed '$d' | sed 's/^# \{0,1\}//'
    exit 0
    ;;
  *) ;;
  esac
done
while [[ $# -gt 0 ]]; do
  case "$1" in
    doctor | build | package | install | run | log | all)
      command_name="$1"
      shift
      ;;
    # The names of the two-app days.
    launcher-build)
      command_name=package
      shift
      ;;
    launcher)
      command_name=all
      shift
      ;;
    launcher-run)
      command_name=run
      shift
      ;;
    --serial)
      need_value "$1" $#
      serial="$2"
      shift 2
      ;;
    --release)
      shift
      ;;
    --no-run)
      run_after=0
      shift
      ;;
    --dwx)
      need_value "$1" $#
      dwx="$2"
      shift 2
      ;;
    *)
      echo "unknown option or command: $1 (see --help)" >&2
      exit 2
      ;;
  esac
done

fail() {
  echo "error: $*" >&2
  exit 1
}
say() { echo "== $*"; }
is_windows() { command -v cygpath >/dev/null 2>&1; }
winpath() { if is_windows; then cygpath -w "$1"; else echo "$1"; fi; }
# shellcheck disable=SC2012 # folder names of the SDK: plain version numbers
newest() { ls -1 "$1" | sort -V | tail -n1; }

# ---- tools
find_sdk() {
  local c
  for c in "${ANDROID_HOME:-}" "${ANDROID_SDK_ROOT:-}" \
    "${LOCALAPPDATA:+$(cygpath -u "$LOCALAPPDATA" 2>/dev/null)/Android/Sdk}" \
    "$HOME/Android/Sdk" "$HOME/Library/Android/sdk"; do
    [[ -n "$c" ]] && [[ -d "$c/build-tools" ]] && {
      echo "$c"
      return
    }
  done
}
find_ndk() {
  local sdk="$1" c
  for c in "${DWE_ANDROID_NDK:-}" "${ANDROID_NDK_HOME:-}"; do
    [[ -n "$c" ]] || continue
    is_windows && c="$(cygpath -u "$c" 2>/dev/null || echo "$c")"
    [[ -d "$c/toolchains" ]] && {
      echo "$c"
      return
    }
    echo "warning: the NDK named by the environment is not valid ($c has no toolchains);" \
      "using the SDK's newest" >&2
  done
  [[ -d "$sdk/ndk" ]] && [[ -n "$(ls -1 "$sdk/ndk" 2>/dev/null)" ]] \
    && echo "$sdk/ndk/$(newest "$sdk/ndk")"
}
# A dwx that runs on THIS machine (the APK's own is an Android program): the host builds' one, in
# this worktree or in the main clone beside it.
find_dwx() {
  local c p
  [[ -n "$dwx" ]] && {
    echo "$dwx"
    return
  }
  for p in "$root"/build/*/apps/dwx/dwx.exe "$root"/build/*/apps/dwx/dwx \
    "$root"/../dw-engine/build/*/apps/dwx/dwx.exe "$root"/../dw-engine/build/*/apps/dwx/dwx; do
    [[ -f "$p" ]] && [[ -x "$p" ]] && case "$p" in */android-*) ;; *)
      echo "$p"
      return
      ;;
    esac
  done
}

# cargo and rustup live in ~/.cargo/bin, which a shell started before they were installed does not
# have on its PATH.
cargo_path() {
  if [[ -d "$HOME/.cargo/bin" ]]; then
    case ":$PATH:" in *":$HOME/.cargo/bin:"*) ;; *) export PATH="$HOME/.cargo/bin:$PATH" ;; esac
  fi
}
# How to run the Tauri CLI: prints the command.
find_tauri() {
  local c
  cargo_path
  if [[ -n "${DWE_TAURI_CLI:-}" ]] && [[ -e "$DWE_TAURI_CLI" ]]; then
    echo "$DWE_TAURI_CLI"
    return
  fi
  if command -v cargo-tauri >/dev/null 2>&1; then
    echo "cargo tauri"
    return
  fi
  if command -v tauri >/dev/null 2>&1; then
    echo "tauri"
    return
  fi
  for c in "$HOME/.dwe-tools/tauri-cli/node_modules/.bin/tauri.cmd" \
    "$HOME/.dwe-tools/tauri-cli/node_modules/.bin/tauri"; do
    [[ -e "$c" ]] && {
      echo "$c"
      return
    }
  done
}

doctor() {
  local ok=1 sdk ndk d
  sdk="$(find_sdk || true)"
  if [[ -n "$sdk" ]]; then echo "SDK        $sdk (build-tools $(newest "$sdk/build-tools"))"; else
    echo "SDK        MISSING: set ANDROID_HOME"
    ok=0
  fi
  ndk=""
  [[ -n "$sdk" ]] && ndk="$(find_ndk "$sdk" || true)"
  if [[ -n "$ndk" ]]; then echo "NDK        $ndk"; else
    echo "NDK        MISSING: install one in the SDK or set DWE_ANDROID_NDK"
    ok=0
  fi
  if command -v javac >/dev/null 2>&1; then echo "JDK        $(javac -version 2>&1)"; else
    echo "JDK        MISSING: javac (JDK 17+)"
    ok=0
  fi
  if command -v cmake >/dev/null 2>&1; then echo "cmake      $(cmake --version | head -n1)"; else
    echo "cmake      MISSING"
    ok=0
  fi
  if command -v ninja >/dev/null 2>&1; then
    echo "ninja      $(ninja --version)"
  else
    echo "ninja      not on PATH (cmake may bring its own)"
  fi
  if [[ -n "${VCPKG_ROOT:-}" ]]; then
    echo "VCPKG_ROOT $VCPKG_ROOT"
  else
    echo "VCPKG_ROOT not set (the preset may need it)"
  fi
  d="$(find_dwx || true)"
  if [[ -n "$d" ]]; then echo "dwx (host) $d"; else
    echo "dwx (host) MISSING: pass --dwx or build the dwx_cli target of a host preset"
    ok=0
  fi
  if command -v adb >/dev/null 2>&1; then
    echo "adb        $(adb version | head -n1) | devices:" \
      "$(adb devices | awk 'NR>1 && $2=="device" && $1 !~ /_adb-tls-connect/{printf "%s ", $1}')"
  else
    echo "adb        MISSING (platform-tools)"
    ok=0
  fi
  cargo_path
  if command -v cargo >/dev/null 2>&1; then echo "cargo      $(cargo --version)"; else
    echo "cargo      MISSING (launcher only): install rustup (https://rustup.rs)"
    ok=0
  fi
  if command -v rustup >/dev/null 2>&1; then
    if rustup target list --installed 2>/dev/null | grep -qx aarch64-linux-android; then
      echo "rust target aarch64-linux-android installed"
    else
      echo "rust target MISSING (launcher only): rustup target add aarch64-linux-android"
      ok=0
    fi
  else
    echo "rustup     MISSING (launcher only)"
    ok=0
  fi
  d="$(find_tauri || true)"
  if [[ -n "$d" ]]; then echo "tauri CLI  $d ($($d --version 2>&1 | head -n1))"; else
    echo "tauri CLI  MISSING (launcher only): cargo install tauri-cli --version '^2' --locked," \
      "or npm install @tauri-apps/cli@2 in ~/.dwe-tools/tauri-cli"
    ok=0
  fi
  if [[ -f "$lib" ]]; then
    echo "library    $lib ($(date -r "$lib" '+%F %T'))"
  else
    echo "library    not built yet"
  fi
  d="$(launcher_apk)"
  if [[ -n "$d" ]]; then
    echo "apk        $d ($(date -r "$d" '+%F %T'))"
  else
    echo "apk        not built yet"
  fi
  [[ "$ok" = 1 ]] || return 1
}

# ---- one run at a time
lock="$root/build/android.lock"
take_lock() {
  mkdir -p "$(dirname "$lock")"
  mkdir "$lock" 2>/dev/null \
    || fail "another Android build seems to be running (remove $lock if it is not)"
  trap 'rmdir "$lock" 2>/dev/null || true' EXIT
}

# ---- steps
do_build() {
  local sdk ndk
  sdk="$(find_sdk)" || true
  [[ -n "$sdk" ]] || fail "no Android SDK: set ANDROID_HOME (try: $0 doctor)"
  ndk="$(find_ndk "$sdk")" || true
  [[ -n "$ndk" ]] || fail "no Android NDK (try: $0 doctor)"
  say "build ($preset, NDK $(basename "$ndk"))"
  # cmake wants the NDK in the form of the system (C:\...), the packager in the shell's (/c/...).
  DWE_ANDROID_NDK="$(winpath "$ndk")" ANDROID_NDK_HOME="$(winpath "$ndk")" \
    cmake --build "$build" --target game dwx_cli \
    || fail "the build failed (the APK was NOT touched)"
  [[ -f "$lib" ]] || fail "$lib was not produced"
  [[ -f "$build/apps/dwx/dwx" ]] || fail "$build/apps/dwx/dwx (the phone's dwx) was not produced"
  echo "library: $lib ($(date -r "$lib" '+%F %T'))"
}

# The devices that are ready, once each: the phone listed both as ip:port and as its mDNS name
# counts as one.
real_devices() { adb devices | awk 'NR>1 && $2=="device" && $1 !~ /_adb-tls-connect/{print $1}'; }

pick_device() {
  [[ -n "$serial" ]] && return 0
  local list n
  list="$(real_devices)"
  if [[ -z "$list" ]]; then
    # Wireless debugging: the port changes, so look it up (mDNS) before giving up.
    local svc
    svc="$(adb mdns services 2>/dev/null | awk '/_adb-tls-connect/{print $NF}' | head -n1 || true)"
    [[ -n "$svc" ]] && adb connect "$svc" >/dev/null 2>&1 || true
    list="$(real_devices)"
    # The phone known only by its mDNS name still works with -s.
    [[ -n "$list" ]] || list="$(adb devices | awk 'NR>1 && $2=="device"{print $1}' | head -n1)"
  fi
  n="$(printf '%s\n' "$list" | grep -c . || true)"
  [[ "$n" -ge 1 ]] || fail "no phone connected. USB, or wireless debugging" \
    "(adb pair <ip:pairing port> <code>, then adb connect <ip:port>); see --serial"
  [[ "$n" -eq 1 ]] || fail "more than one device (${list//$'\n'/ }): pass --serial <id>"
  serial="$list"
}

adbs() { adb -s "$serial" "$@"; }

do_install() {
  local file out
  file="$(launcher_apk)"
  [[ -n "$file" ]] || fail "no APK: run '$0 package' first"
  pick_device
  say "install on $serial (over the installed app: its files stay)"
  out="$(adbs install -r "$file" 2>&1)" || {
    echo "$out" >&2
    case "$out" in
      *UPDATE_INCOMPATIBLE*)
        fail "the app on the phone is signed with another key: it needs an uninstall first," \
          "which erases the game's data (ask before doing it)"
        ;;
      *) ;;
    esac
    fail "adb install failed (see above)"
  }
  echo "$out" | tail -n 1
  adbs shell dumpsys package "$package_name" | grep -m1 lastUpdateTime || true
}

do_run() {
  local out pid
  pick_device
  say "run on $serial"
  adbs logcat -c || true
  adbs shell am force-stop "$package_name" || true
  out="$(adbs shell am start -n "$package_name/$activity" 2>&1)" \
    || fail "the activity did not start: $out"
  case "$out" in *Error*) fail "the activity did not start: $out" ;; *) ;; esac
  sleep 6
  pid="$(adbs shell pidof "$package_name" | tr -d '\r' || true)"
  if [[ -n "$pid" ]]; then
    echo "alive: pid $pid"
  else
    echo "NOT running after 6 s. Last lines of the log:" >&2
    adbs logcat -d -t 300 \
      | grep -aE "$package_name|AndroidRuntime|FATAL|RustStdoutStderr|dwe|SDL" \
      | tail -n 25 >&2 || true
    exit 1
  fi
}

do_log() {
  pick_device
  local pid
  pid="$(adbs shell pidof "$package_name" | tr -d '\r' || true)"
  if [[ -n "$pid" ]]; then
    adbs logcat -d --pid "$pid" | tail -n 200
  else
    adbs logcat -d | grep -aE "$package_name|AndroidRuntime|FATAL" | tail -n 100 \
      || echo "(no lines of the game in the log)"
  fi
}

# ---- the APK (Tauri 2 + Gradle)
# The newest APK of the output folder.
# shellcheck disable=SC2012 # the newest by time, of the APKs Gradle writes: plain names
launcher_apk() { ls -t "$launcher_apk_dir"/*.apk 2>/dev/null | head -n1 || true; }

# The certificate digest of an APK (apksigner).
cert_digest() {
  local sdk bt tool
  sdk="$(find_sdk)"
  bt="$sdk/build-tools/$(newest "$sdk/build-tools")"
  tool="$bt/apksigner.bat"
  [[ -f "$tool" ]] || tool="$bt/apksigner"
  "$tool" verify --print-certs "$(winpath "$1")" 2>/dev/null \
    | awk -F': ' '/certificate SHA-256 digest/{print $2; exit}' | tr -d '\r'
}

# The launcher runs its own dwx (docs/architecture/android-launcher-bridge.md): the phone's dwx of
# the game build, stripped, goes into the jniLibs as libdwx.so (an app may only run programs from
# its nativeLibraryDir) and its extractor version into assets/EXTRACTOR_VERSION (as a game package
# carries it). Neither is versioned (gen/android/app/.gitignore).
stage_launcher_dwx() {
  local ndk="$1" src="$build/apps/dwx/dwx" strip version
  local libs="$launcher_dir/src-tauri/gen/android/app/src/main"
  [[ -f "$src" ]] \
    || fail "the phone's dwx is missing ($src):" \
      "build it first ('$0 build' compiles the game and dwx_cli)"
  # shellcheck disable=SC2012 # the NDK's llvm-strip: plain names, a glob for the host
  strip="$(ls "$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip* 2>/dev/null | head -n1)"
  [[ -n "$strip" ]] || fail "no llvm-strip in the NDK"
  mkdir -p "$libs/jniLibs/arm64-v8a" "$libs/assets"
  if [[ ! -f "$libs/jniLibs/arm64-v8a/libdwx.so" ]] \
    || [[ "$src" -nt "$libs/jniLibs/arm64-v8a/libdwx.so" ]]; then
    cp "$src" "$libs/jniLibs/arm64-v8a/libdwx.so"
    "$strip" --strip-unneeded "$libs/jniLibs/arm64-v8a/libdwx.so" || fail "strip failed"
  fi
  version="$(sed -n 's/.*ExtractorVersion = \([0-9]*\);.*/\1/p' \
    "$root/packages/engine/assets/include/dwe/assets/extractor_version.hpp")"
  [[ -n "$version" ]] || fail "no extractor version in extractor_version.hpp"
  echo "$version" >"$libs/assets/EXTRACTOR_VERSION"
  echo "libdwx.so $(du -h "$libs/jniLibs/arm64-v8a/libdwx.so" | cut -f1)," \
    "extractor version $version"
}

do_package() {
  local sdk ndk tauri jdk before=0 now d
  sdk="$(find_sdk)" || true
  [[ -n "$sdk" ]] || fail "no Android SDK: set ANDROID_HOME (try: $0 doctor)"
  ndk="$(find_ndk "$sdk")" || true
  [[ -n "$ndk" ]] || fail "no Android NDK (try: $0 doctor)"
  cargo_path
  command -v cargo >/dev/null 2>&1 || fail "cargo is missing: install rustup (try: $0 doctor)"
  rustup target list --installed 2>/dev/null | grep -qx aarch64-linux-android \
    || fail "the Rust target is missing: rustup target add aarch64-linux-android"
  tauri="$(find_tauri)" || true
  [[ -n "$tauri" ]] || fail "no Tauri CLI (try: $0 doctor)"
  command -v javac >/dev/null 2>&1 || fail "no JDK 17+ on the PATH (javac)"
  jdk="$(dirname "$(dirname "$(command -v javac)")")"
  d="$(find_dwx || true)"
  [[ -n "$d" ]] || fail "no host dwx: pass --dwx <path> (a dwx_cli of a host preset)"
  [[ -f "$lib" ]] || fail "$lib is missing: run '$0 build' first"
  say "package (arm64, debug; NDK $(basename "$ndk"); dwx: $d)"
  case "$(cd "$(dirname "$d")" && pwd)" in
    "$root"/*) ;;
    *) echo "warning: this dwx is not from this worktree;" \
      "it must be of the same commit (--dwx to choose)" >&2 ;;
  esac
  # The interface's fonts come from the game's pack (as scripts/launcher.sh does); they are not
  # versioned.
  mkdir -p "$launcher_dir/ui/fonts"
  local f
  for f in noto_sans_regular.ttf noto_sans_bold.ttf noto_sans_license.txt; do
    cmp -s "$root/content/packs/game/ui/fonts/$f" "$launcher_dir/ui/fonts/$f" \
      || cp "$root/content/packs/game/ui/fonts/$f" "$launcher_dir/ui/fonts/"
  done
  stage_launcher_dwx "$ndk"
  DWE_ANDROID_NDK="$ndk" DWE_DWX="$d" bash "$root/scripts/stage_android_game.sh" "$build" \
    || fail "staging the engine failed (the APK was NOT touched)"
  now="$(launcher_apk)"
  [[ -n "$now" ]] && before="$(date -r "$now" +%s)"
  # Gradle's Rust task runs `tauri` by name (tauri, .exe, .cmd, .bat): a CLI found by path must be
  # on the PATH it inherits.
  (
    if [[ -e "$tauri" ]]; then
      PATH="$(dirname "$tauri"):$PATH"
      export PATH
    fi
    cd "$launcher_dir" && JAVA_HOME="$(winpath "$jdk")" ANDROID_HOME="$(winpath "$sdk")" \
    ANDROID_SDK_ROOT="$(winpath "$sdk")" \
    NDK_HOME="$(winpath "$ndk")" CARGO_TARGET_DIR="$(winpath "$launcher_target")" \
      $tauri android build --apk --target aarch64 --debug --ci
  ) || fail "the build failed (the APK was NOT touched)"
  now="$(launcher_apk)"
  [[ -n "$now" ]] || fail "no APK was produced in $launcher_apk_dir"
  # The APK must be new and not older than what it is made of (the engine's library, its Java, the
  # staged packs, the launcher).
  if [[ "$(date -r "$now" +%s)" -le "$before" ]]; then
    echo "note: the APK was not rewritten (nothing to rebuild?)"
  fi
  [[ ! "$lib" -nt "$now" ]] \
    || fail "the APK is older than the engine's library: packaging did not pick it up"
  local stale
  stale="$(find "$launcher_dir/src-tauri/src" "$launcher_dir/src-tauri/Cargo.toml" \
    "$launcher_dir/src-tauri/tauri.conf.json" "$launcher_dir/src-tauri/tauri.android.conf.json" \
    "$launcher_dir/src-tauri/gen/android/app/src" "$launcher_dir/ui" \
    "$root/android" "$root/content/packs" -type f -newer "$now" -not -path '*/generated/*' \
    2>/dev/null | head -n1 || true)"
  [[ -z "$stale" ]] || fail "the APK is older than $stale"
  echo "signing key: $(cert_digest "$now")"
  echo "apk: $now ($(du -h "$now" | cut -f1), $(date -r "$now" '+%F %T'))"
}

# ---- go
case "$command_name" in
  doctor) doctor ;;
  build)
    take_lock
    do_build
    ;;
  package)
    take_lock
    do_package
    ;;
  install)
    do_install
    [[ "$run_after" = 1 ]] && do_run || true
    ;;
  run) do_run ;;
  log) do_log ;;
  all)
    take_lock
    do_build
    do_package
    do_install
    [[ "$run_after" = 1 ]] && do_run || true
    ;;
  *) fail "unknown command: $command_name" ;;
esac
