# script

The Lua virtual machine and the only door from mods into the engine: the published API, the hooks, each pack's
sandboxed environment and the budgets that stop a script that runs too long. Target `dwe::script` (`services` layer);
depends on `assets`, `core`, `input`, `input_gamepad` and `localization`. Read
[modules/engine/script](https://docs.project-folder.com/modules/engine/script).

## Public files

- `ApiRegistry.hpp`: the functions and values the engine publishes to scripts, by namespace
- `BudgetStop.hpp`: why the budget stopped a script
- `HookRegistry.hpp`: the hooks systems declare and fire, and the handlers packs add to them
- `ModEnvironment.hpp`: the sandboxed environment of one pack's scripts
- `ScriptApiVersion.hpp`: the version of the Lua API that scripts see
- `ScriptCoroutine.hpp`: a pack's script module and the coroutines the engine steps
- `ScriptEngineCode.hpp`: which packs may run code as the engine
- `ScriptLuaStack.hpp`: what the Lua bindings share for the stack: pushing and reading values, copying tables
- `ScriptVm.hpp`: the virtual machine, its limits and the console's commands

## Diagram

```mermaid
graph LR
  Engine[engine systems] -->|publish| ApiRegistry --> ScriptVm
  Engine -->|declare, fire| HookRegistry --> ScriptVm
  Packs[pack scripts] --> ModEnvironment --> ScriptVm
  ScriptVm --> Budget[instruction, time and memory budgets]
  ModEnvironment --> ScriptCoroutine
```

Build and test only this package: `packages/tooling/dev.sh test --filter script`.
