# Card game disc

The card game's disc, as `packages/formats/src/drv` and `packages/formats/src/duel` read it and `dwx extract` turns it
into the `duel_base` pack (`apps/dwx/src/DuelExtractors.cpp`). The rules that use this pack are the
[card duel module](../modules/game/card_duel.md). The engine ships no card data: without the player's own disc the
pack is absent and every duel stays locked ([content](../modules/apps/content.md#card-game-content)).

Only the US release (`SLUS_013.28`) is extracted today. The EU (`SLES_039.00`) and JP (`SLPS_025.06`) releases are
recognised by their executables' SHA-1 (`DiscKnownReleases.cpp`, game `duel`) and reported as another region's
release, as the first game's EU and JP discs are. References are to the card game's decomp (`config/us/symbols*.txt`
and the sources it names).

## Identifying the disc

`dwx identify` hashes the boot executable, as for the first game. A known card-game executable adds a third word:
`supported us duel` (exit 0), `other-version eu duel` or `other-version jp duel` (exit 3). The first game's output
does not change. The game's own first-launch install refuses the card disc (`InstallPipeline::finishIdentify`, a
third word means `InstallProblem::NotTheGame`), so it is never installed as the base game.

## Drives (`*.DRV`)

The disc holds a few large files, `A.DRV` to `G.DRV` and `P.DRV`, each a small file system of its own. The original
opens a file by a path such as `B:\CARD2.CDD`, where the letter names the drive file (`main/system/cd_file.c`).

| What | Layout |
|---|---|
| Sector | 0x800 bytes; every sector number counts from the start of the drive file, for the root and for every folder |
| Folder | A run of 32-byte entries starting at its sector and ending at an entry whose key is 0. A folder can span several sectors (`B.DRV`'s `CARD` folder has 302 entries) |
| Entry | `u32 key`, `u32 sector`, `u32 size`, `u32 stamp`, `char name[16]` |
| Key | `0x80`: a folder. Otherwise `0x01` then the file's 3-character extension, little-endian: `0x44444301` is `CDD`, `0x4D495401` is `TIM`, `0x4E494201` is `BIN` |

`readDriveArchive` walks every folder once (a folder that lists itself or an ancestor is reported, not followed) and
names each file by its path, `CARD/LC000.TIM`; a byte of a name that is not printable ASCII becomes `%XX`. A file
whose sectors run past the drive's end is reported and cannot be read.

**Gotcha:** `B.DRV` holds a second `CARD2.CDD` at sector 12245 under a garbled name (`%83R%83S%81[%20%81%60%20CARD2`)
and with an older, shorter table. `findDriveEntry` takes the first exact match, the one the game loads.

## Card table (`B.DRV` → `CARD2.CDD`)

Read by `loadCardDatabase` 0x800457FC (`main/card/card_db.c:225`). An 8-byte header: magic `0ACD`, `u16` creature
count at +4, `u8` option count at +6, `u8` evolve count at +7. Then the creature records (0x13C bytes), the option
records (0xE2) and the evolve records (0x70); card ids run in that order from 0. The US table has 191 + 102 + 8 = 301
cards and is exactly 84312 bytes; `readCardTable` refuses a table whose size does not match its counts.

| Offset | Creature (0x13C) | Option (0xE2) | Evolve (0x70) |
|---|---|---|---|
| 0x00 | `s16` id | same | same |
| 0x02 | `u8` type | same | same |
| 0x03 | `name[0x16]` | same | same |
| 0x19 | `u8` reward rank (0: never a prize) | same | same |
| 0x1A | `attr`: specialty in the high nibble, level in the low one | 2 unknown bytes | `u8` evolve effect |
| 0x1B | `s8 dpCost` (points to evolve into it) | | text, 4 lines of 0x15 |
| 0x1C | `s8 dpBonus` (points it gives) | support conditions, 2 × 0x20 | |
| 0x1E | `s16` HP | | |
| 0x20 | 3 attacks of 0x1C: `s16` power, `s16` presentation[2], `name[0x16]` | | |
| 0x5C | | support actions, 3 × 0x10 | |
| 0x74 | support conditions, 2 × 0x20 | | |
| 0x8C | | `u8` support priority | |
| 0x8D | | text, 4 lines of 0x15 | |
| 0xB4 | support actions, 3 × 0x10 | | |
| 0xE4 | `u8` cross effect | | |
| 0xE5 | `u8` model | | |
| 0xE6 | `u8` support priority | | |
| 0xE7 | text, 4 lines of 0x15 | | |
| last | 1 unknown byte | 1 unknown byte | 1 unknown byte |

A support condition is `s8 active`, `s16 source[6]`, `s16 value[6]`, `s8 compare`, `s8 ops[4]`; an action is
`s8 active`, `s8 kind`, `s16 source[3]`, `s16 value[3]`, `s8 ops[2]`. Slots whose `active` byte is 0 hold leftovers
and never run (`KAW_runSupportEffect` 0x801E9C1C), so only active ones are kept. `compare`, `ops` and `kind` are kept
as unsigned bytes: a comparison past 5 is never true (`KAW_compareSupportValues`), and one US card holds 0xFF there,
which the rules read as equal (`apps/docs/modules/game/card_duel.md`).
The unknown bytes are checked: a non-zero one is a warning in the coverage report, never lost silently.

### Card texts

Names and texts are plain ASCII in the US release, with inline icons that `taggedText` turns into the text catalog's
tags: `*aN` → `{specialty:N}`, `*bN` → `{attack:N}`, `*cN` → `{color:N}`, `*dN` → `{icon:N}`, `*eX` →
`{level:X}`. Braces are doubled and any other byte becomes `{byte:XX}`. A card's 4 text lines are joined with `{br}`
and the empty lines at the end dropped.

## Decks (`B.DRV` → `DECK2.DEK`)

Loaded with the duel overlay by `startCpuDuel` 0x800416D8 (`main/duel/duel_launch.c`). An 8-byte header: magic `30KD`
and the count at +4 (159 in the US release), then records of 0x6E bytes: `u16 cards[30]`, `name[0x13]` at 0x3C,
`owner[0x15]` at 0x4F, `cpuStyle[4]` at 0x64 (place, attack, redraw, support), the music at 0x68, the stage argument
at 0x69, the stage at 0x6A, the prize pack at 0x6B, the experience a win gives at 0x6C and the partner armor at 0x6D.
Decks 0 to 0x8D are the computer's opponents and 0x8E to 0x90 the starter decks (`OPEN_giveStarterDeck` 0x801E826C).
A card id past the card table is a warning.

## Card art

`B.DRV` → `CARD/LC000.TIM` … `LC300.TIM`: the art of each card id, an 8-bit 64 × 64 TIM with one 256-colour CLUT. Each
becomes a PNG with its `_meta` YAML, as every TIM does ([TIM](tim.md)).

## Overlay tables (`P.DRV`)

`P.DRV` holds the overlays (`KAWSEG.BIN`, `EVOSEG.BIN`, `SAISEG.BIN`...), all loaded at 0x801DDF38. `DuelLayout` keeps
the addresses of each release (`findDuelLayout`); the US ones, all in KAWSEG:

| Table | Address | What |
|---|---|---|
| `KAW_PILE_EFFECT_CARDS` | 0x801FB9A8 | 24 card ids the computer checks (`kawseg/cpu/kaw_card_queries.c`) |
| `KAW_VOIDING_CARDS` | 0x801FB9D8 | 5 card ids (the table has 6; the code checks 5) |
| `KAW_RECOVERY_CARDS` | 0x801FB9E4 | 33 card ids (of 34) |
| `KAW_REVIVE_CARDS` | 0x801FBA28 | 4 card ids |

## The `duel_base` pack

`dwx extract` writes it into `content/duel_base` by default (or `--out`); `dwx cook-pak content/duel_base -o
content/duel_base.pak` cooks it. Its manifest has id `duel_base` and layer `base`. A folder that holds another pack
(`pack.yaml` with another id) is refused even with `--force`, so one disc never overwrites the other's pack. The
bundled upscale recipes are not run for it.

| Asset | Schema | From |
|---|---|---|
| `duel/cards` | `duel_cards` | `CARD2.CDD`: what the rules read ([card duel](../modules/game/card_duel.md)) |
| `duel/decks` | `duel_decks` | `DECK2.DEK` |
| `duel/ai` | `duel_ai` | the computer's card lists of KAWSEG |
| `duel/art/large/NNN` (+ `_meta`) | `image` | the card art |
| `text/en/duel_cards` | `text` | `card_name`, `card_attack_0..2`, `card_text`, `deck_name`, `deck_owner`, each `.NNNN` by card or deck id |

### The table's look

A pack can add these; the disc has none of them and `dwx extract` does not write them. Everything is optional.

| Asset | Schema | Use |
|---|---|---|
| `duel/seats` | `duel_seats` | who sits at the table: for the player, for a rival and for the rivals with a preset deck of their own (`decks`, by `id`), the `theme`, the card `back`, the `portrait` and the `face`, a card id that stands in for a missing portrait. A deck leaves out what is the rival's |
| `duel/table/<theme>` | `image` | the table, 16:9 (1920x1080). A theme without a picture uses the rival's usual one |
| `duel/portrait/<name>`, `duel/face/NNN` | `image` | round portraits, and the faces of cards, on a transparent ground |
| `duel/art/full/NNN` | `image` | a card's illustration, 8:9 (640x720), shown before the disc's art |

The card backs are the engine's: `book`, `snowflake`, `flame`, `leaf`, `moon`, `gear`, `sun` and `infinity`.

The coverage report (`dwx/coverage.yaml`) lists, for `B.DRV`, the folders whose files are not extracted (the duel
screens, the small art, the opponents' pictures in `MATCH/` and `WIN/`) and the other drives as pending. The music and the movie are
not extracted: dwe uses its own.

With the disc at hand, `DWE_CARD_DISC=<image.cue> packages/tooling/dev.sh test --filter dwx` runs
`tests/DuelExtractorsTests.cpp`'s disc test: it extracts the disc and loads the pack with the card duel's loader
(301 cards: 191 creatures, 102 options, 8 evolves; 159 decks; 301 pictures).
