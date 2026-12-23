# inventory

The inventory: the player's bag, their money, item use and trading.

## Public files

- `FairTrades.hpp`: the prices dwe corrects so that no trade can be repeated for a profit
- `Inventory.hpp`: the bag and the money: adding and taking items and money
- `InventoryBagMenu.hpp`: the bag menu's commands: moving, discarding and sorting
- `InventoryDefeatLoss.hpp`: the items a defeat loses
- `InventoryCards.hpp`: the player's card collection and the card packs
- `InventoryCardShop.hpp`: the card shop's stock and trades
- `InventoryMeritShop.hpp`: the merit exchange
- `InventoryRules.hpp`: the inventory section of a ruleset
- `InventoryShop.hpp`: the shops' trade
- `InventoryStacking.hpp`: how items stack in a bag slot
- `InventoryTools.hpp`: the player page's tool slots: the tool list rules and the tool box
- `InventoryTrade.hpp`: a co-op trade's swap of items
- `InventoryUse.hpp`: what came of using an item
- `InventoryYaml.hpp`: the inventory's state as YAML for its save section
- `ItemEffect.hpp`: what using an item does, as a plain description
- `ItemEffects.hpp`: resolves an item's effect from data/item_effects

## Diagram

```mermaid
graph LR
  Session -->|use, buy, sell| Inventory
  Inventory --> InventoryStacking
  Inventory -->|inventory rules| InventoryRules
  InventoryUse --> ItemEffects --> ItemEffect
  InventoryShop --> Inventory
  InventoryCardShop --> InventoryCards
  InventoryMeritShop --> Inventory
  InventoryYaml -->|save section| Inventory
```

## Package

- Folder: `packages/game/inventory`; CMake targets: `dwe::inventory` (`game` layer).
- Depends on: `assets`, `core`, `ruleset`.
- Documentation: [modules/game/inventory](https://indie-modding-games.github.io/dw-engine/modules/game/inventory).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter inventory
packages/tooling/dev.sh test --filter inventory       # its tests (ctest label inventory)
packages/tooling/dev.sh test --filter ...inventory    # and those of everything that depends on it
```
