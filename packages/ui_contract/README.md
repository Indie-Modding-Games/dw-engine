# ui_contract

The game's UI contract: what the game offers the UI's documents and takes from them. The table, the typed
`CommandId` (the commands) and `OptionId` (the options) are generated at build time from
`packages/content/packs/ui/contract.yaml` by `packages/tooling/codegen/ui_contract.py`, which also writes the
documents' `commands` and `option_ids` tables (`packages/content/packs/game/ui/api/commands.lua`). See
[the composition](https://docs.project-folder.com/architecture/composition#contract).

## Public files

- `UiContract.hpp`: `gameUiContract()`, the engine's Lua API followed by the game's entries.

Generated at build time next to it: CommandId.hpp (`CommandId`, `CommandNames`, `commandName()`, `commandIdOf()`),
OptionId.hpp (`OptionId`, `OptionNames`, `optionName()`, `optionIdOf()`), EntryId.hpp (`EntryId`, the stable id of
every entry, and `ContractHash`) and dwe_ui_contract.h (the same contract as C data: one `dwe_ui_entry_desc` per
entry in `dwe_ui_contract_table`, the id sets an `<id>` index takes, the fields of each query's result, the hash and the T0 profile, over the types of ui_backend's `dwe_ui_types.h`). The ids come from
`packages/content/packs/ui/contract.ids`; see [ids and tiers](https://docs.project-folder.com/modding/ui-api#ids-and-tiers).

## Diagram

```mermaid
graph LR
  yaml[contract.yaml + contract/screen.yaml] -->|ui_contract.py cpp| CommandId[CommandId.hpp, UiContractTable.cpp]
  ids[contract.ids] -->|ui_contract.py cpp| cdata[EntryId.hpp, dwe_ui_contract.h, descriptors, T0 table]
  yaml -->|ui_contract.py ids| ids
  yaml -->|ui_contract.py lua| lua[packs/game/ui/api/commands.lua]
  yaml -->|ui_contract.py ts| ts[schemas/ui_api/ui_api.d.ts]
  CommandId --> CommandRouter
  CommandId -->|the game's tests| page[ui-api.md]
```

Its tests also run the contract both ways on two backends: a setting in and the command it sends back out, on
ui_backend's recording backend (through `ui::tableBackend`) and on RmlUi.

Build and test only this package: `packages/tooling/dev.sh test --filter ui_contract`.
