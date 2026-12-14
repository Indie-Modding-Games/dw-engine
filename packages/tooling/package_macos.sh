#!/usr/bin/env bash
# Builds the macOS package on a Mac (the CI's macOS runners): a tarball with the game as an
# application bundle and the same files around it as the Linux package. An Apple silicon Mac builds
# the Intel package too (--arch x64): packages/tooling/package/macos_cross_libs.sh builds the Intel
# libc++ and fetches an Intel MoltenVK, and Rosetta runs the Intel dwx that cooks the packs.
#
#   dwe-beta-<version>-<commit>-darwin-<arch>/
#     dwe-game.app/Contents/MacOS/        dwe-game and dwx
#     dwe-game.app/Contents/Frameworks/   the Vulkan loader and MoltenVK (Vulkan over Metal)
#     dwe-game.app/Contents/Resources/    the team's packs and the ICD file that points the loader
#                                         at MoltenVK
#     README.md, VERSION, EXTRACTOR_VERSION, LICENSE, THIRD_PARTY_NOTICES.txt, licenses/
#
# The programs link Homebrew LLVM's libc++ statically
# (packages/tooling/cmake/toolchains/macos-llvm-libcxx.cmake),
# so a player's Mac needs nothing installed. The bundle is signed ad hoc (codesign -s -), which
# Apple silicon requires to run anything; it is not notarized
# (apps/docs/guides/beta-windows-macos.md).
#
# Usage: packages/tooling/package_macos.sh [--arch arm64|x64] [--no-build] [--out <folder>]
#   --arch       the processor (default: this Mac's)
#   --no-build   package the build as it is (build/macos-<arch>-package, or
#                build/macos-x64-cross-package for x64 on Apple silicon)
#   --out        where the tarball goes (default build/package)
# Needs Homebrew's llvm, molten-vk and ninja, cmake and VCPKG_ROOT (a vcpkg checkout); x64 on Apple
# silicon also needs Rosetta (softwareupdate --install-rosetta --agree-to-license). The Intel
# libraries go in DWE_MACOS_CROSS_DIR (default build/macos-cross-x64), built once per LLVM.
# DWE_PACKAGE_SOURCE, when set, is what the package names as its source (VERSION, its folder and
# bug reports) instead of git describe: CI passes the tree it builds
# (packages/tooling/ci/packages.py).
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
arch=""
out_dir="$root/build/package"
build=1
minimum_macos="13.3"

while (($#)); do
  case "$1" in
    --arch)
      arch="$2"
      shift
      ;;
    --no-build) build=0 ;;
    --out)
      out_dir="$2"
      shift
      ;;
    -h | --help)
      sed -n '2,28p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    *)
      echo "package_macos: unknown option $1" >&2
      exit 2
      ;;
  esac
  shift
done

[[ "$(uname -s)" == Darwin ]] || {
  echo "package_macos: runs on macOS only" >&2
  exit 1
}
[[ "$(uname -m)" == arm64 ]] && host_arch=arm64 || host_arch=x64
arch="${arch:-$host_arch}"
case "$arch" in
  arm64)
    key="darwin-aarch64"
    machine=arm64
    ;;
  x64)
    key="darwin-x86_64"
    machine=x86_64
    ;;
  *)
    echo "package_macos: --arch is arm64 or x64" >&2
    exit 2
    ;;
esac
preset="macos-$arch-package"
triplet="$arch-osx-libcxx"
moltenvk="$(brew --prefix molten-vk)/lib/libMoltenVK.dylib"
moltenvk_licence="$(brew --prefix molten-vk)/LICENSE"
if [[ "$arch" != "$host_arch" ]]; then
  # The package's own dwx cooks its packs, so the other processor's programs must run here.
  [[ "$host_arch" == arm64 ]] || {
    echo "package_macos: an Intel Mac cannot run the arm64 programs;" \
      "build --arch arm64 on Apple silicon" >&2
    exit 1
  }
  arch -x86_64 /usr/bin/true 2>/dev/null || {
    echo "package_macos: --arch x64 runs Intel programs under Rosetta:" \
      "softwareupdate --install-rosetta --agree-to-license" >&2
    exit 1
  }
  preset="macos-x64-cross-package"
  cross="${DWE_MACOS_CROSS_DIR:-$root/build/macos-cross-$arch}"
  "$root/packages/tooling/package/macos_cross_libs.sh" --arch "$arch" \
    --minimum-macos "$minimum_macos" --out "$cross"
  # Read by packages/tooling/cmake/toolchains/macos-llvm-libcxx.cmake, in the engine's build and the
  # ports'.
  export DWE_LIBCXX_DIR="$cross/libcxx"
  moltenvk="$cross/moltenvk/libMoltenVK.dylib"
  moltenvk_licence="$cross/moltenvk/LICENSE"
fi
build_dir="$root/build/$preset"

# The source the package names; CI's is the tree, the same in a pull request and in main after the
# squash merge, so a package built in the pull request is right for main as it is.
commit="${DWE_PACKAGE_SOURCE:-$(git -C "$root" describe --always --dirty)}"
[[ "$commit" =~ ^[0-9A-Za-z._-]+$ ]] || {
  echo "package_macos: DWE_PACKAGE_SOURCE may hold only letters, digits, '.', '_' and '-'" >&2
  exit 2
}
version="$(sed -n 's/^project(dwe VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt" | head -1)"
name="dwe-beta-${version:-0}-${commit}-$key"
stage_root="$root/build/package-stage-$key"
stage="$stage_root/$name"
app="$stage/dwe-game.app/Contents"

if ((build)); then
  cmake --preset "$preset" -DDWE_BUILD_COMMIT="$commit"
  cmake --build --preset "$preset" --target game dwx_cli
fi

rm -rf "$stage_root"
mkdir -p "$stage" "$out_dir/$name-debug"
installed="$stage_root/installed"
cmake --install "$build_dir" --prefix "$installed" >/dev/null
mkdir -p "$app/MacOS" "$app/Frameworks" "$app/Resources/vulkan/icd.d"
for program in dwe-game dwx; do
  cp "$installed/bin/$program" "$app/MacOS/$program"
  # The debug information stays beside the tarball, for crash reports.
  dsymutil "$app/MacOS/$program" -o "$out_dir/$name-debug/$program.dSYM"
  strip -S "$app/MacOS/$program"
done
mv "$installed/packs" "$app/Resources/packs"
# The team's packs ship cooked into .pak archives, which a package build loads (and only those).
"$root/packages/tooling/package/cook_team_packs.sh" "$app/Resources/packs" "$app/MacOS/dwx"
rm -rf "$installed"

# The Vulkan loader the game links (@rpath/libvulkan.1.dylib), copied as a plain file: the launcher
# unpacks no links.
loader_name="$(otool -L "$app/MacOS/dwe-game" \
  | sed -n 's|^[[:space:]]*@rpath/\(libvulkan[^ ]*\) .*|\1|p')"
[[ -n "$loader_name" ]] || {
  echo "package_macos: dwe-game does not link the Vulkan loader through @rpath" >&2
  exit 1
}
cp -L "$build_dir/vcpkg_installed/$triplet/lib/$loader_name" "$app/Frameworks/$loader_name"
install_name_tool -id "@rpath/$loader_name" "$app/Frameworks/$loader_name"
cp -L "$moltenvk" "$app/Frameworks/libMoltenVK.dylib"
install_name_tool -id "@rpath/libMoltenVK.dylib" "$app/Frameworks/libMoltenVK.dylib"
# The loader looks for drivers in the bundle's Contents/Resources/vulkan/icd.d; the library path is
# relative to this file.
cat >"$app/Resources/vulkan/icd.d/MoltenVK_icd.json" <<'EOF'
{
  "file_format_version": "1.0.0",
  "ICD": {
    "library_path": "../../../Frameworks/libMoltenVK.dylib",
    "api_version": "1.3.0",
    "is_portability_driver": true
  }
}
EOF

# Every library the programs and the shipped libraries load is the system's or in the bundle.
for binary in "$app"/MacOS/* "$app"/Frameworks/*.dylib; do
  otool -L "$binary" | tail -n +2 | awk '{print $1}' | while read -r library; do
    case "$library" in
      /usr/lib/* | /System/Library/*) ;;
      @rpath/libvulkan* | @rpath/libMoltenVK.dylib) ;;
      @rpath/*)
        [[ "$library" == "@rpath/$(basename "$binary")" ]] || {
          echo "package_macos: $(basename "$binary") loads $library, which is not shipped" >&2
          exit 1
        }
        ;;
      *)
        echo "package_macos: $(basename "$binary") loads $library, which is not shipped" >&2
        exit 1
        ;;
    esac
  done
done
for program in "$app"/MacOS/*; do
  if strings -n 6 "$program" | grep -F -q -e "$root" -e "/Users/"; then
    echo "package_macos: $(basename "$program") names a folder of the build machine" >&2
    exit 1
  fi
done
# shellcheck source=packages/tooling/package/pak_manifest.sh
source "$root/packages/tooling/package/pak_manifest.sh"
if find "$stage" -name pack.yaml -exec grep -l '^id: base$' {} + | grep -q .; then
  echo "package_macos: a base pack is in the package; it must never ship" >&2
  exit 1
fi
for archive in "$app/Resources/packs"/*.pak; do
  if package_pak_is_base "$archive"; then
    echo "package_macos: a base pack is in the package; it must never ship: $archive" >&2
    exit 1
  fi
done

cat >"$app/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<plist version="1.0">
<dict>
  <key>CFBundleExecutable</key><string>dwe-game</string>
  <key>CFBundleIdentifier</key><string>org.indie-modding-games.dwe-game</string>
  <key>CFBundleName</key><string>dwe</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>${version:-0}</string>
  <key>CFBundleVersion</key><string>${version:-0}</string>
  <key>LSMinimumSystemVersion</key><string>$minimum_macos</string>
  <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
EOF

# Ad hoc signatures, inside out: the libraries, dwx, then the bundle (its main program).
for code in "$app"/Frameworks/*.dylib "$app/MacOS/dwx"; do
  codesign --force --sign - "$code"
done
codesign --force --sign - "$stage/dwe-game.app"
codesign --verify --deep --strict "$stage/dwe-game.app"

# The packaged game starts on this Mac (an Intel one under Rosetta) and its graphics check reaches
# MoltenVK through the bundle's Vulkan loader and ICD file: it prints its header and any result but
# no-vulkan. Whether a GPU suits the game is not judged: the runners are virtual machines with a
# paravirtual Metal device, so ok, unsuitable or no-device all pass; no-vulkan never depends on the
# GPU (the loader finds no driver), and a crash or a missing header is the package's fault. Bounded,
# as a check that hangs must not hold the build.
check="$(perl -e 'alarm shift; exec @ARGV' 120 \
  arch "-$machine" "$app/MacOS/dwe-game" --check-system 2>&1)" || true
printf '%s\n' "$check" | sed -n 's/^[^[:space:]]/package_macos: dwe-game --check-system: &/p'
grep -qx 'dwe-check-system 1' <<<"$check" || {
  echo "package_macos: the packaged dwe-game ($machine) does not start, or crashed in its check" >&2
  exit 1
}
if grep -qx 'result=no-vulkan' <<<"$check"; then
  echo "package_macos: the packaged dwe-game ($machine) finds no Vulkan driver in its bundle" >&2
  exit 1
fi

cp "$root/packages/tooling/package/README-macos.md" "$stage/README.md"
printf '%s\n' "$commit" >"$stage/VERSION"
sed -n 's/^inline constexpr int ExtractorVersion = \([0-9]*\);.*/\1/p' \
  "$root/packages/engine/assets/src/AssetsExtractorVersion.hpp" \
  >"$stage/EXTRACTOR_VERSION"
[[ -s "$stage/EXTRACTOR_VERSION" ]] || {
  echo "package_macos: cannot read ExtractorVersion" >&2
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
cp "$moltenvk_licence" "$licences/moltenvk.txt" 2>/dev/null \
  || echo "MoltenVK: Apache License 2.0" >"$licences/moltenvk.txt"
llvm_licence="$(brew --prefix llvm)/LICENSE.TXT"
[[ -f "$llvm_licence" ]] && cp "$llvm_licence" "$licences/llvm-libcxx.txt"

# The project's licence and THIRD_PARTY_NOTICES.txt: the credits, the Apache-2.0 NOTICE files and
# every licence text above in one file (packages/tooling/package/third_party_notices.py).
cp "$root/LICENSE" "$stage/LICENSE"
python3 "$root/packages/tooling/package/third_party_notices.py" game --licenses "$licences" \
  --out "$stage/THIRD_PARTY_NOTICES.txt"
python3 "$root/packages/tooling/package/third_party_notices.py" check "$stage"

mkdir -p "$out_dir"
tarball="$out_dir/$name.tar.xz"
tar -C "$stage_root" --options xz:threads=0 -cJf "$tarball" "$name"
rm -rf "$stage_root"
echo "package_macos: $tarball ($(du -h "$tarball" | cut -f1))"
