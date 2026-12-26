# Map layers

A pack's map can bring its finished picture in layers instead of one background: the ground at each time of day, what
the characters walk behind, the pieces that move, the lamps' light, and the planes behind and in front. A map without
a `layers.yaml` works as always, and a pack may have both kinds.

```
map/<pack>/<map>/data.yaml              the map, as always
map/<pack>/<map>/background_day.png     its reduced picture, 255 colors
map/<pack>/<map>/layers.yaml            the layers
map/<pack>/<map>/layers/<name>.webp     their pictures (.png is read too)
```

- `background_dusk.png` and `background_night.png` are not needed. The reduced picture is what an older game shows, and
  what the game falls back to, with a warning in the log, when the layers cannot be read.
- Names are lower case letters, digits and `_`, without folder or extension.
- Every place and length is in **background pixels**, 128 to a tile, from the map's top left corner.
- `dwx validate` reads the file, decodes its pictures and says which one is missing or does not fit.
- A layered map is a [finished picture](../modding/packs.md#finished-pictures): it is shown as drawn.

```yaml
hours:
  day: {picture: day}
  dusk: {relight: dusk, top: 1.00}
  night: {relight: night, top: 1.23}
cover: {picture: cover, near: 1500, far: 5200}
lights:
- {id: lamps, picture: lamps, strength: {day: 1, night: 1.32}, flicker: 0.05, speed: 0.7}
pieces:
- {picture: pieces, box: [120, 300, 64, 80], from: [0, 0], depth: 2210, move: swing, pivot: [152, 302], amount: 2.5}
- {picture: pieces, box: [400, 520, 90, 60], from: [64, 0], foot: [445, 578], move: sway, pivot: [445, 578], amount: 3}
far:
- {picture: sky, factor: 0.1, drift: [2, 0], repeat: true}
front:
- {picture: mist, factor: 1.2, opacity: {day: 0.6, night: 1}, breathe: 0.15}
points:
- {kind: fireflies, box: [100, 200, 500, 300], count: 24, hours: [night]}
```

## Hours

The day picture is one to four times the map's size; twice is what the game's own maps use. The ground is the finished
picture less what moves and what hangs in front of it. Each other hour is one of two:

- `relight` and `top`: a light picture of the same shape, up to the day's size. Half of it is enough for most maps; the day's
  own size keeps the edges of its shadows from showing on plain snow, sand or floors. For each channel of the stored values, from 0 to 1, `hour = clamp((day + 0.08) * top * light² - 0.08)`, the light spread with plain bilinear
  filtering and squared after. `top` goes from 1 to 6.
- `picture`: a whole picture as large as the day's, for the maps where the small one falls short. The pieces and planes
  that have no picture of that hour still need its light, so `relight` and `top` go beside it.

Without `hours`, the ground is the backgrounds the map is drawn with anyway: what lies over it (cover, pieces, planes,
water) is added to them.

A map with only `day` looks the same at every hour. With a whole `picture` for some hour, the hours fade into each other
as on any other map.

When every other hour is a `relight`, the light follows the clock little by little while the living maps are on: the
dusk's light rises in the hour before it starts and is whole an hour after, the night's too, and the dawn goes through
the dusk's, cool at first and golden at the end. Nights are a little lighter or darker with the moon, which has a cycle
of 16 days that starts full, and is seen on the open water nearest to the player. Shadows of clouds drift over the
ground by day, the way the first `far` plane that repeats and drifts goes, but not over see-through ground, nor under a
covered sky. The rules of the game go on turning at the hours they always did. The shadows that are painted do not turn.
Where a number may be given per hour (`strength`, `opacity`), an hour that is not named goes on as the one before it.

## Cover

What a character can walk behind, one picture for every hour, one to four times the map's size and lossless: alpha is
how much it covers, with soft edges if it wants them, and red is its view depth, 0 at `near` and 255 at `far`. The game
draws the ground's own pixels again over the character, so the picture has no colors of its own. The 32-pixel squares
that hold nothing are not drawn. Save it with the colors under the transparent pixels kept (`exact` in libwebp). It
never hides a piece, only characters: a piece's sheet has just what is seen of it.

A map with a cover no longer draws the sprites of its `objects`, which were cut from the old picture. `keeps: [4, 23]`
draws those all the same, by their place in `objects.instances`: a door that opens, a lift. They go on being hidden,
moved and turned by the game as before.

## Lights

What a group of lamps adds to the ground in linear light, `linear(with them) - linear(without them)`, stored as sRGB.
The hours' pictures have the lamps lit, `strength` times the picture at each hour; the game adds only the difference
when their level is not 1, so a lamp at rest is the finished picture itself. `flicker` is how far the level strays, from
0 to 1, and `speed` how many times a second. A map has four at most: lamps that never change apart go in one.
`on: false` leaves them out; with `trigger`, they are lit while that trigger of the story is set.

Where the light follows the clock, a group that is at least a tenth stronger at night than by day is put out at dawn and
lit in the evening, one lamp after another: the game finds the lamps in the picture, small bright spots, and gives each
its moment. Any other group burns the whole day, as a river of lava or a crystal does.

With `apart: true` the hours' pictures are without those lamps, and the game adds them whole, `strength` times: thin
glowing lines stay sharp over a small light picture, and a lamp that is off takes nothing away. Give a `strength` of 0 to
the hours it is off in. They burn, steady, with the map's life turned off too. `dwx validate` warns of one that can never
be lit.

### The light on the characters

On a renewed map everybody takes the light of the ground they stand on: the hour's picture there over the day's, with the
lamps as lit as they are shown, read in cells of 8 pixels. It is bluer and darker away from the lamps, warm near them
and there a little brighter than by day, and never so dark that a face is lost; by day nothing changes. Once the day is
over, what lay in the shade is taken as lit like most of the map. A pack has nothing to write for it. A map without layers
that has a finished picture for each hour works the same. In a battle they keep that light, a little
brighter in the dark, so that attacks read well.

## Pieces

`box` is where the piece is and `from` its top left corner in the sheet, whose pixels are the day picture's; without
`from` the sheet lies over the map. `depth` is its view depth; `foot`, the pixel where it touches the floor, works it
out from the camera. A piece with one picture gets the hour's light of the place where it rests. A map has 64 moving
pieces at most; the `still` ones do not count.

| `move` | What it does | `amount` | Needs |
|---|---|---|---|
| `still` | nothing | | |
| `swing` | turns to and fro round `pivot` | degrees | `pivot` |
| `sway` | bends from `pivot`, which stays | pixels at the tip | `pivot` |
| `spin` | turns round `pivot` for ever | | `pivot` |
| `bob` | goes up and down | pixels | |
| `drift` | goes and comes back | pixels, `[x, y]` | |
| `turn` | shows the frames of the sheet, side by side to the right | | `frames`, 2 to 64 |

`speed` is times a second and `phase`, from 0 to 1, where in the move it starts. A `turn` of many or wide frames can have
them in rows, with `columns`, how many go in one: some phones take no picture more than 4096 pixels wide.

Three keys make a piece react. With `trigger` it moves only while that trigger of the story is set, and slows down to a
stop when it is not: a valve in the map's `story.lua` sets the trigger, and the wheel turns and its lamps light up. With
`shy`, in pixels, a player that comes nearer than that sends it as far away and out of sight, and it is back a while after
they leave: fish, birds, crabs. With `object`, the place of a sprite in the map's `objects.instances`, the piece stands for
that sprite: it is shown only while the game would show it, and goes where a script moves it, with what it covers. A
building that comes with the city's growth, a chest that goes, a lift. `unless` is the other way round: the piece is shown
only while that sprite is not, as the ground a building leaves empty. A piece may have both, of two sprites. None changes
where one can walk.

`jets` are the water of a fountain, which has no picture: the game makes it, and it never repeats.

```yaml
jets:
- {from: [360, 287], top: 269, lands: [5, 2.5]}
- {from: [387, 270], top: 254, lip: [11, 6.5], falls_to: [387, 284], lands: [16, 9.5]}
```

`from` is the nozzle, `top` the row the water reaches and `lands` the radii of the ring where it comes down, across and
down. A jet comes down round its nozzle; one with a `lip`, the radii of a bowl's rim, opens over it and comes down on a
ring round `falls_to`. The rings and the splashes stay there. The water is drawn right in front of its piece, with the
light of the hour, and is seen when the piece is; its `trigger` turns it on and off. To have something in front of the
water, make it a second piece, nearer. A map has 16 at most, and none is seen with *Living maps* off.

With `lava: true` it is lava: heavy and slow, it comes in heaves, is bright by itself at any hour and gets darker as it
falls, and lights the ground where it lands.

A `turn` whose frames are the directions something can look, clockwise, may carry `faces`, a name: a weathercock, a
sign, a telescope. A [story patch](../modding/story.md#pieces-that-face-a-place) says how many degrees that name faces,
counted from the first frame, and the piece turns to it the short way in about a second and a half, goes a little too
far and comes back. It waits until it has been in view for a second, so that the player sees it turn. On another map
with the same name, or later on the same one, it turns from where it was last seen. While there is nothing to face it
goes round at its `speed`. It shows one direction at a time, never a mix of two, so it takes 32 frames to look smooth.

## Planes

`far` planes are behind the ground, from the farthest, and are seen where the day picture is transparent. `front` planes
go over the characters.

| Key | What it is | Left out |
|---|---|---|
| `factor` | How much it slides for a pixel of the ground: under 1 is farther, over 1 nearer | 1 |
| `scale` | Its pixels per background pixel | what lays it over the map when it has the map's shape, else the day picture's |
| `offset` | How far from the map's center it hangs, `[x, y]` | `[0, 0]` |
| `drift` | Pixels a second, `[x, y]` | `[0, 0]` |
| `repeat` | Whether it goes on sideways | `false` |
| `horizon` | The background row where a flat sheet of clouds meets the distance; the nearer a row is to it, the slower it drifts | the plane goes in one piece |
| `opacity` | From 0 to 1, one number or one per hour | 1 |
| `breathe` | How much of its opacity comes and goes | 0 |

A plane is in its place when the camera is at the map's middle, so it has to be larger than the map by
`(map - screen) * |1 - factor|`.

A ceiling of clouds, or a sea of them seen from above, is one flat sheet: its near part goes by faster than its far one.
With `horizon` each row has the full `drift` at the picture's row farthest from the horizon and none at the horizon,
which lies outside the picture. The picture is that sheet unrolled: a row at half the speed is stored twice as wide, from
the middle of the picture outwards. Such a plane repeats and drifts only sideways.

## Points

`fireflies`, `dust` and `leaves`, up to 200 in a `box`, at the `hours` listed or at every one.

## Water

`water` is the map's living water: waves, a light net on the bottom, rings and glints. Its lengths are units of half a
character (175 of the world's), its places are background pixels.

| Key | What it is | Left out |
|---|---|---|
| `shore` | The picture of the shore, lossless with exact colours | needed |
| `kind` | `sea`: waves that come in and break, drawn over `bed`; `lake`: small waves; `river`: carried by `flow`; `still` | needed |
| `level` | The surface's height over the floor | needed |
| `along` | The length of the shore where blue is full | needed |
| `bed` | The map without its water, one picture or one per hour | only a `sea` needs it |
| `flow` | Pixels a second, `[x, y]` | `[0, 0]` |
| `stands` | What stands in the water, `[x, y, radius]` | none |
| `calm` | Stretches of shore the waves do not reach, `[x0, y0, x1, y1]` | none |
| `glint` | Where the light of the sun or the moon lies, `[x, y]` | nowhere |
| `seed` | Another number, other waves | 1 |

In `shore`, red is how far the shore line is, `(units + 6) / 14`, more in the water; green is the climb on land, up to 6,
and the depth in the water, up to 3; blue is how far along the shore the pixel is, up to `along`; alpha is where the
water is seen. Everybody in a room sees the same waves: they come out of the seed and the shared clock.

## Flows

`flows` moves the water that is not flat: a fall that slides down, a whirl that turns. The hours' pictures keep
that water painted, still; with it, the game draws it again over them, moving. A map has 16 at most.

```yaml
flows:
  mask: flows
  falls:
  - {picture: fall_1, box: [236, 144, 70, 114], speed: 100}
  whirls:
  - {centre: [695, 494], radius: [80, 65], eye: [694, 508], speed: 0.07}
```

`mask` is a picture of the map's shape, lossless with exact colours: red is where the water is seen, with soft edges and
nothing where something stands in front of it, and green is how light a fall is there, 128 for as light as its picture. A
fall or a whirl with nothing in the mask is an error.

The picture of a fall is its water alone, unrolled so that its right edge goes on at its left one, because along it is
the way the water goes, down, and down the picture is across the fall, from left to right; `length` is how
many pixels of the fall it covers, the height of its `box` when left out, and `speed` is in pixels a second.

A whirl has no picture. The hours' pictures keep its water still and plain, without a painted spiral, and the game makes
the funnel, the foam and the glints from it, so they have its colours, its shadows and its lamps. `centre` is the middle
of the rim, `radius` its size across and down, and `eye` where the bottom of the funnel is seen. `speed` is in turns a
second at the rim, 0.25 at most, and a number under 0 turns it the other way; near the eye the water goes about three
times as fast.

A fall never repeats: the game cuts its picture into pieces taken from anywhere in it and lays two such layers over each
other, each at its own pace, with gusts that come when they like. Where it lands the game makes the rest from the shore
picture of `water`: foam that boils and drifts off, rings, drops and mist. So a fall has to end on that water, or leave
the map: one that lands on dry ground is an error, and the hours' pictures have to be without painted foam or rings there.

A fall or a whirl takes `object` and `unless` as a piece does, and shows only while they say so: a spring that starts to
run, a mill that turns again. It stays where it is painted. Pieces are drawn over it, so the hours' pictures keep the
water, and a piece with `unless` and the same number covers it with what is there without it.

They go with the same clock as the water, and stand still, as painted, when the map's life is turned off. A light
picture of an hour has to be smooth where the mask is, or the lines painted at that hour stay behind.

## Current

```yaml
current: {picture: current}
```

`current` carries the painting of the ground itself, slowly: lava, mud, anything thick with a crust on it. Its picture has
the map's shape, lossless with exact colours: red is how fast it goes to the right and green how fast it goes down, 128
for still and 4 more for each background pixel a second, and blue is where it is seen, with soft edges and nothing where
something stands in it. Let the speed fall to nothing at the banks, so that no rock goes along, and keep it under 10 pixels
a second. The parts of it that are hot get brighter and duller on their way.

It is not for water, which is `water` with a `flow`: that has waves, light and shores of its own. A map may have both, but
never in the same place. With the map's life turned off it stands still, as painted.

## Petals and leaves

```yaml
falling: 0
```

In spring petals fall and in autumn leaves, on every map of a climate area with seasons. `falling` is how much of them this
map takes, from 0 for none to 1, which it is when it is not there: a canyon or a factory has no trees for them to come
from. The colours of the season and the weather stay as they are.

Schema: `packages/content/schemas/map_layers.schema.json`. Reader: `parseMapLayers` and `loadMapLayers` in
`packages/engine/assets`.
