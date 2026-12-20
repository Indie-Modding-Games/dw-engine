# Editing menus

The menus and the HUD are RmlUi documents in the classic UI's pack, `ui_classic`
(`packages/ui_classic/packs/ui_classic/ui/`), the dw-ui-classic repository pinned as a submodule
(`git submodule update --init packages/ui_classic`; [where the UI lives](../architecture/ui.md#where-the-ui-lives)).
A change is committed there and the new pin here. They are edited as text and, in a development build, the game
reloads them by itself when they are saved. Architecture in
[ui.md](../architecture/ui.md).

## Where everything is

```
packages/ui_classic/packs/ui_classic/ui/
  common/base.rcss           the common structure, the same in all looks: display, size, navigation
  common/ui_skin_choice.lua  the "Interface style" row of the options
  skins/modern/skin.yaml     the modern look: which sheets it puts on each screen
  skins/modern/theme.rcss    its common style: font, buttons, button prompts
  skins/modern/<screen>/style.rcss
  skins/original/skin.yaml   the original look (the default one): extends the modern one, its sprite sheets
                             (images from the disc by asset id and palette) and document_classes
  skins/original/<screen>/style.rcss
  pause_menu/document.rml    the pause menu
  pause_menu/structure.rcss  its behavior in all looks: the lists wrap around
  pause_menu/main.lua        its entry points; tabs.lua, options.lua, chart/... hold the rest
  sleep_menu/                the sleep menu (sleep, or save and sleep)
  save_slots/, dialog/       the cover's slot list and the save dialog
  hud/document.rml           the HUD with the minimap
  hud/presenter.lua          what the HUD shows (from the game's data)
  hud/view.lua               how it draws it; bubble.lua, the partner's bubble
  ui_sounds.yaml             which sound each menu prompt plays (move, confirm, cancel): a bank from
                             sound/ and a sound from it (see apps/docs/architecture/audio.md)
```

The fonts (`ui/fonts/`, with `original_look.yaml`) and the UI API's Lua (`ui/api/`) stay in the `game` pack
(`packages/content/packs/game/ui/`).

Each document goes in its own folder because files are read by asset id, which is the path without the extension:
`menu.rml` and `menu.rcss` in the same folder would clash. A mod can replace any of these files with one with the same
id in its pack, or add a whole look with its `ui/skins/<id>/skin.yaml` (see
[Looks](../architecture/ui.md#skins)). A replaced document does not receive the entries the game adds later to its
own: a replaced pause menu has no "Sleep" (`#sleep`, which sends `sleep` and is grayed out with
`pause_menu.sleep_enabled`) until it adds it. A look that needs to mark elements of a shared document (for example,
that the HUD bars fill in little squares with the `pips` class) does not copy the document: it says so in
`document_classes` in its `skin.yaml`, by document and element id, and the game adds and removes those classes when
the look changes.

A look's sprite sheets name images of the base pack by their asset id (`texture/etcdat/system_w`), their palette and
their size in the original (`original_size`); if a remaster layer pack brings the same image larger (its `_meta.yaml`
says `scale`), the look uses it without changing anything and it looks sharper. This is how the original look's
arrive: `dwx extract` enlarges them ×4 with the included recipe `packages/content/enhance/ui_original.recipe.yaml`. A sheet
with `upscale: smooth` (the two of the cover) is drawn smoothed instead by the models' texture upscaler
(`render::upscaleRgba`, the alpha interpolated like a color, so the cut-out edge does not make steps), from the
original's pixels up to 2560 wide, when the player's texture filter is "upscaled"; with the other filters it is drawn
sharp like the rest. A sheet with `mirror_sides: [left, right]` draws its image wider, with those columns of each edge
mirrored: this way the cover continues in a window wider than it (`ui/common/title_picture.lua`).
A mod's look that wants its own enlarged images writes a recipe the same way (the images it draws, `scale` and the
`index_scale` mode) and passes it by hand through `dwx upscale <recipe> <packs> -o <folder>`, which writes a remaster
pack to mount alongside ([dwx page](../modules/apps/dwx.md#dwx-upscale-and-the-bundled-recipes)). Art from the
original is never distributed: each player gets it from their own disc. The measurements of the original look are in
[UI](../architecture/ui.md#the-original-skin).

Style goes in the look, not in the document: a document only
links `../common/base.rcss` and, if the screen has a behavior of its own that does not change with the look (for
example, that a list wraps around), its `structure.rcss`.

## RML and RCSS

RML is almost HTML and RCSS almost CSS; the reference is the [RmlUi documentation](https://mikke89.github.io/RmlUiDoc/).
What is specific to this project:

- Measurements, in `dp` (one dp is one pixel at 720 lines; the UI scales by itself with the window and the player's
  option).
- Paths are relative to the document (`href="../common/base.rcss"`) or to the root of the packs
  (`/ui/skins/modern/theme.rcss`). Images are requested without depending on the extension (`.png` finds the `.ktx2`
  of a remaster) and with `?palette=N` they use another palette of an indexed image.
- An element can be selected with the keyboard and the controller if it has `tab-index: auto; focus: auto; nav: auto;`
  (`button`s already have it in `base.rcss`). `nav-up: #id` and friends set where each direction goes, for example to
  wrap around in a list. The selected element's style is `:focus`; the mouse also moves the focus.
- `autofocus` marks the element that receives the focus when the document opens.
- The HUD must not block the mouse: its `body` has `pointer-events: none`.
- There are no default styles: a new element needs its `display` in `base.rcss`.

## Logic in Lua

A document loads its scripts with `<script src="logic.lua"></script>` (or inline). They run in a Lua environment of
the document's own, in the UI sandbox (no files, no `os`, no loading code). Event attributes are Lua and see `event`,
`element` and `document`:

```xml
<button id="quit" onclick="ui.send(commands.Quit)" text-key="pause_menu.quit"></button>
<button id="open-options" onclick="open_page(document, 'options')" text-key="pause_menu.options"></button>
```

A long screen splits its logic into files in its folder (`pause_menu/`, `battle/`, `partner_menu/`). Each file
defines one table named after the screen and the file (`pause_chart_layout` for `pause_menu/chart/layout.lua`), and
`.luacheckrc` declares it. The document lists them with `<script src>` before `main.lua`, which keeps the functions
the document and the game call by name (`on_show`, `on_action`, its markup's handlers). They all run in the
document's environment, so a file reaches another through its table. What two screens share goes in `common/`
(`common/battle/widgets.lua` for the battle and the versus HUD).

A document carries no written text: the `text-key` attribute sets the text of that key in the game's language, on
load and when the language changes. The keys are in `packages/content/packs/game/localization/<language>/` and each one has to
exist in English and in Spanish ([localization](../architecture/localization.md#adding-a-text)).

The document can define these functions, which the UI calls with the document as the first argument:

| Function | When |
|---|---|
| `on_show(document, args)` | When shown; `args` is the table `ui.show` passed (empty if nothing was passed) |
| `on_hide(document)` | When hidden |
| `on_action(document, action)` | For each navigation step while it is the top modal document: `up`, `down`, `left`, `right`, `confirm`, `cancel`, `menu`. If it returns `true`, the UI does not do the default |
| `on_setting(document, name)` | When the app changes a setting |
| `on_device(document)` | When the player changes device (for the button prompts) |
| `on_language(document)` | When the language changes: the `text-key`s are already in the new one; here what the script set with `t()` and the button prompts are rewritten |
| `on_tick(document, seconds)` | On every logic tick while it is visible |

Available API:

| Call | What it does |
|---|---|
| `ui.send(name, value)` | Sends a command to the app (see the command table in [ui.md](../architecture/ui.md)) |
| `ui.setting(name)` | The current value of a setting the app publishes, or `nil` |
| `t(key[, values])` | The text of a key in the game's language, with its placeholders filled in: `t("pause_menu.ui_scale.value", {percent = 150})` |
| `ui.languages()` | The languages the packs have (`{"en", "es"}`) |
| `ui.skins()`, `ui.skin_name_key(id)` | The ids of the looks the packs offer (`{"modern"}`) and the key of one's name, for `t()` |
| `ui.prompt(action)` | The name of that action's control on the current device (`"Enter"`, `"A"`, `"Cross"`), in the game's language; the texts are in `localization/<language>/prompt.yaml` |
| `ui.device()`, `ui.gamepad_family()` | `"keyboard_mouse"` or `"gamepad"`; `"xbox"`, `"playstation"`, `"nintendo"`, `"steam"` or `"generic"` |
| `ui.show(name[, modal[, args]])`, `ui.hide(name)`, `ui.is_visible(name)` | Shows or hides a loaded document; with `modal` true the document receives navigation (like the menu the game opens). `args`, a table of booleans, numbers and named texts, reaches its `on_show` ([UI API](../modding/ui-api.md)) |
| `ui.cue(name)` | Plays `box_open` or `box_close` (the original look's boxes) or `confirm` (a press that does not go through navigation, like the extra key), from `ui_sounds.yaml` |
| `document_name` | The name of the document itself |
| `element:get(id)` | A descendant element, or `nil` |
| `element:set_text(text)`, `element:text()` | Changes the text (always as text, never as RML) or reads the content |
| `element:set_class(class, yes)`, `element:has_class(class)` | Classes |
| `element:attribute(name)`, `element:set_attribute(name, value)` | Attributes (`set_attribute` does not accept the event ones, `on...`) |
| `element:set_property(name, value)`, `element:remove_property(name)` | A style property, like `display`; removing it brings back the stylesheet's |
| `element:focus()`, `element:has_focus()`, `element:click()` | Focus and click |
| `element:scroll_to_top()` | Takes a scrolling list to its start (a list that fills again) |
| `element:rect()` | Left, top, width and height of the element in dp from the window's corner |
| `element.id`, `element:valid()` | Its id; whether it still exists |
| `event.type`, `event:stop()` | In an event attribute: its type; stop propagation |
| `event.wheel` | In `onmousescroll`: how much the wheel turned, positive downward (0 in other events) |

The original look's boxes are opened and closed with the original's gray outline with `ui/common/original_box.lua`
(`original_box.open`, `close`, `tick`, `cancel`, `busy`): the document links the script, puts
`<div id="box-outline" class="box-outline hidden"></div>` under the `body` and calls `tick` from `on_tick` and
`cancel` from `on_hide`. Outside the original look everything finishes at once. The three-line border is the
`original-box(3dp)` decorator, or the `.original-box` class of `skins/original/theme.rcss`. If the box adds a fill of
its own (`vertical-gradient`), it goes at the end of the decorator list: RmlUi paints the first one on top, like CSS
with backgrounds, and a fill placed in front covers the border.

A menu does not change settings by itself: it sends the command and shows what the app publishes in `on_setting`.
This way its labels always tell the truth (for example, if full screen could not be turned on).

## Styling a new screen for every skin

A screen is a document, `ui/<screen>/document.rml`, and it is the same in every skin; its look comes from each
skin's sheet for it. A screen that only has the sheets under `ui/<screen>/` (or only the modern skin's) looks the same
in every skin, so under the original or the pixel skin it shows a panel that does not belong there. To keep that from
happening, a new screen gets a sheet in every skin:

1. In each skin, `ui/skins/<skin>/<screen>/style.rcss`, listed in that skin's `skin.yaml`:
   `screens: {<screen>: {styles: [<screen>/style]}}`. Copy the measures, colors and frames of a similar screen of
   that skin (the original's sheets cite the original game's source for each value).
2. Run `python3 checks/skin_coverage.py` in the dw-ui-classic checkout (`packages/ui_classic`; under a second).

**The check** (dw-ui-classic's `checks/skin_coverage.py`, part of that repository's CI) walks the
files, without a build. For every screen document and every skin of the `ui_classic` pack it asks for a sheet: in the skin's
own `skin.yaml` (`screens.<screen>.styles`, or a replacement `document`), or in a skin of its `extends:` chain. The
skins named in `base_skins` (the modern one) do not count for the skins that extend them: their sheets are the layer
every look builds on, as `ui/<screen>/structure.rcss` is. So the pixel skin may take a screen's sheet from the original
skin, which it extends, but neither takes it from the modern one. A failure names the screen, the skins without a
sheet and the path to add.

**The inherit list** (`checks/skin_coverage.yaml`) holds the pairs where keeping the generic look is
right, each with `screen`, `skin` and `reason` (the development assets notice looks the same in every skin on
purpose). It is not a place for debt: the screens that had no sheet of their own when the check arrived are all styled
now, so a new screen gets its sheets instead of an entry (the check warns about entries that are styled now).

A modern sheet for a screen the other skins already style goes under them too, since every skin extends the modern
one: scope its rules to `#<root>:not(.skin-original)` and mark that root `skin-original` in the `document_classes` of
the original and devvago skins (the pixel skin takes the original's), as the money box and the pause box do.

**The skin sheet** (`packages/tooling/skin_sheet.py`) shows a screen in every skin at once, to compare the new sheets
with each other and with the skin's other screens. It runs the game itself, once per skin, headless on an Xvfb display
of its own, with an autotest route ([route format](vertical-slice.md#route-format)), `--ui-skin <skin>` and throwaway
settings, saves and captures (it never reads nor writes your `settings.yaml`), and joins the captures side by side with
each skin's name under its column:

```sh
PRESET=ci packages/tooling/dev.sh build --filter game --part code
python3 packages/tooling/skin_sheet.py pause_menu --content <extracted content> --out pause_menu.png
python3 packages/tooling/skin_sheet.py my_screen --state open_my_screen.yaml --skins original,pixel --out my_screen.png
```

A screen opens in the field of a new game unless something else is said. `--state` says how to reach it: a preset
(`hud`, `pause_menu`, `partner_menu`, `battle`, `main_menu`, `save_slots`; a screen with a preset of its name needs no
`--state`) or a route file whose top-level keys (`main_menu`, `load_save`, `new_game`...) and `steps` (`menu_select`,
`script: give_item("meat 3")`, `tap`...) go before the capture. The tool then waits for the document to show, checks
that the skin is set and takes the capture. `--size` sets the window (1280x720), `--column` the width of each column
in the sheet (640), `--keep <folder>` keeps each run's route, log and capture, and `PRESET` or `--game` pick the build.
What follows `--` goes to every run of the game as is: `-- --start room13 --story-stage stage_3 --mods <pack>` opens
a screen that needs a place, a story stage or a pack.
It needs Xvfb and Pillow, and the content extracted with dwx (`--content` or `DWE_CONTENT`), since the original,
pixel and devvago skins draw with its images.

### The skin look check

The coverage check asks for a sheet per skin; the skin look check (`checks/skin_look.py`, also part of
dw-ui-classic's CI) asks whether that sheet really gives each element its look. For every element of every screen document
and every skin but the base ones, it takes the rules of the generic layer (the document's own sheets, `ui/common/` and
`ui/<screen>/structure.rcss`, and the base skins' sheets) that set a colour, a fill (background, decorator, shadow), a
frame (borders, radius) or a font on the element, and fails on each one the skin's own sheets (its theme and screen
sheets and those of the skins it extends) do not override with a rule as specific or more. A failure names the sheet,
the selector, the skins and a few of the elements it reaches.

The model is approximate on purpose and reads the files only (a few seconds, no build):

- a rule applies when its last compound names the element's tag, id or one of its classes (a skin's
  `document_classes` included); ancestors and siblings are matched as written;
- a class the document never has but some UI Lua could set (any string literal of the screens' Lua, a prefix joined
  to a value, the engine's `glyph-`, `family-` and `face-` classes) is a state, like `:focus`: the rule may apply, and
  only a skin rule needing no other state covers it;
- elements a stateless `display: none` hides are left out with their children; transparent fills and frames do not
  count;
- the base skins (`base_skins` in `skin_coverage.yaml`, the modern one) are not checked: their sheets and the
  structure sheets are the layer the other looks build on.

**The list** (`checks/skin_look.yaml`) holds the rules whose generic look is right under some skins, each
with `sheet` (under `ui/`), `selector` (`"*"` for every rule of the sheet), `skins` and `reason`: a picture that is the
same in every skin (an icon, a key glyph, the map), a box measured from the original game. Entries whose reason is
`baseline` are debt from before the check: restyle them in the skin and remove the entry. The check warns about
entries that reach nothing unstyled now. `python3 checks/skin_look.py --all` prints the listed findings
too, to work through the debt.

## Testing

- `packages/tooling/dev.sh run -- --ui-demo --content <extracted content>` opens the UI demo with the minimap of a map
  (`--map <id>`) and a player who walks around; the `menu` action (Tab, north button) opens the menu. Editing and
  saving a `.rml`, `.rcss` or `.lua` in `packages/ui_classic/packs/ui_classic/ui/` reloads it at once.
- RML, RCSS and Lua errors appear in the log with the file and line.
- `dwe_ui_tests` walks through the pause menu with keyboard, controller and mouse; if the ids of its elements are
  changed, its tests have to be updated.
