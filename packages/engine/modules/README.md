# modules

The pieces a composition root joins features with (D1): optional ports with null objects, the fixed tick phases, the
typed domain events delivered in batches, the screen stack and the one registry filled at run time, by mods and
addons. Generic: it knows nothing about the game. Read [the composition guide](https://docs.project-folder.com/architecture/composition).

## Public files

- `DynamicRegistry.hpp`: what Lua mods and UI addons add at run time, removable by owner
- `EventBus.hpp`: typed domain events, queued per type and delivered in the Events phase
- `FeatureLifecycle.hpp`: the hooks a feature implements for a game's life
- `FeatureScreen.hpp`: a screen that takes the input while it is on top
- `LoadReport.hpp`: what was pruned, turned off, replaced or kept while loading, and why (format 2, `--load-report`)
- `OptionalPort.hpp`: a port a feature can go without, or its null object
- `ReferenceFallback.hpp`: every kind of reference by id and its written plan B (D11)
- `ScreenStack.hpp`: the open screens, the top one gets the input
- `TickPhase.hpp`: Input, Network, Simulation, Events, Present
- `TickScheduler.hpp`: runs the phases over the features in composition order

## Diagram

```mermaid
graph LR
  Composition --> TickScheduler & EventBus & ScreenStack & DynamicRegistry & LoadReport
  TickScheduler -->|onTick| FeatureLifecycle
  TickScheduler -->|Events phase| EventBus
  ScreenStack -->|press| FeatureScreen
  Composition -->|fills| OptionalPort
```

Build and test only this package: `packages/tooling/dev.sh test --filter modules`.
