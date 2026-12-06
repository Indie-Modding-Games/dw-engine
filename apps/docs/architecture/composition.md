# Composition

How the game's features are built and joined (plan D1). Each feature is a package that builds itself from what it
needs; one hand-written file, the composition root, creates them in order and wires them. There is no template module
graph and no DI container: reading `apps/game/src/Composition.cpp` from top to bottom is reading the game's wiring.

```mermaid
graph TD
  Composition[apps/game: Composition] -->|create Deps| Feature[packages/features/*: XFeature]
  Composition --> Router[routing: CommandRouter]
  Composition --> Modules[modules: EventBus, TickScheduler, ScreenStack, DynamicRegistry, LoadReport]
  Feature -->|addRoutes| Router
  Feature -->|implements| Port[XPort]
  Port -.->|absent| Null[XPort::Null]
  Session[session: SessionSystem] --> Lifecycle[apps/game: SessionLifecycle] --> Modules
  Composition --> SessionFeatures[apps/game: SessionFeatures] -->|one game| Feature
```

## Features

A feature lives in `packages/features/<name>/` (layer `features`, CMake target `<name>_feature`), in the package layout
of the [module rules](modules.md#folders): public headers at the `src/` root, the rest in plain subfolders, tests in
`tests/`. The bird transport (`packages/features/bird_transport`) is the reference:

| Piece | What it is |
|---|---|
| `BirdTransportDeps.hpp` | What the feature needs: references for the mandatory parts, `OptionalPort` for the rest |
| `BirdTransportPort.hpp` | What other code asks of it, with its `Null` object |
| `BirdTransportFeature.hpp` | `create(Deps)`, `addRoutes(router)`; implements the port |
| `talk/` | The rules of the talk (the service), no UI |
| `screen/` | The presenter (settings for the document) and the controller (its route table) |

The convention:

- `static std::unique_ptr<XFeature> create(XDeps deps)` builds the feature; it never reaches for a global.
- The feature owns its parts and exposes only its port and, when it takes UI commands, `addRoutes`.
- Code outside the feature holds the port (`XPort&` or `OptionalPort<XPort>`), never the feature's concrete class.

## Lifetime of the root

The app builds one `Composition` per run (`Composition::create({.ui})` in `run/AppGame.cpp`); the loop's scheduler,
the screen stack and the command router live as long as the app. The features of one game (the bird transport today)
start with it in `SessionFeatures` (`composition.session()`): `PlaySession` calls `start(SessionDeps)` with the game's
session and providers, adds the routes of the controllers it owns with `add(controller)` (its menu screens through
`addScreenRoutes(composition.session(), ...)`), and calls `end()` before it
goes away, which takes those routes out of the router (`CommandRouter::remove`) and leaves the ports on their null
objects. A new game starts them again; the root is never rebuilt. The co-op, versus and
online features are registered in `Composition::addLinkFeatures`, on `OptionalPort`s with null objects.

## Deps

`XDeps` is a struct with designated initializers. A **mandatory** dependency is a reference: the composition root cannot
build the feature without it. An **optional** one is `modules::OptionalPort<Port, Null>`: the port another feature gives,
or a null object that does nothing (`Port::Null` unless another is named). `OptionalPort::of(pointer)` picks one or the
other, and `present()` tells which.

```cpp
struct BirdTransportDeps {
  using Sound = modules::OptionalPort<SoundPort, SilentSound>;
  session::BirdTransport& transport;
  ui::Ui& ui;
  const session::GameSession& session;
  Sound sound{};
};
```

When a mandatory dependency is missing, the composition root does not build the feature: it writes why in the
`LoadReport` and hands the rest of the game the port's null object. The "composition" test
(`apps/game/tests/CompositionTests.cpp`) builds the root with every optional piece absent and checks that the game still
starts, every feature with its null object.

## Routes

A UI document sends commands by name (`ui.send(commands.BirdAction, "confirm")`). A controller declares which ones it
takes in a `constexpr` table next to it:

```cpp
static constexpr auto routes() {
  return std::tuple{
      routing::on<CommandId::BirdAction>(&BirdTransportController::act,
                                         routing::when<&BirdTransportController::talking>,
                                         routing::as<routing::MenuActions>),
      routing::hold<CommandId::OpenMenu>(routing::when<&BirdTransportController::talking>)};
}
```

- `on<Id>(handler, when<>, as<>)`: the handler for a command, the predicate that lets it run now and the conversion of
  the UI value to the handler's argument. A value that does not convert is `Invalid` and consumed.
- `hold<Id>(when<>)`: swallows a command while the predicate holds (the bird holds `open_menu` while it talks). Holds run
  before handlers.
- `CommandRouter::add(controller)` refuses a second handler for the same command, so every command has at most one.
  `dispatch` gives a `RouteOutcome` (`Unrouted`, `Refused`, `Invalid`, `Held`, `Handled`); `route` says whether the
  command is done with.
- A `RouteTrace` sees every dispatched command, for the autotest and the oracle.

The co-op lobby and online rooms (`CoopRooms`), co-op play (`CoopPlaySync`) and versus (`VersusLink`) sit behind a
`CommandPort`: a `ForwardingController` in `GameplayRoutes` routes their commands to the port. Each part behind a port
keeps its own route table (`CoopTrades`, `CoopDuels`, `GuestBattleCommands`, `CoopLobbyCommands`, `CoopRoomCommands`,
`VersusLink`) and the port runs it with `routeTakes`, `routeCommand` or `routeToFirst`
(`apps/game/src/routes/RouteRun.hpp`): holds first, then the handler its `when<>` allows. The battle's own commands go
through `BattleController` (a watched co-op battle's port first, else the battle screen's orders). No part reads a
command's name.

`CommandDispatch` (`apps/game/src/loop`) gives every command to the command router, in and out of a game, then to the
option router (behind the gate of the options the game's mode fixes, `PlaySession::refusesFixedOption`), then, with no
game, to the title's developer menu (a router of its own); what none of them takes is logged as unhandled.
The "UI contract against routes" test checks that every `CommandId` has exactly one handler: a route, or one of the
names still handled by the old chain. That pending list (`ChainCommands` in `apps/game/tests/CompositionTests.cpp`)
fails the test as soon as one of its names gets a route, so it only shrinks as screens move; it is empty since A1.

## Contract

`packages/content/packs/ui/contract.yaml` lists, in order, one file per screen (`contract/<screen>.yaml`) with what the
game offers the UI's documents: settings, options, commands, reports, arguments, queries and actions. At build time
`packages/tooling/codegen/ui_contract.py` (Python's standard library only) generates:

| Output | Where | What |
|---|---|---|
| `CommandId.hpp` | build tree, package `ui_contract` | `enum class CommandId`, `CommandNames`, `commandName`, `commandIdOf` |
| `OptionId.hpp` | build tree, package `ui_contract` | `enum class OptionId`, `OptionNames`, `optionName`, `optionIdOf` |
| `UiContractTable.cpp` | build tree, package `ui_contract` | `contract::gameUiContract()`: the engine's Lua API and the game's entries |
| `commands.lua` | `packs/game/ui/api/commands.lua` (in git) | `commands.BirdAction = "bird_action"` and `option_ids.Vsync = "vsync"`, ... for the documents |

A test checks that the committed `commands.lua` is the one the YAML generates (`ui_contract.py lua --check`); the API
page `modding/ui-api.md` and its JSON and Lua twins are checked against `gameUiContract()`. To add a command or an
option: add the entry to the screen's YAML, run `python3 -B packages/tooling/codegen/ui_contract.py lua`, then route it.
`CommandId` holds the commands only; an option keeps its name as a setting too, so the game compares it through
`OptionId`.
Options have a router of their own over `OptionNames` (`Composition::options()`), with the same route tables keyed by
`OptionId`. For the whole run its controllers are the options groups (`core/settings/SceneOptions`, `SoundOptions`, `GameRuleOptions`,
`CoopOptions`), the UI's own toggles (`UiToggleOptions`), the display's options (`DisplayOptions`: language, minimap,
window, scale, font, skin) and the UI addons (`UiAddonChanger`: `ui_addon`, `ui_plugins`). The options only a game
applies have two owners that never overlap: `PlaySettingRoutes` while a game runs (`SessionFeatures::addOptions`, free
exploration's switch among them) and, while none does, `TitleToggleOptions`, which keeps them in the settings for the
next game (`SessionFeatures::addIdleOptions`: a game's start takes it out of the router and its end puts it back).
Autosave has one owner in both states, `GameRuleOptions`, which also tells the running game. The handlers call the
changers' typed methods (`GraphicsChanger::change`, `VolumeChanger::changeMusic`, `UiAddonChanger::changeUi`...); no
changer reads a `UiCommand`. The test "every option of the UI contract has one handler, in a game and with none" reads
both states' tables; `UnroutedOptions` would list a deliberate exception (none today).

## Tick and events

`modules::TickScheduler` runs fixed phases in this order every tick: `Input`, `Network`, `Simulation`, `Events`,
`Present` (the last one in `present()`). Features implementing `FeatureLifecycle` get `onTick(phase)` in the order the
root added them, plus `onNewGame`, `onLoad` and `onShutdown`.

`modules::EventBus` carries typed domain events: `publish<E>(event)` queues it, `subscribe<E>(handler)` registers
`handler.onEvent(const E&)` and `unsubscribe(handler)` takes a handler off every queue before it dies. The scheduler
drains the bus at the end of every phase, so an event published in one phase is handled before the next one starts;
the loop also drains it before the frame update, which delivers what command dispatch published in the same frame,
and `FrameUpdate` drains it once more right after the play's update, so what the update published (`GameEnded`) is
handled on that frame.
Delivery goes in batches, one queue per type, reusing its buffers, so publishing does not allocate per event once the
queue has grown. An event published while delivering goes into the same drain; a cap (`MaxEventsPerDrain`) stops a loop
of events and drops the rest with an error in the log.

Events that used to be `take*()` polls across features live next to their publisher (`play/PlayEvents.hpp`:
`PartnerSceneEnded` (the boss arrival too), `BattleEnded`, `GameEnded`, `GameExitChosen`, `StoryBattleHeld`,
`StoryBattleHanded`, `StoryLockNoticed`, `SaveMachineClosed`). The subscriber keeps its own flag and
reads it at the same point the old poll ran, so the order inside the frame does not change; the story lock's notice
shows when the bus drains after the tick that changed the map, still before that frame's update.

`SessionLifecycle` (`apps/game`) is the `session::SessionSystem` that forwards the session's new game and load to the
scheduler, so features see the session's lifecycle without the session knowing them.

## Screens and the run-time registry

`modules::ScreenStack` keeps the open `FeatureScreen`s; the top one gets the input. `modules::DynamicRegistry` is the
one registry filled at run time, and only by Lua mods and UI addons (entries by kind and id, removed by owner): the
game's own features are wired in `Composition.cpp`, never registered.

## The run and its loop

`App::run` (`apps/game/src/App.cpp`) is the program's game run. It opens `AppCore` (the platform and the sound, the
run's tools, the player's settings, `PlatformShell` with the window, the GPU and the content, the menus' figures, the
movies and `UiShell`), builds `AppGame` on it (input and scripts, the title, the game's flow, the co-op and versus links,
the options, the movie and new-game flows and the starts between them), starts the first screen and runs `AppLoop`.
Everything is created in that order and closed in the reverse one.

```mermaid
graph LR
  Pump[EventPump] --> Timing[FrameTiming] --> Ticks[TickScheduler: MenuTick, LinkTick, PlayStep]
  Ticks --> Dispatch[CommandDispatch] --> Update[FrameUpdate] --> UiFrame --> Presenter[FramePresenter] --> Pacer[FramePacer]
```

Each frame: `EventPump` takes the autotest's route, the control channel and the window's events; `FrameTiming` turns the
frame's time into ticks; each tick runs the scheduler, where `MenuTick` (Input) handles the menus and the pause,
`LinkTick` (Network) the versus and the co-op links, and `PlayStep` (Simulation) the game's own step. A stage that takes
the tick whole (a movie, the opening's questions, the pause) sets `FrameState::tickHeld` and the later ones skip it.
The movie and the opening's questions are `FeatureScreen`s on the `ScreenStack`. After the ticks, `CommandDispatch`
hands the UI's commands to their owners, then `FrameUpdate`, `UiFrame`, `FramePresenter` and `FramePacer` update, draw
and pace the frame. The debug control channel is `remote/ControlLink`.

## Status

The bird transport is the first feature on this framework. The run's loop runs on the tick scheduler and the screen
stack; `PlaySession` still owns the game's other screens until phase A1 moves them into feature folders.
