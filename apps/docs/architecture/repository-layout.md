# Repository layout

The repository is a Turborepo-style monorepo with three folders at its root. **`apps/`** holds what runs or is
deployed (the game, the tools, the documentation site), **`packages/`** holds our own libraries and data
(engine, game, the libraries the apps share, the content packs, the shared test support and the build tooling) and
**`vendors/`** holds third-party code only. The root keeps only the repository's configuration files. Each package is
self-contained: its `CMakeLists.txt`, its code, its tests and a README that says what it is, what it depends on and how
to build or test it on its own (`packages/tooling/dev.sh build --filter <package>`, see
[getting started](../getting-started/setup.md#build-and-test-one-package)).

```
dw-engine/
├─ apps/                    what runs (modules/apps/)
│  ├─ game/                 dwe-game, the game executable
│  ├─ dwx/                  extract · validate · cook · pack · export-images · evolution-guide · upscale
│  ├─ sim/                  dwe-sim: balance simulations without graphics
│  └─ docs/                 this documentation: the VitePress site (dev.sh docs) and each module's page (modules/)
├─ packages/                our own libraries and data, grouped by layer
│  ├─ engine/               engine modules (modules/engine/)
│  │  ├─ core/              Result, log, YAML, JSON Schema, math
│  │  ├─ platform/          window, events and gamepads (SDL3)
│  │  ├─ net/               WebRTC, reliable channel, lockstep and signaling client
│  │  ├─ rhi/               the only one that talks to Vulkan; shaders/ has the shared Slang modules
│  │  ├─ render/
│  │  ├─ audio/
│  │  ├─ input/             actions, never keys
│  │  ├─ assets/            packages, VFS, ids and tables
│  │  ├─ animation/         model clips: poses, loops, root motion
│  │  ├─ scene/             entities and components (EnTT)
│  │  ├─ script/            Lua and the mods' API
│  │  ├─ ui/                RmlUi with its logic in Lua
│  │  ├─ localization/      texts in the player's language
│  │  ├─ signs/             translated map signs
│  │  ├─ video/             movies
│  │  ├─ debug/             development console and panels (Dear ImGui)
│  │  └─ ruleset/           ruleset format, strategies by name and game clock
│  ├─ game/                 game rules (modules/game/)
│  │  ├─ partner/           care, life, training
│  │  ├─ evolution/
│  │  ├─ battle/
│  │  ├─ field/             movement, collision, warps, partner following
│  │  ├─ inventory/         bag, money, item use and shops
│  │  ├─ fishing/ · weather/ · gym/ · tournament/ · curling/
│  │  ├─ versus/            the online versus between two machines
│  │  ├─ story/             story state and event scripts
│  │  └─ save/              saved games: slots, autosave and migrations
│  ├─ session/              the game session: joins the packages/game/ systems, without a window
│  ├─ screens/              view models of the screens
│  ├─ content/              how the game and dwe-sim mount the packages: the C++ library (src/, tests/)
│  │  │                     and the data it mounts, kept apart from the library
│  │  ├─ schemas/           JSON Schema for each document type
│  │  ├─ packs/             the team's text packages: game (data, rulesets, UI and Lua) and es-translation
│  │  ├─ enhance/           image upscaling recipes (dwx extract and dwx upscale)
│  │  ├─ ui_original/       the original interface's pictures, grown by dwx upscale
│  │  └─ examples/          example UI addons (ui-addons/)
│  ├─ formats/              readers for the original disc's formats: images, models, maps, audio, video,
│  │                        scripts (only dwx uses them)
│  ├─ testing/              what the tests share, outside every package
│  │  ├─ autotest/          routes that actually play the game (and training/, the training check)
│  │  ├─ mods/              synthetic packages for the mod tests
│  │  └─ support/           what the tests of all modules share (main.cpp is their doctest entry)
│  └─ tooling/              the build and the CI
│     ├─ dev.sh             the entry point for all development (image, build, test, run, docs, packages…)
│     ├─ cmake/             our own functions: dwe_add_module, dwe_add_shaders, warnings, sanitizers
│     │  └─ toolchains/     compiler and standard library for each platform
│     ├─ triplets/          our own vcpkg triplets (dependencies with Clang and libc++)
│     ├─ ci/ · hooks/ · style/  the CI's checks and lint, git's hooks, the formatters
│     ├─ android/           the Android build and its vcpkg manifest
│     └─ …                  packages.py (the packages and what a change affects), gate.sh, training-check.sh,
│                           packaging (package_*.sh, package/) and publishing (release_local.sh)
├─ vendors/                 third-party code only, not our own
│  ├─ cgltf/                build wrapper for an external library that vcpkg installs without a CMake package
│  ├─ sdl-android/          SDL's Android Java
│  └─ vcpkg-ports/          our vcpkg ports, which patch third-party libraries
├─ .devcontainer/           development Docker images: Clang, libc++, CMake, vcpkg, Node and VitePress (ADR 0015);
│                           and the Wine one
├─ .github/
│  ├─ workflows/            ci.yml (pull request checks), release.yml (test version on every
│  │                        merge), promote.yml (stable version),
│  │                        platform-check.yml, docs-pages.yml
│  ├─ actions/              steps shared by the workflows
│  ├─ CONTRIBUTING.md       link to apps/docs/contributing.md
│  └─ pull_request_template.md
├─ CMakeLists.txt           add_subdirectory(vendors), (packages) and (apps), and the repository's tests
├─ CMakePresets.json        linux-clang-*, windows-clang-*, windows-cross*, macos-*, ci and windows-ci
├─ vcpkg.json               dependencies with pinned versions
├─ .clang-format · .clang-tidy · .clangd · .editorconfig · .gitattributes · .gitignore · .luacheckrc · stylua.toml
└─ README.md · LICENSE
```

The extracted base pack (`<content>/base/`) does not appear because it is **never in the repository**: it is generated from each user's disc and
is in `.gitignore` (see [legal policy](../legal/assets.md)).

The packages in `packages/` cannot depend on anything in `apps/`, the engine only uses the engine, and
`packages/game/` only has modules of the game layer. CMake checks this when configuring
([dependency rules](dependency-rules.md#folder-rules)). `vendors/` is outside those rules: it has no
modules, only build wrappers for external libraries that vcpkg installs without a CMake package.

## Moved to their own repositories

- [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper): the map editor `dwe-mapper` and its MCP server, with the map, pack and story crates.
- [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher): the launcher and the beta gateway. This repository's releases still ship the launcher
  ([Publishing a release](../modules/apps/launcher.md#publishing-a-release)).
- [dw-signal](https://github.com/Indie-Modding-Games/dw-signal): the signaling server for online versus and the co-op rooms.
- [dw-studio](https://github.com/Indie-Modding-Games/dw-studio): DWE Studio, archived.

## Shape of a package

All packages with C++ code, whether engine, game or apps, have the same shape:

```
packages/engine/render/
├─ CMakeLists.txt           dwe_add_module(render LAYER systems DEPS core rhi)
├─ README.md                what it is, what it depends on and the commands to build and test it on its own
├─ src/                     public headers at the root (MapRenderer.hpp, RenderCamera.hpp), the rest in subsystem folders
└─ tests/                   the module's unit tests
```

- The package's name is that of its folder (`render`). CMake gives it a `pkg_render` target that builds its libraries,
  programs and tests, and a ctest label `render` with its tests.
- Its long documentation is a page of the site, `apps/docs/modules/<group>/<module>.md` (here
  `apps/docs/modules/engine/render.md`); the folder's README is short and links to it.
- Another module can only include the headers at the root of `src/` (`#include <MapRenderer.hpp>`). The subsystem
  folders inside `src/` are private.
- Namespaces follow the module: `dwe::render`, `dwe::game::battle`.
- A new module is declared with `dwe_add_module`, which applies the warnings, the sanitizers and the dependency
  check; a program, with `dwe_add_app`.
