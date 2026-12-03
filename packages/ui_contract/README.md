# ui_contract

The game's UI contract: what the game offers the UI's documents and takes from them. The table and the typed
`CommandId` are generated at build time from `packages/content/packs/ui/contract.yaml` by
`packages/tooling/codegen/ui_contract.py`, which also writes the documents' `commands` table
(`packages/content/packs/game/ui/api/commands.lua`). See
[the composition](../../apps/docs/architecture/composition.md#contract).

## Public files

- `UiContract.hpp`: `gameUiContract()`, the engine's Lua API followed by the game's entries.

## Diagram

```mermaid
graph LR
  yaml[contract.yaml + contract/screen.yaml] -->|ui_contract.py cpp| CommandId[CommandId.hpp, UiContractTable.cpp]
  yaml -->|ui_contract.py lua| lua[packs/game/ui/api/commands.lua]
  CommandId --> CommandRouter
  CommandId -->|the game's tests| page[ui-api.md]
```

Build and test only this package: `packages/tooling/dev.sh test --filter ui_contract`.
