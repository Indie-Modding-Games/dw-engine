# modes

The game modes (`dwe::game::modes`, `game` layer): which games the player can start. A mode joins a way of
playing with the rulesets it admits and, optionally, the options its games fix; the game brings two, the
[game variants](../../architecture/game-variants.md) **Classic Enhanced** and **Folder Mode**, plus the card expansion's mode
([below](#modes-that-start-outside-the-field)), and a mod adds its own with a manifest. It depends on `core` and `assets`; it draws nothing.

The original has no modes: its new game is always the same story. Modes are there so that the player picks the
original's rules or the expanded game, and so that a mod can bring, for example, a battle arena without the story
(card #111). At new-save creation the mode selector replaces the old hidden-content activation: the chosen mode defines
the save type and is stored in the new save.

## The manifest

Each mode is a `modes/<id>/` folder of a pack with a `mode.yaml` (schema `packages/content/schemas/mode.schema.json`,
which `dwx validate` checks):

```yaml
id: classic                           # the folder's name
name: modes.classic_name              # localization key for the name
description: modes.classic_description
ruleset: original                     # the ruleset it starts with
rulesets: [original]                  # the ones it admits; includes ruleset
battle: classic                       # optional: classic (default) or folder, the battle a new game plays
battles: [classic]                    # optional: the battle systems its player may switch to; includes battle
order: 0                              # position in the list (then the id)
entry: field                          # optional: field (default) or the UI screen the mode starts at
options:                              # optional: option name -> the value its games fix
  difficulty: normal
  rare_items: false
```

All the keys but `options`, `randomizer`, `battle`, `battles` and `entry` are required and no others are accepted.
`randomizer: true` lets the mode's new games be [randomized runs](randomizer.md) (`GameMode::randomizer`, off by
default); the game sets it on Folder Mode only. The battle system (`classic` or `folder`,
[Battle systems](../../architecture/folder-battle.md)) is saved with the game in its `mode` section; a save without it
plays `classic`. `options` is read into `GameMode::options`
(`OptionPin`: option and value as text); the game applies it (`apps/game/src/mode_options.hpp`). A pack on top replaces a mode by giving the same folder,
like any asset.

## Usage

```cpp
auto catalog = dwe::game::modes::ModeCatalog::load(files);   // the modes of the mounted packs
if (catalog.asksMode()) { /* more than one: the new game asks */ }
const dwe::game::modes::GameMode* mode = catalog.defaultMode();   // folder, or the first
```

- **Catalog**: `ModeCatalog::load` reads each `modes/<folder>/mode`, checks that each of the mode's rulesets exists
  (`rules/<id>/ruleset`) and leaves out, with its reason in the log, the mode that cannot be read: a broken mod does not stop
  the game from starting. It sorts by `order` and then by id.
- **New game**: the title screen (`apps/game/src/flow/title/TitleNewGame.cpp`, `NewGameModes`) shows the
  `ui/new_game_mode` list only if there is more than one mode; with one (a mod that replaces both), nothing is asked.
  This is the step that replaces the old "activate hidden content" question: choosing the mode when the save is created
  defines its type and writes `PlayStart::modeId`. The rules screen (`ui/new_game_rules`) still appears for a mode that
  offers `original` and `oculto`; in the intended flow it only picks a Folder Mode ruleset and never asks to activate
  hidden content ([task 10](../../architecture/game-variants.md#task-plan)). Another mode starts with its `ruleset`. The
  test routes that do not ask for rules do not ask for a mode either: they play Folder Mode (`DefaultMode`) with the
  command line's `--ruleset`. After the mode and its rules, a mode with `randomizer: true` shows the
  [randomizer's setup](randomizer.md) (`ui/new_game_randomizer`).
- **Command line**: `--mode <id>` starts that mode right away, skipping the title screen
  (`StartOptions::mode`, `GameStarts::startMode`); it can not go with `--load`, and a mode no pack has fails the start.
  The launcher passes it only to a game that lists it in `--launcher-flags`. A field mode starts a new game with its
  ruleset (or the `--ruleset` given) and its battle system.
- **Saving**: the session saves the mode in the `mode` section (`id`) and in the header's summary (format 4); a game
  saved before modes does not have it, and one saved before the variants has `original`: both load as `folder`
  (`currentModeId`, `session::ModeSave`). `SessionRuleBook::mode()` returns it.

## Modes that start outside the field

A mode with `entry` set to a screen id (`ui/<screen>`, registered in the UI addon) does not start a story game: `--mode`
shows that screen, modal, and publishes the mode's id in the UI setting `entry.mode`. These modes stay out of the new
game's list: `ModeCatalog::modes()` holds only the field ones, `standalone()` the others and `findAny(id)` looks in
both. The game ships one, `cards` (the card expansion, order 10, `entry: card_duel_hub`), which the launcher's card
tile starts ([Games](../apps/launcher.md#what-the-player-sees)); its screen offers a quick duel against the computer, the
starter deck and quit ([card_duel](card_duel.md#where-duels-start)). Like every mode it still needs the base game's content mounted.

## Pending

- A mode still does not choose which systems run (an arena without a field, for example): the session always mounts those of the
  story. It waits for the arena mode's design (#118).
- The list shows the first six modes; it does not paginate.
- The legacy `ui/new_game_rules` still asks to activate hidden content after the mode choice; task 10 folds it into the
  new-save mode selector.
- The rest of the work is tracked in the [game variants task plan](../../architecture/game-variants.md#task-plan).
