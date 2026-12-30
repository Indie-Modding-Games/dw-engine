#!/usr/bin/env bash
# Builds the Windows package from Linux: the same layout as packages/tooling/package_linux.sh (bin/
# with dwe-game.exe and dwx.exe, packs/, licenses/, LICENSE, THIRD_PARTY_NOTICES.txt, VERSION,
# EXTRACTOR_VERSION), cross-compiled with the windows-cross-package preset in the development
# container. The programs link the C and C++ runtime statically, so the only library next to them
# is the Vulkan loader (vulkan-1.dll); every other DLL they import is part of Windows, which the
# script checks. Never anything read from a disc.
#
# Usage: packages/tooling/package_windows.sh [--no-build] [--out <folder>]
#   --no-build   package the build as it is (build/windows-cross-package), without building it first
#   --out        where the tarball goes (default build/package)
# Needs the MSVC libraries and the Windows SDK once (packages/tooling/dev.sh windows-sdk). The
# tarball is a .tar.xz like the Linux one, since the launcher installs both the same way.
# DWE_PACKAGE_SOURCE, when set, is what the package names as its source (VERSION, its folder and
# bug reports) instead of git describe: CI passes the tree it builds
# (packages/tooling/ci/packages.py).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
preset="windows-cross-package"
build_dir="$root/build/$preset"
stage_root="$root/build/package-stage-windows"
out_dir="$root/build/package"
build=1
triplet="x64-windows-static-cross"
# The DLLs of Windows itself that the programs may import (lower case); anything else must ship in
# bin/. The api-ms-win-* names are Windows' API sets.
system_dlls="kernel32 user32 gdi32 shell32 ole32 oleaut32 advapi32 imm32 version winmm setupapi \
cfgmgr32 hid ws2_32 shlwapi dwmapi uxtheme comdlg32 crypt32 bcrypt bcryptprimitives ntdll dbghelp \
powrprof dxgi d3d11 d3d12 dinput8 xinput1_4 winhttp userenv secur32 mfplat mfreadwrite mf \
avrt synchronization iphlpapi"

while (($#)); do
  case "$1" in
    --no-build) build=0 ;;
    --out)
      [[ $# -ge 2 ]] || {
        echo "package_windows: --out needs a folder" >&2
        exit 2
      }
      out_dir="$2"
      shift
      ;;
    -h | --help)
      sed -n '2,15p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    *)
      echo "package_windows: unknown option $1" >&2
      exit 2
      ;;
  esac
  shift
done

# The source the package names; CI's is the tree, the same in a pull request and in main after the
# squash merge, so a package built in the pull request is right for main as it is.
commit="${DWE_PACKAGE_SOURCE:-$(git -C "$root" describe --always --dirty)}"
[[ "$commit" =~ ^[0-9A-Za-z._-]+$ ]] || {
  echo "package_windows: DWE_PACKAGE_SOURCE may hold only letters, digits, '.', '_' and '-'" >&2
  exit 2
}
version="$(sed -n 's/^project(dwe VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt" | head -1)"
name="dwe-beta-${version:-0}-${commit}-windows-x86_64"
stage="$stage_root/$name"

# The team's packs are cooked with a dwx that runs here: the Linux package build's (the packs hold
# nothing read from a disc, so any dwx of this commit cooks them the same).
host_preset="linux-clang-package"
host_dwx="$root/build/$host_preset/apps/dwx/dwx"
if ((build)); then
  # The second interface, which a player can pick; the classic one stays the default.
  ui_modern="$("$root/packages/tooling/package/ui_modern.sh" x86_64-pc-windows-msvc)"
  PRESET="$preset" "$root/packages/tooling/dev.sh" configure -DDWE_BUILD_COMMIT="$commit" \
    -DDWE_UI_BACKEND_DIRS="orion=$ui_modern"
  PRESET="$preset" "$root/packages/tooling/dev.sh" build --target game dwx_cli
  PRESET="$host_preset" "$root/packages/tooling/dev.sh" configure -DDWE_BUILD_COMMIT="$commit"
  PRESET="$host_preset" "$root/packages/tooling/dev.sh" build --target dwx_cli
fi
[[ -x "$host_dwx" ]] || {
  echo "package_windows: $host_dwx is missing; run without --no-build" >&2
  exit 1
}
for program in apps/game/dwe-game.exe apps/dwx/dwx.exe; do
  [[ -f "$build_dir/$program" ]] || {
    echo "package_windows: $build_dir/$program is missing; run without --no-build" >&2
    exit 1
  }
done

rm -rf "$stage_root"
mkdir -p "$stage" "$out_dir/$name-debug"
"$root/packages/tooling/dev.sh" shell -c "cmake --install '$build_dir' --prefix '$stage' >/dev/null"
# The debug information stays beside the tarball, for crash reports.
for program in dwe-game dwx; do
  pdb="$(find "$build_dir/apps" -name "$program.pdb" -print -quit)"
  [[ -z "$pdb" ]] || cp "$pdb" "$out_dir/$name-debug/"
  rm -f "$stage/bin/$program.pdb"
done
cp "$build_dir/vcpkg_installed/$triplet/bin/vulkan-1.dll" "$stage/bin/"

# As on Linux, the package carries a software Vulkan driver for a computer whose GPU cannot run the
# game (the launcher turns it on only then). A fixed, checksummed build is unpacked here; 7z comes
# from the development image (p7zip-full).
"$root/packages/tooling/dev.sh" shell -c \
  "packages/tooling/package/software_vulkan_windows.sh '$stage'"

# Every DLL a program or a shipped DLL imports is either shipped in bin/ or part of Windows.
# The image has llvm-readobj under its LLVM version's folder only.
# shellcheck disable=SC2016 # it expands in the container
readobj='$(ls /usr/lib/llvm-*/bin/llvm-readobj | sort -V | tail -1)'
programs="'$stage'/bin/*.exe '$stage'/bin/*.dll"
imports="$("$root/packages/tooling/dev.sh" shell -c "$readobj --coff-imports $programs" \
  | sed -n 's/^ *Name: \(.*\.dll\)$/\1/Ip' | tr '[:upper:]' '[:lower:]' | sort -u)"
missing=0
for dll in $imports; do
  base="${dll%.dll}"
  [[ "$base" == api-ms-win-* || " $system_dlls " == *" $base "* ]] && continue
  if ! find "$stage/bin" -maxdepth 1 -iname "$dll" | grep -q .; then
    echo "package_windows: $dll is imported but neither shipped nor part of Windows" >&2
    missing=1
  fi
done
((missing == 0)) || exit 1

# No folder of the build machine may ship.
for program in "$stage"/bin/*.exe; do
  if strings -n 6 "$program" | grep -F -q -e "$root" -e "/home/"; then
    echo "package_windows: $(basename "$program") names a folder of the build machine:" >&2
    strings -n 6 "$program" | grep -F -e "$root" -e "/home/" | head -5 >&2
    exit 1
  fi
done

# The team's packs ship cooked into .pak archives, which a package build loads (and only those).
"$root/packages/tooling/dev.sh" shell -c \
  "packages/tooling/package/cook_team_packs.sh '$stage/packs' '$host_dwx'"

# Nothing read from a disc may ship: the team's packs only, no base pack and no file of the
# original.
source "$root/packages/tooling/package/no_disc_data.sh"
package_no_disc_data "$stage" package_windows || exit 1

# The player's way in without the launcher. Like the Linux `dwe` script, it tries the package's
# software driver when no graphics card can run the game.
{
  printf '@echo off\r\n'
  printf 'setlocal\r\n'
  printf '"%%~dp0bin\\dwe-game.exe" --check-system >nul 2>nul\r\n'
  printf 'if errorlevel 1 (\r\n'
  printf '  echo dwe: no GPU here can run the game; using the software renderer ^(slow^).\r\n'
  printf '  echo dwe: updating the graphics driver may fix it.\r\n'
  printf '  set "VK_DRIVER_FILES=%%~dp0lib\\lavapipe\\lvp_icd.x86_64.json"\r\n'
  printf '  set "VK_ICD_FILENAMES=%%~dp0lib\\lavapipe\\lvp_icd.x86_64.json"\r\n'
  printf '  set "PATH=%%~dp0lib\\lavapipe;%%PATH%%"\r\n'
  printf ')\r\n'
  printf 'start "" "%%~dp0bin\\dwe-game.exe" %%*\r\n'
} >"$stage/dwe.cmd"
cp "$root/packages/tooling/package/README-windows.md" "$stage/README.md"
printf '%s\n' "$commit" >"$stage/VERSION"
sed -n 's/^inline constexpr int ExtractorVersion = \([0-9]*\);.*/\1/p' \
  "$root/packages/engine/assets/src/AssetsExtractorVersion.hpp" \
  >"$stage/EXTRACTOR_VERSION"
[[ -s "$stage/EXTRACTOR_VERSION" ]] || {
  echo "package_windows: cannot read ExtractorVersion" >&2
  exit 1
}

licences="$stage/licenses"
mkdir -p "$licences"
for copyright in "$build_dir"/vcpkg_installed/"$triplet"/share/*/copyright; do
  port="$(basename "$(dirname "$copyright")")"
  [[ "$port" == vcpkg-* ]] || cp "$copyright" "$licences/$port.txt"
done
cp "$root/packages/content/packs/game/ui/fonts/noto_sans_license.txt" "$licences/noto-sans.txt"
cp "$root/packages/content/packs/game/field/dw1horizon_license.txt" "$licences/dw1horizon.txt"
cp "$root/packages/content/packs/game/ui/fonts/proportional_license.txt" \
  "$licences/proportional-font.txt"

# The project's licence and THIRD_PARTY_NOTICES.txt: the credits, the Apache-2.0 NOTICE files and
# every licence text above in one file (packages/tooling/package/third_party_notices.py).
cp "$root/LICENSE" "$stage/LICENSE"
python3 "$root/packages/tooling/package/third_party_notices.py" game --licenses "$licences" \
  --out "$stage/THIRD_PARTY_NOTICES.txt"
python3 "$root/packages/tooling/package/third_party_notices.py" check "$stage"

mkdir -p "$out_dir"
tarball="$out_dir/$name.tar.xz"
XZ_OPT=-T0 tar -C "$stage_root" -cJf "$tarball" "$name"
rm -rf "$stage_root"
echo "package_windows: $tarball ($(du -h "$tarball" | cut -f1))"
