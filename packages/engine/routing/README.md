# routing

The routes of the UI commands (D6): a controller declares a constexpr table of `on<CommandId>(handler, when<>, as<>)`
rows next to it, and the composition root adds it to the `CommandRouter`, which gives each command to its one handler.
The command ids are generated from the UI contract, so a misspelt command does not compile. Generic: no game
knowledge. Read [the composition guide](https://docs.project-folder.com/architecture/composition#routes).

## Public files

- `ArgumentConversion.hpp`: `as<>`, the UI value to the handler's argument
- `CommandRouter.hpp`: gives each command to its route; one handler per command
- `MenuAction.hpp`: the menu moves a document sends as text, and their conversion
- `RouteCondition.hpp`: `when<>`, whether a route may run now
- `RouteOutcome.hpp`: what became of a command
- `RouteTable.hpp`: `on<>`, `hold<>` and `commands()`, a controller's table
- `RouteTrace.hpp`: sees every dispatched command, for the autotest and the oracle

## Diagram

```mermaid
graph LR
  Ui -->|UiCommand| CommandRouter
  CommandRouter -->|holds first| HoldRoute
  CommandRouter -->|when, as| Route --> Controller
  CommandRouter --> RouteTrace
```

Build and test only this package: `packages/tooling/dev.sh test --filter routing`.
