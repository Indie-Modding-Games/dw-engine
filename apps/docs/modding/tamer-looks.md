# Tamer looks

A pack can dress the tamer: parts per slot that change the tamer's model as it loads. It is all data, in
`data/tamer_looks`, composed part by part like the other tables ([packs and ids](packs.md)). Without the table, or
with nothing picked, the tamer is the base model.

## Playing

When the packs have parts, the look page opens after the opening's questions of a new game (a New Game+ too), and
later from the player page's **Look** button. Up and Down pick a slot, Left and Right (or a click) change its part, and
Enter or Esc keep the look; on a pad, the stick and the confirm or cancel button. Each change shows on the tamer at
once in the field. A slot shows only when it has parts; the first and last step of every slot is the base tamer's.

The look is saved with the tamer (the `tamer` section's `look`, a slot to part id map); a save without it loads with
the base tamer. A ruleset's `plus_keeps` says whether a New Game+ keeps it ([New Game+](../modules/apps/game.md#new-game)).

## The table

```yaml
parts:
  - id: my_pack:red_shirt
    slot: shirt                 # body, skin, hairstyle, hair_colour, face, shirt, trousers, shoes or backpack
    name: my_pack.red_shirt     # text key of its name on the look page
    recolor:
      - { from: "#204080", to: "#802020", range: 24, materials: [shirt] }
  - id: my_pack:no_backpack
    slot: backpack
    name: my_pack.no_backpack
    hide: [backpack]            # the base model's materials, by name, left undrawn
  - id: my_pack:cap
    slot: hairstyle
    name: my_pack.cap
    add: my_pack:models/cap     # a model rigged to the tamer's skeleton; its primitives join the tamer's
  - id: my_pack:tall
    slot: body
    name: my_pack.tall
    model: my_pack:models/tall  # draws the tamer with this model instead, rigged and animated like the base
```

A part takes any of `model`, `add`, `hide` and `recolor`. They apply in this order: the worn `model` (the last slot's
that has one), then every `add`, then every `hide`, then every `recolor`.

- `recolor` moves each texel within `range` (per channel, 0 to 255, default 0) of `from` by the difference to `to`,
  so the shading stays. With `materials` only the images those materials use change, else every image.
- `add` needs the same skeleton as the tamer's model (the same nodes and skin joints); a part that cannot be added
  is left out with a warning in the log and the rest of the look is worn.
- A slot is a hairstyle and a colour at once only through two slots: `hairstyle` adds or hides, `hair_colour`
  recolours.

The engine code is `apps::TamerLookBook` (packages/field_scene: `TamerLooks.hpp`, `dressModel`), the page is
`ui/tamer_look` (`TamerLookController`), and the schema is `tamer_looks.schema.json`. The tests use only neutral
parts (`TamerLooksTests.cpp`); the base game ships no parts.
