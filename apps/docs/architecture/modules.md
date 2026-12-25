# Module rules

How the code is split into modules, what each one may use and the checks that keep it so. The rules live in the build
and in the lint, not in comments: whoever breaks one gets a message that says what to do instead and links the section
below. The [dependency rules](dependency-rules.md) explain why the layers exist.

## Layers

Every module is declared with `dwe_add_module` (or `dwe_add_app`) and a `LAYER`. A module uses its own layer and the
ones below it, never one above. From the bottom up:

| Layer | Folder | What it is | It may not use |
|---|---|---|---|
| `core` | `packages/engine/core` | Types, logging, results, math | |
| `base` | `packages/engine/{platform,rhi,net}`, `packages/formats` | The window and devices, the GPU, the network, the original game's formats | |
| `systems` | `packages/engine/*` | Assets, render, audio, input, scene, animation… | |
| `services` | `packages/engine/*` | Script, UI, ruleset, debug and the module framework (`packages/engine/modules`) | |
| `game` | `packages/game/<system>` | The pure domain: the rules of each game system | `rhi`, `platform`, `modules` |
| `session` | `packages/session` | The game session that joins the game systems | `rhi`, `platform`, `render` |
| `presentation` | `packages/screens` | The screens' view models | `rhi`, `platform`, `render` |
| `features` | `packages/features/<feature>` | The application layer of each feature: its module, services, controllers, presenters and gateways, on top of its domain in `packages/game/<feature>` | `rhi`, `platform` |
| `apps` | `apps/*`, `packages/content`, `packages/field_scene` | The programs; `apps/game` is a thin composition root that builds the features and runs them; `packages/field_scene` draws the field behind the ports of `packages/features/field` | |

What to do instead when a rule stops you:

- A game module that needs the window, the GPU or a device declares a port (an interface it exports) and the
  layer above fills it.
- `session` and `presentation` run without a window (`dwe-sim`, the tests): they take ports the app fills, or build
  view models the app draws.
- The pure domain knows nothing about the module framework: the feature in `packages/features/<feature>` registers it.
- A feature reaches the window and the devices through ports the app fills.

Other rules: `packages/engine/` only uses the engine; `packages/game/` modules are all in the `game` layer and
`packages/features/` ones in the `features` layer; no package uses `apps/`; only `dwx` uses `formats`. The module
framework in `packages/engine/modules` is generic: it knows nothing about the game, which the engine rule already
enforces.

A feature's package is named `<feature>_feature` (`packages/features/battle` is `battle_feature` in
`packages/tooling/dev.sh --filter` and in the ctest labels), so it differs from its game module; name its module the same way.

## Exports

A flat package (D14) exports the headers at the root of its `src/`, named after their system (`BattleFeature.hpp`,
`BattleStarter.hpp`) and unique in the whole repository, so others include them by name: `#include <BattleStarter.hpp>`.
Its subsystems are plain folders inside `src/` (`src/rules/`, `src/turns/`), its own: no other package includes them.
Its test doubles go in `src/testing/`, and only tests include them. Another package only includes the exports, and
lists the package in its `DEPS`:

```
error: packages/game/battle/src/core/Battle.cpp:3 includes packages/game/field/src/motion/Bodies.hpp
  A module only uses what another exports: its include/ folder, or the root of its src/ once it is flat; its
  subsystem folders are its own. Ask field for what you need through an exported header, and list field in the DEPS
  of battle. See apps/docs/architecture/modules.md#exports
```

- Never include another package's subsystem folders, its `src/` or its `tests/` from production code.
- Tests may share another module's test fixtures (`packages/game/<system>/tests/fixture.hpp`), never its `src/`.
- Game modules do not use each other at all, not even their exports: declare the interface you need in your module
  and let `session` (later, the feature) join the two.
- Features use each other only through the ports a feature exports; export small ports (`FieldQueries`,
  `BattleStarter`), never the whole class.

## Platform

Only `platform` includes or links SDL. Everything else uses the `platform` module's API (`Platform.hpp`, `PlatformWindow.hpp`...); what is
missing there is added to it. The files that included SDL before the rule are listed in the lint's baseline and leave
it as they move.

## Folders

The repository's root has three folders (D15): `apps/` for everything that runs or deploys (the documentation site is
`apps/docs`), `packages/` for the libraries and the data (`packages/content` keeps the C++ library in `src/` apart from
its data, `packages/testing` the test support and `packages/tooling` the build and the CI) and `vendors/` for
third-party code. Besides them only configuration files sit at the root; anything else fails the lint.

A package (D14) is a folder with a `CMakeLists.txt`, one `src/` and its `tests/`, which repeats the subsystem folders of
`src/`. There is no `include/` folder and no `src/` inside `src/`. A subsystem folder holds about 12 files.
Every package has a `README.md` of a fixed form, so a reader knows where to start:

````markdown
# battle

What the package is for, in at most five lines.

## Public files

- `BattleFeature.hpp`: builds the feature and ticks it
- `BattleStarter.hpp`: the port that starts a battle

## Diagram

```mermaid
graph LR
  BattleFeature --> rules & turns
```
````

Its Public files list exactly the headers at the root of `src/` (or, before the package moves, those of `include/`).

## Names

C++ files are named in PascalCase after their main type: `BattleController.hpp` and `BattleController.cpp`, its tests
`BattleControllerTests.cpp`. One responsibility per file: types and interfaces, constants, one class, and free
functions each go in their own file. Folders stay lowercase. Rust, Lua, YAML and scripts keep their language's
conventions, and so do C headers (a `.h` with an `extern "C"` block, such as `dwe_ui_backend.h`), whose names
the ABI fixes. A name says what the file is: no file is called `Manager`, `Helper`, `Util` or `Misc`, in any language.

A new or moved C++ file that is not in PascalCase fails the lint, and so does any in `packages/engine/modules` or
`packages/features`. Elsewhere the lint only prints how many are left, as a warning: the existing files get their names
when their module moves.

## Duplication

Reuse code instead of copying it: shared logic goes into a function, a table or a package used everywhere it is
needed. `packages/tooling/ci/clone_check.py` finds token-level clones (50 tokens or more, comments and spaces aside) in
the C++, Lua, Rust and TypeScript sources. A clone that touches a line of code the change adds is an error; the clones
that were there before print their count as a warning (`--top N` lists the biggest).

In C++ a member declaration that ends in `override;`, with no body and no initializer (`= default`, `= delete` and
`= 0` still count), is left out like a comment: classes that implement the same interface list the same overrides,
and that list is not shared code. The code around it still counts, and code on both sides of such a list is compared
as one run.

## The lint

`packages/tooling/dev.sh lint` runs `packages/tooling/ci/module_lint.py` on the C++ sources it lints and, on the host,
the [limits](#limits) (`packages/tooling/ci/arch_limits.py`), the feature map and the duplicate check. With
`--since <commit>` the clones look at what the change adds and the limits at the files it adds, moves or edits; with
`--staged`, which the pre-commit hook runs, the limits look at the staged files. The CI runs `lint --since` on each pull
request and the limits of the whole tree with `--strict`. `packages/tooling/ci/module_lint_baseline.txt` lists the violations that were there before
a rule. It only shrinks: when a listed violation is gone, the lint fails until its line is removed. The checks' own
tests (`packages/tooling/ci/tests/`) include a case that must fail for each rule.

CMake checks the same layers when configuring (`packages/tooling/cmake/DweModule.cmake`), so a forbidden dependency
fails before anything compiles.

### The UI backend {#ui-backend}

The UI is two modules, so that a UI can bring its own backend. `ui` is runtime-neutral: the `Ui` facade the app holds,
its value types, the contract, the bitmap fonts, glyphs, images and the draw-list renderer. `ui_rmlui` is the RmlUi +
Lua backend: documents, skins, fonts, scripts and addons. Each facet of `Ui` forwards to its group of calls of
`ui::Backend` (`UiBackend.hpp`), a C++ interface with the shape of the backend's C table; `RmlUiBackend`
implements it. The game makes its `Ui` with `ui::createUi(desc, ui::chooseBackend(...))`, which runs RmlUi through its
C table like any backend of the C header ([the C header](#c-header), [linked backends and libraries](#ui-plugins));
`RmlUiBackend::entry()` still makes it directly, for tests. Only the app (and the
contract, for the backend's own Lua API) depends on `ui_rmlui`; the rest of the game uses `ui`.

The lint's `ui-backend` rule fails when a source of `ui` includes RmlUi, sol2, Lua or the script module, with no
baseline. `packages/tooling/ci/ui_classify.yaml` gives every C++ file of both modules a class: A neutral, B backend,
C split between the two. `ui` holds only A and C files and `ui_rmlui` only B and C ones; a new file gets a line there
(the lint's tests check both). Code of `ui` that needs the backend asks for it through `ui::Backend`.

### Backend isolation {#backend-isolation}

`ui_rmlui` is meant to leave dwe for a repository of its own, so it reaches dwe only through `ui`. The lint's
`backend-isolation` rule fails when a source of `ui_rmlui` includes anything of dwe but the headers of `ui` that
`ui_classify.yaml` marks `backend_facing`: the `ui::Backend` call groups, the host tables, their views and the types they
carry, the C++ side of [the C header](#c-header), and the C headers it lists under `abi`. The standard library, the backend's third parties (RmlUi, sol2, Lua,
FreeType, SheenBidi, glm) and the `script` library (the Lua sandbox, linked as a library) are fine. A backend-facing
header itself includes only other backend-facing headers, the C headers and the `host_values` the same file lists: plain values
and helpers without state, such as `core::Result` or an asset id. Files, texts, drawing, input, the clock and the log
come through the host tables. The rule ignores the backend's tests and has no baseline entries left; the lint's
tests keep it that way.

### Host tables and the draw list {#host-tables}

What the backend gets from `BackendDesc::host` is `ui::HostTables` (`UiHostTables.hpp`), the host's half of
[the C header](#c-header): `HostTables` is `dwe_ui_host`, and every table, value and draw type of `UiHostTables.hpp`
and `UiDrawList.hpp` is an alias of its C type, so the backend gets the very tables a C backend gets. Every call takes the host's
`user` first and only plain values: strings are (pointer, length) slices valid during the call, images are RGBA bytes
with their size, textures and geometries are 32-bit handles (0 is none), asset ids and image references travel as
their text. What the host lends (a file's bytes, a decoded image) stays the host's until the matching release; a call
that fails returns 0 and leaves its message in `last_error`. `caps` says whether the host draws and whether it shows
the skin's cursor. `UiBackendHost` builds the tables from the `UiDesc` the app passes to `ui::createUi`, owns them and
the state they run on (`HostState`), and outlives the backend.

An image reference is an asset of the packs or `glyph/...`, a key or pad button the engine draws itself: a backend
builds it from the `symbol` of `prompt_glyph` and loads it like any other image (the forms are in `UiGlyphArt.hpp`).

The backend reaches the tables through `ui::UiHost` (`UiHost.hpp`), one C++ view per table that turns the plain values
back into `Result`, strings and vectors, so its code reads as before:

| View | Header | Table | What the backend gets | The host side |
|---|---|---|---|---|
| `HostFiles` | `UiHostFiles.hpp` | `files` | pack files by asset id (and the ids under a prefix), the engine code rules, images | `PackFiles` over the asset index |
| `HostLog` | `UiHostLog.hpp` | `log` | the log | the process log |
| `HostTime` | `UiHostTime.hpp` | `now_seconds` | seconds since start | `AppClock` |
| `HostText` | `UiHostText.hpp` | `text` | texts by key with borrowed arguments, the languages, upper and lower case, numbers | the text catalog |
| `HostInput` | `UiHostInput.hpp` | `input` | the player's actions, the device in use, the button prompts of its controls | `InputFeed`, bound to the frame's input |
| `HostGfx` | `UiHostGfx.hpp` | `gfx` | textures, geometry, image smoothing, the cursor | `RendererGfx` over the UI renderer |

The frame's draws go the other way. The backend keeps its own draw list (`UiDrawList.hpp`,
`dwe_ui_draw_list`): per draw a geometry handle, a texture handle, the translation, a 2D affine transform or a pointer
to a 4x4 one, a scissor and flags (scissor, sharp texels, 4x4 transform). After the backend's update, `UiFrame::update`
hands the host a pointer to that list (no copy); `ui` owns the pipeline and `UiRenderer::draw` replays the list in the
UI pass. The list stays valid until the backend's next update. The host keeps a released geometry or texture handle,
and what it names, until the list submitted after the release is replaced too, so a list never names a handle that
was reused.

Platform events reach the backend as `ui::UiEvent` values (`UiEvent.hpp`), turned from the platform's by `UiFrame`.
The finger drag and fling over a list is `ui::TouchFling` (`UiTouchFling.hpp`), a helper of `ui` the backend adapts
its lists to.

### The C header {#c-header}

`packages/ui_backend` holds the C ABI between the host and a UI backend: `dwe_ui_backend.h` (ABI 1.6, `DWE_UI_ABI`),
which includes the host's half `dwe_ui_host.h`, and `dwe_ui_types.h`, the contract's keys, value and entry kinds and
descriptors, which the generated `dwe_ui_contract.h` includes instead of defining them. All three are plain C99 that any
module, in C or C++, may include; the `dwe::ui_backend_abi` target only adds their folder. The host's side is
`dwe_ui_host`: its caps, its `user`, the contract table, and the tables for the log, the game's side of the contract
(settings, commands, reports, cues), files, text, input and gfx, plus the clock and `last_error`. The backend's side is
`dwe_ui_backend_api`: create, destroy and one sub-table per facet of `ui::Backend` (frame, screens, look, hud, addons).
A backend's entry function (`dwe_ui_backend_entry_fn`) fills it after checking the host's ABI major, caps and contract
hash. An optional `dwe_ui_dev_api` holds inspection, reload and scripts. Since ABI 1.1 `extension(name)` hands out
tables a backend adds beyond the facets; `dwe_ui_documents.h` (`dwe_ui_documents_1`) is the one RmlUi gives, the calls
of `ui::Backend` that speak of documents, skins, fonts and addons by name, so the whole RmlUi surface crosses the C
header. Since ABI 1.2 the contract table also describes the results of its queries and actions (`dwe_ui_result`,
`dwe_ui_result_field`; see [results](../modding/ui-api.md#results)). Values cross as `dwe_ui_value`: bool, int, Q16.16,
double and UTF-8 slices. The T0 profile (`DWE_UI_PROFILE_PS1`) drops doubles and strings. Keys cross as `dwe_ui_key`, an
entry id and up to three indices. The arguments a screen opens with come as `dwe_ui_field`s keyed by that screen's
argument entries, and an event's table as fields whose `key.entry` is the field's place in `result_fields`, from 1.
Since ABI 1.3 a backend that names `DWE_UI_CAP_TYPED_VALUES` in its `uses_caps` gets text keys, enums, assets, whole and
fixed point numbers as those kinds: an enum is its place in the entry's id set (`dwe_ui_entry_sets::value_set`), and a
text key and an asset are ids the host gives (`id_of`, `id_text`). A value that does not fit its kind crosses as it is,
and any other backend gets texts and doubles as before. ABI 1.4 adds `texture_create_mipmapped` to the gfx table; a host
whose table ends before it gives `texture_create` instead. ABI 1.5 adds the world map's actions to the input's, and ABI 1.6 the battle's fourth technique slot. Every struct starts with its `size`, so a minor version only
appends. `dwe_ui_backend_c99_tests` compiles the header as C99 on both profiles, with its sizes and offsets checked. The
generator fails when the value and entry kinds it names differ from `dwe_ui_types.h`.

`DweUiBackend.hpp` is the C++ side, header-only so a backend outside dwe needs only this folder: helpers for values and
keys, `OwnedValue` (a value that keeps its text), `plainValue` (the text or the number a typed value stands for),
`refusal` (why a backend may not run on a host) and `ui_backend::Instance`, which asks an entry for its table, checks it
and creates the backend, and destroys it with itself. The `ui_backend` module adds `RecordingBackend`, a backend that
draws nothing: it pulls the settings the host says changed through the host's contract table, records screens, looks and
events, and sends the commands, reports and cues a test queued on the next update. Its `eval` scripts queue them by
contract name too: `command`, `report`, and `echo`, which sends a command with the value a setting had when last pulled.
Its log replays on another backend with `replay`. Its static entry is `dwe_ui_backend_entry_recording`.

`ui::tableBackend(entry)` (`UiTableBackend.hpp`) is what `ui::createUi` takes to run a backend of the C header:
`ui::Backend` over the table the entry hands out, so the game's calls reach the backend as they reach RmlUi. The
settings stay in dwe: `UiDesc::contract` gives the host the game's contract (the generated `dwe_ui_contract_table`),
`ContractKeys` turns its names into keys and back (`player.chart.3.level` is the entry `player.chart.<n>.level` with
index 3; an index can also be one of the names of an id set, `player.tool.2.icon`, from a list the contract gives or,
for the species and interfaces, one the host fills as it meets them), and `ContractStore` keeps the settings' values, tells the backend which keys changed before its update,
answers its pulls through `dwe_ui_host::game` and keeps the commands, reports and cues it sends for the facets. An
option is a setting and a command under one name, and a name that several screens have uses its first screen's entry. A
setting the contract does not name has no key: a backend with the documents extension gets it by name (`set_setting`),
so the classic UI's own settings still reach its documents; any other does not see it, and the host says so once in the
log. A group the table leaves NULL
(look, hud, addons, dev) answers nothing; documents by name need the dev group or the documents extension. Files cross
borrowed: `HostFiles::borrow` hands the host's bytes and gives them back when done, and a text longer than the
caller's buffer is formatted once and served whole on the next call. The
contract tests (`ui_contract_tests`) send a setting in and expect the command out on the recording backend and on
RmlUi alike.

A backend without the documents extension gets its input ready to use. `tick` brings the menu steps of the player's
device (`DWE_UI_NAV_*`), with the repeats of a held direction; Start counts as the menu step while the game has no menu
to open (`DWE_UI_NO_SCREEN` in `set_menu_screen`). Every pointer event says where the pointer is, and the parts of a
wheel step add up until they make a whole one. `dwe_ui_create::pack_folder` is the asset folder of the `addon.yaml` that
asked for the backend (`ui/addons/modern`), or `ui` for the game's own choice: the backend reads its own files there.

### Answers for a backend {#ui-answers}

`dwe_ui_host::game` also answers the contract's queries and starts its actions, so a backend gets them without Lua and
without a second copy of the logic. The `ui_answers` module runs the game pack's `ui/api/*.lua`, the same scripts the
classic UI's documents load, in a script VM of the host's: their `ui.setting` reads the host's settings, `ui.send`
queues a command as the backend's own would, and `text` is the game's catalog. `ui` only knows the interface
(`UiContractAnswers.hpp`); the app hands the maker in `UiDesc::answers`, and without one both calls fail with a message.
The VM starts the first time a backend asks for something or, for one without the documents extension, a setting
changes, so the classic UI never pays for it.

The `Ui` closes the contract before it destroys the backend: the answers end and the screens are let go, so a query, an
action, a command or a report sent from the backend's `destroy` gives 0 and one line in the log. A setting still reads,
and so do the other host tables.

An answer crosses as rows (`dwe_ui_field`). `key.entry` is the field's place in the contract's `result_fields`, from 1,
or 0 for the answer itself, and `key.index` its place in each list around it, outermost first, from 0 (the generator
refuses more than 3 lists one inside the other). A list comes before its items as a `DWE_UI_V_TABLE` row with their
count, and a record as one with 1; a missing field has no row, and `nil` no rows at all. A query with more rows than the
caller has room for says how many it needs. An action gives 1 when the game was asked, or 0 and the reason. A table where
the contract says a value, or the other way round, is an error that names the field.

The same scripts say which settings are events (`event_source`), and the host fires those at a backend without
documents when the setting changes. The game's tests ask every query and action through the C table, with the settings
empty and full and with plain and typed values, and compare each with what the documents' Lua gets.

### Linked backends and libraries {#ui-plugins}

The CMake list `DWE_UI_BACKENDS` (default `rmlui`) names the backends the game links; the first is the built-in
default. CMake writes their static entries into a table the game hands to `ui::chooseBackend` (`UiBackendChoice.hpp`)
with the wish of the UI pack: the `backend:` key of its `addon.yaml`, either a linked backend's name or a library file
next to the `addon.yaml`. A library is opened only when the game is built with `DWE_UI_PLUGINS` (off by default, since
a pack's library runs native code), only from a pack on disk, only inside the addon's folder, and must export
`dwe_ui_backend_entry`. `checkBackendUiApi` refuses a backend of another ABI major, one whose `ui_api` range leaves out
the game's version, or one built for another contract (`contract_hash` other than 0 or the game's). A wish that cannot
be met never stops the game: one line in the log says why, and the default runs instead. The contract tests load a
small test library on Linux and check every refusal.

A backend that lives in another repository joins the build with `DWE_UI_BACKEND_DIRS`, a CMake list and an environment
variable of `name=folder` pairs: the folder's `CMakeLists.txt` makes the target `ui_backend_<name>` with the entry
`dwe_ui_backend_entry_<name>`, and the name joins the linked ones after the default. `dev.sh` mounts each folder
read-only at its own path, so the paths must be absolute.

`dwe_ui_plugin_smoke [library]` opens a backend's library as the game does, by default the recording backend
(`recording_backend`) next to the program, sends a setting through it and waits for the command that comes back. It
needs no window, content or sources, so the same program checks the plugin path on Windows: build both with
`PRESET=windows-cross packages/tooling/dev.sh build --target dwe_ui_plugin_smoke`, copy them to one folder and run it.
The program links the whole engine, so a PC without a Vulkan driver also needs the `vulkan-1.dll` the build leaves next
to it.

## Limits

`packages/tooling/ci/arch_limits.py` measures the C++, Lua, Rust, TypeScript and Python sources of `apps/` and
`packages/` (function, nesting and class measures for C++ and Python); generated code and data stay out. Over a
warning limit is a warning. Over an error limit is an error anywhere: the whole tree meets the limits, and the CI
runs `arch_limits.py --strict`, which fails on any place over an error limit. The lint holds the files a change adds,
moves or edits to the same limits; without `--strict` an untouched file outside `packages/features`,
`packages/engine/modules` and `packages/engine/routing` only warns, so a local run on old code stays quiet.

| Metric | Warning above | Error above |
|---|---|---|
| Lines of a file | 300 | 500 |
| Lines of a function | 40 | 80 |
| Nesting of control blocks in a function | 3 | 3 |
| Cognitive complexity of a function | 15 | never |
| Members of a class | 20 | 20 |
| Local includes of a header | 10 | 10 |
| Mutable globals and statics outside `platform` | 0 | 0 |
| Literal tables of more than 20 rows | 0 | never |
| Files named `Manager`, `Helper`, `Util` or `Misc` | 0 | 0 |
| C++ files not in PascalCase (new or moved) | 0 | 0 |
| Files under `include/dwe/` or a `src/` inside `src/` | 0 | 0 |
| Public headers of a package | 12 | never |
| Public header names two packages share | 0 | never |
| Packages without the README form | 0 | 0 |
| `take*()` calls in `apps/game` and the features | 0 | never |
| Includes of another package's private files, game includes in `packages/engine` | 0 | 0 |

Some rules are errors everywhere: only `apps/`, `packages/`, `vendors/` and configuration files at the root, no
dependency cycle between packages, no flat public header name in two packages, no `take*()` call from a feature into
another one (features talk through domain events), no test that passes without checking anything, and no module
that the dwx-only build of the root `CMakeLists.txt` (`DWE_DWX_ONLY`, the Android release's host job) adds before the
modules it depends on. A file that
registers a doctest reporter or listener may keep the state it shares with the test's `main` in a static, since doctest
builds those itself. The report also counts, without a limit, the production files of more than 500 lines, the C++
files of each folder and the files of `apps/game`.

### New or moved code

A file is new or moved when the change adds its path and no file of the same name leaves: a file split out of a big
one, or renamed in PascalCase when its module moves (D8), is new code; a folder that only changes place keeps its
files' names and stays old code. A package whose build file is new is a new package, and its README must have the
fixed form.

## Tests that need the user's assets

A test that needs the user's disc or extracted content (`DWE_DISC`, `DWE_CONTENT`, `DWE_DECOMP`) gets the path from
`TestSupportUserAssets.hpp`. Without it, the test case is marked skipped (`dwe::test_support::skipCase`) and
returns; a case that checks nothing after being marked counts as skipped, and a run whose every case skipped exits with
77, which ctest shows as skipped (`SKIP_RETURN_CODE`). Name such a case "the user's disc…" so it gets a ctest entry of
its own. A test that returns early without marking itself is what the limit "tests that pass without checking
anything" counts.

## Feature map

`apps/docs/features.yaml` lists each feature the player reaches, the module that owns it, how to reach it and the tests that
prove it. A pull request that adds or changes a feature updates its entry and shows the evidence it names.

```yaml
- id: coop.rejoin
  module: coop
  reach: "Play online → Join; cut the guest's network and join again"
  proof:
    unit: [apps/game/tests/CoopRejoinTests.cpp]
    e2e: []
  evidence: "the guest back in their seat"
```

`packages/tooling/ci/feature_map.py` checks that each entry has every field, a module that exists and proof files that exist; a
feature without proof is a gap it counts as a warning.
