# screens

The view models of the game's screens: what combat, the field HUD, the partner's status page, the bag and the menus show.
Each one is a plain value built from the session and the battle, published to the UI as the settings its document reads;
no rule is decided here.

## Public files

- `BagView.hpp`: the item bag page and its settings.
- `BattleIntro.hpp`: a battle's opening (the anger marks, then the banner and its burst) and its settings.
- `BattleIntroBanner.hpp`: the "BATTLE" banner's pieces, their flight, flash and burst, and the banner of a language.
- `BattleView.hpp`: the battle screen while it runs and the end box after it, and their settings.
- `CareMenuView.hpp`: the care menu: the partner's needs now, the most urgent first.
- `CommandShout.hpp`: the player's shout of a command over the battle.
- `DamageNumbers.hpp`: the battle's floating numbers.
- `FieldHudView.hpp`: the field HUD (clock, bars, needs, HP and MP).
- `ItemMenuCursor.hpp`: the cursor of an item menu whose rows do not scroll.
- `LivesBox.hpp`: the lives box of a lost life.
- `NameKeys.hpp`: the text keys of the names the screens show (species, items, moves, maps, commands).
- `PartnerStatusView.hpp`: the partner's status page, its extras and its technique grid.
- `PartnerTraitsView.hpp`: the partner menu's traits page, shown when the ruleset has traits.
- `PlayerPerksView.hpp`: the player page's Perks tab, shown when the ruleset has player level perks.
- `PlayerToolsView.hpp`: the player page's tool slots and their settings.
- `ScreenSettings.hpp`: a screen's settings, list entry names and `publish`.
- `ScreensCommandMenu.hpp`: the command strip's motion.
- `ScreensDeathCountdown.hpp`: the countdown over the fallen partner.
- `ScreensEnemyHpBars.hpp`: the enemies' HP bars and the cup match marks.
- `ScreensFieldKeys.hpp`: the fields of the list entries more than one view publishes.
- `ScreensFinisherGauge.hpp`: the finisher's charge gauge.
- `ScreensHudMath.hpp`: the original's screen lines and the battle HUD's rounding to a tenth.
- `ScreensPartnerBars.hpp`: the slide of the partner's bars.
- `ScreensStunSigns.hpp`: the stun signs over the fighters.
- `TechniquePages.hpp`: a page of the technique grid: 7 rows of 8 cells.

## Diagram

```mermaid
graph LR
  session[session: PartnerView, BattleAftermath] --> views[BattleView, PartnerStatusView, FieldHudView, BagView]
  battle[battle: Battle, BattleResult] --> views
  names[NameKeys] --> views
  views -->|settingsOf| settings[ScreenSettings]
  intro[BattleIntro + BattleIntroBanner] -->|settingsOf| settings
  settings -->|publish| ui[ui documents]
```

- Folder: `packages/screens`; CMake targets: `dwe::screens` (`apps` layer).
- Depends on: `assets`, `battle`, `core`, `inventory`, `localization`, `partner`, `ruleset`, `session`, `ui`.
- Layout: `CMakeLists.txt` (the package and its dependencies, with `dwe_add_module`), `src/` (the public headers at its
  root, the banner's plane math in `src/intro/`) and `tests/`.
- Documentation: [modules/apps/screens](https://indie-modding-games.github.io/dw-engine/modules/apps/screens).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter screens
packages/tooling/dev.sh test --filter screens       # its tests (ctest label screens)
packages/tooling/dev.sh test --filter ...screens    # and those of everything that depends on it
```
