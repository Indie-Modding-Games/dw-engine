# weather

Field weather (`dwe::game::weather`, `game` layer): clear (sunny by day), cloudy, light and heavy rain, light and heavy
snow, fog, storm and wind, the fronts that travel between areas, the odds for each part of the day, and the seasons.
**Engine improvement**: the original has no weather or seasons. They are two options ("Weather" and "Seasons"), on by
default, and on their own they never change a rule: stats, encounters, food, evolution, prices, events, timing and
collisions are the same with or without them. The rules that do read the weather sit behind a third option, "Weather
effects" (see [Weather effects](#weather-effects)).

The module draws nothing: it depends on `core` and `assets`. It decides which weather applies; the game (`apps/game`)
draws it and plays its sound, and the session stores its seed.

## Rules per area

The rules are pack data: `field/weather.yaml` (schema `field_weather.schema.json`, key `field_weather` of
`pack.yaml`), which `loadClimateRules` reads.

- `period_hours` (3): every this many game hours the area rolls again.
- `keep_chance` (0.45): chance of keeping the weather of the previous period; otherwise a new one is drawn by weight.
- `fade_seconds` (8): real seconds a change takes to fade in.
- `no_weather`: maps without weather (patterns ending in `*`; a pack's maps go with their prefix, `pack:map01`). In addition, no map with a fixed time (interiors, caves,
  buildings, the tournament arena) has weather, whether or not an area lists it.
- A map can also name its area in its own `data/maps.yaml` entry (`climate: <area id>`), over the lists here: a pack
  gives weather to its maps without replacing this file. A name no area has is a warning and leaves the map without
  weather.
- `areas`: areas with their maps and weights (`clear`, `cloudy`, `light_rain`, `heavy_rain`, `light_snow`, `heavy_snow`,
  `fog`, `storm`, `wind`; a missing one never comes up), their neighbors (`neighbours`, see Fronts) and what their wind
  carries (`wind`: `leaves`, the default, or `dust` in the dry areas). All the maps of an area share weather, so it does
  not change when moving from one map to another of the same area. The first area that matches wins.

| Area | Maps | Weights (clear / cloudy / rain / heavy rain / snow / heavy snow / fog / storm / wind) |
|---|---|---|
| Native Forest | `mayo*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Tropical Jungle | `trop*` | 3 / 2 / 3 / 2 / - / - / 1 / 2 / 1 |
| Mt. Panorama | `miha*` | 4 / 4 / 2 / 1 / - / - / 2 / 1 / 2 |
| Overdell | `dgha*` | 1 / 5 / 3 / 1 / - / - / 2 / 1 / 1 |
| Great Canyon | `gcan*` (not `gcan11`) | 7 / 3 / 1 / - / - / - / - / 1 / 3 (dust) |
| Gear Savanna | `gias*` | 6 / 3 / 1 / 1 / - / - / - / 1 / 2 (dust) |
| Ancient Glacier Region | `koda01`-`koda03` | 2 / 3 / - / - / 4 / 2 / 1 / - / 2 |
| Ancient Regions | rest of `koda*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Freezeland | `frzl*` | 2 / 2 / - / - / 4 / 3 / 1 / - / 2 |
| Beetle Land | `betl*` | 4 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Misty Trees | `mist*` | 1 / 4 / 3 / 1 / - / - / 3 / 1 / - |
| Geko Swamp | `stic*` | 2 / 3 / 3 / 2 / - / - / 3 / 2 / - |
| Volume Villa | `gkyo*` | 4 / 3 / 2 / - / - / - / 1 / - / 1 |
| Toy Town | `omoc*` | 5 / 3 / 1 / - / - / - / - / - / 1 |
| Factorial Town | `fact*`, `gomi*` | 3 / 4 / 2 / - / - / - / 2 / - / 1 (dust) |
| File City | `twna*`, `twnb*`, `trai*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |

Cold areas have no storms (their rain is snow) and dry areas have no fog.

No weather: `tunn*`, `room*`, `tend*`, `topn*`, `mgen*`, `yaka*`, `chka*`, `saib*`, `icsa*`, `leom*`, `ogre*`,
`gcan11` and the fixed-time maps.

## Seasons

Spring, summer, autumn and winter take turns every `seasons.days` game days (3) from year 0, day 0, starting with
spring (`seasonOfDay`, `seasonOfHour`): the same hour counter the weather uses. With 3 days, a new partner (about 15
days of life, `rules/original/life.yaml`) sees all four and spring comes back; one game day is about 24 real minutes, so
a season lasts more than an hour of game time. The cycle (12 days) does not follow the calendar year (30 days): it is
looks only.

Each season in the `seasons` block of `field/weather.yaml` has:

- `odds`: multiplies the weight of each weather of the area. `rain_to_snow`: the part of the rain that falls as snow
  (light as light, heavy as heavy) in the areas with `snow_from_rain` (yes by default). `seasonalWeights` gives the
  weights in hundredths.
- `grade`: the color of the scenery. The foliage greens (about 60 to 170 degrees of hue, with some color) turn toward
  `foliage_hue` in `foliage`; then `saturation`, `gain` per channel and `lift` (paler).
- `petals`, `leaves`: falling petals or leaves, from 0 to 1.

| Season | Weather (multiplies) | Color | Particles |
|---|---|---|---|
| Spring | rain ×1.5, heavy rain ×1.2, snow ×0.4, wind ×1.3, fog ×1.2 | greens toward 105° (fresh) 0.25, saturation 1.18, a bit greener | petals |
| Summer | clear ×1.8, cloudy ×0.8, rain ×0.6, storm ×1.6, fog ×0.5 | saturation 1.15, warm gain (1.1 / 1.05 / 0.9), a bit brighter | — |
| Autumn | cloudy ×1.3, rain ×1.5, heavy rain ×1.3, fog ×1.5, wind ×1.4 | greens toward 25° (orange, a bit darker) 0.42, gain (1.06 / 0.97 / 0.86) | leaves |
| Winter | snow ×1.6, cloudy ×1.3, storm ×0.3; 75% of the rain as snow | saturation 0.6, cool gain (0.94 / 0.99 / 1.08), paler (0.07) | — |

Areas with their own climate keep their identity: `season_strength` brings the season closer to "no change" (the
factors, the color and the particles) and `snow_from_rain: false` prevents snow.

| Area | `season_strength` | `snow_from_rain` |
|---|---|---|
| Tropical Jungle | 0.5 | no |
| Great Canyon | 0.4 | no |
| Gear Savanna | 0.7 | no |
| Ancient Glacier Region, Freezeland | 0.4 | (no rain) |
| Rest | 1 | yes |

With seasons, `weatherAt(..., seasonal = true)` draws the weather with the weights of the season of the period being
rolled (a weather drawn at the end of a season can carry on into the first hours of the next one). With seasons off (or
without a `seasons` block), exactly the usual weather comes up: same rolls, same weights.

The look is `SeasonLook` (color, petals and leaves); `SeasonBlend` fades it like the weather (`fade_seconds`) when the
season changes at midnight, and it changes at once when entering another area, a map with no weather (neutral) or when
the option is changed. A season is only visible on maps with weather: interiors, caves and fixed-time maps do not
change.

## Parts of the day

The `day_parts` block of `field/weather.yaml` gives odds per part of the day: dawn (`dawn`), day (`day`), dusk
(`dusk`) and night (`night`). Each has `from`, the hour of the day (0 to 23) at which it starts (it lasts until the
next one; night goes on until dawn), and `odds`, which multiplies the weight of each weather like the seasons' do. They
stack: with seasons, the weight is the area's times the season's factor (brought closer to 1 by `season_strength`)
times the part of the day's. The parts of the day do not depend on the "Seasons" option or on `season_strength`.

The game clock only has day (from 6), dusk (16) and night (20), and dawn does not exist; that is why the hours are data
of these rules. The pack's follow the clock for dusk and night and put dawn from 5 to 8.

| Part | From | Weather (multiplies) |
|---|---|---|
| Dawn | 5 | fog ×3, cloudy ×1.3, clear ×0.8, wind ×0.7, storm ×0.4 |
| Day | 8 | wind ×1.3, clear ×1.2, storm ×1.2, fog ×0.4 |
| Dusk | 16 | storm ×1.8, heavy rain ×1.4, wind ×1.2, cloudy ×1.1 |
| Night | 20 | fog ×1.5, clear ×1.1, heavy rain ×0.8, storm ×0.8, wind ×0.8 |

So there is more fog at dawn (and some at night) and more storms at dusk.

As with the seasons, what counts is the part of the day at which the period that rolls the weather starts
(`dayPartOfHour`), so a weather drawn at the end of dusk can carry on into the night. `oddsWeights(rules, area, season,
part)` gives the weights with both factors, in hundredths; without a `day_parts` block the weather comes up exactly as
before.

## Fronts

A weather that an area draws anew (a period that does not carry on the previous one) can travel to the neighboring
areas, like a front. Only the weather effects read it, as part of the weather. The data is the `fronts` block of
`field/weather.yaml` and the `neighbours` list of each area:

- `chance` (0.2): chance that a new weather travels. With 0.2 the weather of an area changes about 5.6 times a day
  instead of 3.4 without fronts; with 0.5 it would be more than 7.
- `delay_hours` (2): game hours it takes to reach the next area; two areas away, double.
- `reach` (2): how many areas away it reaches.
- `kinds`: the weathers that travel (cloudy, rains, snowfalls, storm and wind; fog is local); all of them if missing.
- `neighbours`: the neighboring areas. Listing one side is enough: they count both ways.

It reaches an area `distance × delay_hours` hours after the start of the period in which it came up, and stays there
`period_hours` hours; while it is there, it is the area's weather. It only reaches an area that can have that weather at
that hour (weight greater than 0 with the season and the part of the day), so a snow front never enters the jungle or
the canyon. The origin area's own weather travels, never one that arrived from another. If there are several, the last
to arrive wins, then the closest, then the first area in the list.

The neighbors come from the exits between maps of different areas (the on-foot ones and the story passages, like the
one from the Native Forest to Beetle Land); the city's teleports do not count. They are written in the YAML and are not
read from the maps on load, because this way a pack can change them without touching the maps.

| Area | Neighbors |
|---|---|
| File City | Native Forest |
| Native Forest | File City, Mt. Panorama, Tropical Jungle, Beetle Land |
| Tropical Jungle | Native Forest, Great Canyon, Overdell, Ancient Regions |
| Mt. Panorama | Native Forest, Gear Savanna |
| Overdell | Tropical Jungle, Great Canyon |
| Great Canyon | Tropical Jungle, Overdell, Freezeland |
| Gear Savanna | Mt. Panorama, Factorial Town, Geko Swamp |
| Ancient Regions | Tropical Jungle, Ancient Glacier Region |
| Freezeland | Great Canyon, Misty Trees |
| Beetle Land | Native Forest, Factorial Town |
| Misty Trees | Geko Swamp, Freezeland, Toy Town |
| Geko Swamp | Gear Savanna, Misty Trees, Volume Villa |
| Factorial Town | Gear Savanna, Beetle Land |
| Ancient Glacier Region | Ancient Regions |
| Volume Villa | Geko Swamp |
| Toy Town | Misty Trees |

`frontAt` gives the front over an area at a given hour (weather, origin area, arrival hour, distance) and
`weatherAtHour` the weather that is seen: the front's or, with no front, the period's own (`weatherAt`). `areaSteps`
gives the distance between two areas through their neighbors.

## Determinism

`weatherAt(rules, area, seed, period)` is a pure function: the weather comes from a hash (splitmix64) of the weather
seed, the area and the period (`periodOf(rules, gameHour)`, hours since the start of the clock). Fronts are too
(`weatherAtHour(rules, area, seed, gameHour)`, which is what the field uses): one more roll per period and area, so
loading a game or crossing into another area does not change the weather. It never draws the game's random numbers, so
the order of rolls that the oracle compares is the same with or without weather.

The seed is the `WeatherSeed` session system (`packages/session`, `weather` section of the save, `{seed}`). In a new
game it comes from the session seed (`weatherSeedOf`); a game saved before weather existed has no such section and takes
the same derived seed, which is saved on the next save.

## Transitions

`WeatherLook` is the look of the weather: cloud cover, rain, snow, sun, fog (`fog`), lightning (`storm`) and wind
(`wind`), each from 0 to 1. The storm is full clouds and rain, lightning and some wind (0.55); wind alone, few clouds
and full wind; fog, some cloud and full fog. `WeatherBlend` moves it toward that of the weather that applies at
`1 / fade_seconds` per second. It changes at once (no fade) when entering another area or a map with no weather, when
the option is changed and with `--weather`.

## Drawing (`apps/game`)

- `FieldWeather` (`field/weather/FieldWeather.cpp`) picks the area when each map loads, advances the fade every frame (the
  animation stops with pause, not in a battle: `sceneryMoves`) and passes the quads to `WeatherDrawer`.
- `weatherQuads` (`weather_particles.cpp`) generates the quads statelessly, by hash of the particle number and its
  cycle: a dark gray veil for cloudy and rain, shadows of passing clouds (a repeating noise texture), sun heat by day,
  slanted drops with splashes on the ground, flakes that fall with drift. Sizes and speeds are in pixels of the
  original, so they look the same at any scale; the density follows the width. At night rain and snow are fainter, and
  the sun and the cloud shadows go away.
- Fog: a layer of haze (the shader's `Fog` shape) over the background rectangle, thicker at the top (the far distance in
  the field's fixed cameras) than at the bottom, with wisps that move slowly (the same noise texture, larger and with
  some parallax). Its color is light by day and dark blue by night. It also dulls and brightens the scenery: the map
  color (`MapGrade`) loses 35% of saturation and rises a little (`lift`), on top of the season's; the prerendered
  background still shows through underneath, only paler.
- Storm: heavy rain slanted by its wind and lightning: `lightningStrike` decides by hash of each 6 s stretch whether
  one strikes (7 out of 10), when and how strongly; `lightningFlash` gives a half-second double flicker that brightens
  the whole map, background and characters (a bluish additive quad).
- Wind: yellowish, brown, light green and orange leaves (26 per original width) or specks of dust (70) that cross from
  left to right with some sway, faint streaks of air, and in the dust areas a sandy veil. It slants the rain (up to 0.85
  pixels to the right per pixel it falls) and pushes the snow and the season's petals and leaves sideways.
- `seasonQuads` (`weather_particles.cpp`) generates the petals (pinkish ovals) and the leaves (pointed, with a vein;
  orange, red, yellow and brown) that fall slowly with the wind, spin and flip. Few (18 petals or 14 leaves per
  original width), 40% under heavy rain or snow, fainter at night.
- The season's color is applied by `render::MapColors::setGrade` (`MapGrade`, shader `map.slang`) to the background,
  the depth layers and the ground objects, never to the models or the bands; the `lift` is softer at night. A neutral
  color draws the colors as they are.
- `WeatherDrawer` (`weather_drawer.cpp`, shader `weather.slang`) draws in the scene pass, without depth, clipped to the
  map's background rectangle (never over the bands), after the translucent models and before the fog, the flashes, the
  story fades and the UI.
- It is not drawn with the map hidden, in story camera scenes or with the scenery hidden.
- Where the map draws its own mist (Misty Trees, `overworld.c: renderMist`, `field_mist.cpp`), the weather's fog adds
  nothing: no haze and no duller, paler scenery (`FieldWeather::weather` leaves its `fog` at 0). The original's mist is
  already as thick as the area gets, and with both on the field and its battles were hard to read. The rest of a foggy
  weather (its clouds) still shows.

## Sound

`WeatherAmbience` (`weather_ambience.cpp`) plays a rain loop, gusts of wind with the snow and with the wind, with its
own hash counter, and the storm's thunder. There are no recordings of rain, wind or thunder in the extracted banks; it
the game pack ships its own (see Presentation) and, when they are missing, uses stand-ins that are read at run time: rain `sound/esall/008/sample_004` (a continuous
hiss, looped with a 0.25 s crossfade), wind `sound/esall/011/sample_004`, every 3 to 8 s (up to half that with strong
wind), and thunder `sound/esall/005/sample_006`, a long, low rumble, a bit slower. Each thunder comes from the same
lightning that is seen (`lightningStrike`), 0.4 to 3.5 s later: the close ones sooner, louder and less deep. It follows
the weather animation seconds (`FieldWeather::weatherSeconds`), so it stops with pause and a jump (another map, a load)
does not release old thunder. The rain loop keeps playing while its volume follows the rain (`audio::Audio::setGain`). A pack can replace those clips with others.

## Interface for lighting

`FieldWeather::weather()` returns this frame's faded `WeatherLook` (read only): `cloudCover`, `rain`, `snow`, `sunshine`,
`fog`, `storm`, `wind`, `intensity()`. A light pass can use it to lower the sun or turn off the shadows under clouds
without knowing the module or its rules. `FieldWeather::weatherArea()` gives the area (`nullptr` with no weather).

## Weather effects

**Engine improvement**, option "Weather effects" (`weather_effects` in `settings.yaml` under `rules`, on by default; the
original preset turns it off). Off, the game plays exactly as without weather: no rule asks for it. It does not depend
on the "Weather" option, which only draws it: with the drawing off the rules still follow the same weather.

The session's `WorldWeather` (`packages/session`) answers which weather the rules see. It rolls the same pure function
the field draws (`weatherAtHour` from the playthrough's seed, the map's area and the game hour, with the seasons when
the field has them), so the rules and the sky always agree. `kindOn(session, map)` and `kindHere(session)` answer
`None` with the option off or on a map without weather; `--weather <kind>` forces the rules' weather too. A co-op guest
rolls with its own seed.

The tuning is ruleset data, section `weather_effects` (schema `ruleset_weather_effects.schema.json`, pack key
`ruleset_weather_effects`, base file `rules/original/weather_effects.yaml`). A ruleset without the section has no
effects. Every block is optional.

### Battle

`battle` gives, per weather, a percentage that technique damage of each specialty gains (positive) or loses
(negative), from -100 to 200. Specialties are the base ones (`fire`, `battle`, `air`, `earth`, `ice`, `mech`, `filth`)
and those a ruleset adds (`affinity.added`); an unknown one fails when the ruleset loads. It applies to field battles
only (not tournaments, timed fights or duels), on the same moves as species traits (not finishers or Counter), and adds
up with them. The base table:

| Weather | Favours | Hinders |
| --- | --- | --- |
| clear | fire +10 | ice -10 |
| light rain | ice +5 | fire -10 |
| heavy rain | ice +10 | fire -20 |
| light snow | ice +10 | fire -10 |
| heavy snow | ice +20 | fire -20 |
| fog | filth +10 | air -10 |
| storm | air +20 | mech -10, fire -20 |
| wind | air +15 | earth -10 |

The battle HUD shows the weather's icon with the favoured specialties under a green arrow and the hindered ones under a
red one (UI API `weather.battle()`, settings `battle.weather.*`), a variant per skin; with no weather it shows nothing.
The nine icons per skin live in `ui/skins/<skin>/assets/weather/` (classes `.weather-icon.<kind>` in each `theme.rcss`,
drawn by `packages/tooling/art/make_weather_icons.py`); their names are `weather.kind.<kind>`.

### Spawns

`spawns` gives, per weather, who it brings: `chance` (0 to 100) and `species` (species id to weight). Each plain wild
enemy of a map with that weather (the slots the randomizer section lists as `enemies`; bosses, recruits, story fights
and every other character keep theirs) has `chance` in 100 of being one of the listed species instead, picked by
weight among those of its own stage with a model, so a rookie stays a rookie and its stats, place and script stay
the map's. It takes that species' techniques (`game::randomizer::equipMoves`). A species listed only under some
weathers is only met in them. The roll hashes the weather seed, the map, the game hour and the slot
(`weatherRoll`), so a map keeps the same enemies while the hour lasts and on every reload; it runs when the map
loads, after the randomizer (`WorldWeather::swapWildEnemies`, from `RulesetSpecies`' map NPC hook). The base rows are
rare on purpose (5 to 12 in 100): cold weathers bring ice species, rain water ones, storm and wind flyers, fog
ghosts.

### Favourite weather

`mood` gives each species a weather it likes and one it dislikes. `specialties` names them per first specialty (base or
added) and the optional `species` block per species id, which wins. While the option is on and the partner is outdoors
(a map with weather), every `every_minutes` game minutes its happiness moves by `liked` under the weather it likes and
by `disliked` under the one it dislikes; any other weather, indoors or with the option off, it does not move. The base
rows go by specialty (fire likes clear and dislikes heavy rain, ice likes heavy snow and dislikes clear...) and a few
water and electric species have their own; the step is 1 point every 2 game hours, slow on purpose.

The session's `WeatherCare` (`packages/session/src/WeatherCare.hpp`) runs it on the clock's ticks
(`partnerLikes`, `feelFor`) through `PartnerMood::feel`, so a partner the care rules leave alone does not change. The
partner menu's status page shows both as weather icons with a rising and a falling mark (UI settings
`partner.weather.likes` and `partner.weather.dislikes`, the kind names; empty with the option off): right of the tabs in
the original and pixel skins, left of the lives in the modern one and under the hearts, with their names, in devvago.

### Long bad weather

`exposure` gives `after_minutes`, `every_minutes` and, per weather, `tiredness` and `sickness` (chances in 100). Once
the partner has spent `after_minutes` game minutes in a row outdoors under listed weathers, every `every_minutes` more
it gains the row's tiredness and rolls for sickness; indoors (a map without weather), under an unlisted weather or
under its own favourite weather the count starts over, so a roof always stops it. The base rows start after three
game hours: light rain and light snow tire 1 point an hour, heavy rain 2 (1 in 100 to fall sick), heavy snow 2 (2 in
100) and storm 3 (2 in 100). A sickness from it is the usual one (`PartnerHealth::catchSickness`: the care rules'
happiness loss on falling sick, the same cures); a care-free partner is spared. The rolls hash the weather seed, the
weather, the game hour and the step (`weatherRoll`), so they never touch the game's random numbers. The count lives in
`WeatherCare` (`exposeFor`) and starts at zero on each load.

### Fishing

`fishing` gives, per weather, the percent (-100 to 200) the fish's bite chances gain or lose while the player fishes
outdoors under it; any other weather, indoors or with the option off, they are the original's. The base rows: cloudy
and fog +10, light rain +20, heavy rain +30, light snow -10, heavy snow -20, wind -15, storm -40. The rod takes the
percent when it comes out (`WeatherFishing`, `FishingBoosts::biteBonus`); the details are in
[fishing](fishing.md).

### Harvest

`harvest` changes what the farm scripts give: when a script of `scripts` gives an item of `items` (by id), the amount
grows by `wet`'s `percent` if the player's map had at least `wet`'s `rainy_hours` hours under a weather of `rain` in the
last `look_back_hours` game hours, and shrinks by `dry`'s `percent` if it had at most `dry`'s `rainy_hours`; rounded and
never under 1. The base block covers the meat farm (scripts 164 and 207; meat, giant meat and sirloin) over 48 hours,
with light rain, heavy rain and storms as rain: 22 rainy hours or more give 40% more, 6 or fewer 30% less (the farm's
town is rainy: about one day in five is wet and one in six dry). With the option off, on a map without weather or
before the game has lived the whole look-back, the scripts give the original's amounts. `give_item` asks
`harvestUnderWeather` (`packages/session/src/WeatherCrops.hpp`) with the script of the running section.

## Option and debugging

| What | Where | Notes |
|---|---|---|
| "Weather" option | Title and pause menu options; `weather` setting of `settings.yaml` | Improvement, on by default; applies at once |
| `--weather <weather>` | Command line | Forces a weather (`clear`, `sunny`, `cloudy`, `rain`, `heavy_rain`, `snow`, `heavy_snow`, `fog`, `storm`/`thunderstorm`, `wind`, `none`, or a pack's custom weather's id) on maps with weather |
| "Seasons" option | Title and pause menu options, below "Weather"; `seasons` setting of `settings.yaml` | Improvement, on by default; applies at once; off = as without seasons |
| Season name | Pause menu: after the day in the modern skin, on a plate above the menu box in the original, pixel and devvago skins (UI setting `season`) | Empty (and the plate hidden) with the option off |
| `--season <season>` | Command line | Forces the look and name of a season (`spring`, `summer`, `autumn`/`fall`, `winter`; the weather follows the calendar); `none` turns them off like the option |

## Tests

- `dwe_weather_tests`: the pack's areas and maps without weather, snow only in cold areas, pure function and periods,
  fade, names, bad rules. Seasons: season by day (3 days, spring first, negative days), snow in winter and more sun in
  summer in the forest, the areas with their own climate (Freezeland keeps snowing, the jungle and the canyon never
  snow), off = same weather in each period as without seasons, look fade, bad seasons.
- `dwe_weather_tests` (`day_parts_tests.cpp`): part of the day by hour (negative hours and following days), the factors
  multiply the weights and stack with the season, a part with no rain never draws it, without the block it is as
  before, bad parts.
- `dwe_weather_tests` (`fronts_tests.cpp`): the pack's neighbors go both ways and join all the areas; a front reaches the
  neighboring area after `delay_hours` hours and stays one period; two areas away it takes double, does not go past
  the reach and does not enter an area without that weather; pure function of seed, area and hour; no front carries
  snow to the jungle, the canyon or the savanna; bad fronts and neighbors.
- `dwe_weather_tests` (`kinds_tests.cpp`): names of fog, storm and wind; their look and their fade; in the pack, dust in
  the dry areas, no snow in the jungle and no storms in Freezeland, a lot of fog in the Misty Trees; more fog at dawn
  and more storms at dusk (weights and rolls); bad wind.
- `dwe_weather_tests` (`schema_tests.cpp`): the pack's `field/weather.yaml` meets its schema and loads.
- `dwe_session_tests` (`weather_seed_tests.cpp`): the game's and the partner's random numbers are the same with and
  without weather; save round trip; old save without the section; bad section.
- `dwe_field_scene_tests` (`WeatherParticlesTests.cpp`): nothing in clear weather at night, drops and splashes, determinism,
  flakes, half fade, clouds; petals and leaves (how many, they move, fewer with rain, fainter at night); fog (a thicker
  haze at the top that moves), wind (leaves or dust, they move, slants the storm's rain), lightning (deterministic,
  within its stretch, thunder afterward, the flash's additive quad).

## Presentation

- Reduce flashes (accessibility option, off by default; [game.md](../apps/game.md#reduce-flashes)): the storm's
  lightning swells once, slowly and dimly (`lightningGlow`, `WeatherFrame::reduceFlashes`) instead of the double
  flicker; the thunder is unchanged.
- Season name in every skin: the modern skin shows it after the day; the original, pixel and devvago skins on a plate
  above the menu box, in each skin's box style (`#field-season`, hidden when the name is empty).
- Shelters: rain, snow, splashes and falling leaves stop under roofs and eaves. `field/weather_shelters.yaml` lists the
  sheltered rectangles of a map's background ([modding](../../modding/weather-kinds.md#shelters)); the game pack has
  them for the city's square and streets. Splashes never land on the background's depth layers (walls, roofs, trees in
  front): that part comes from the map itself, on every map (`shelterParticles`, `WeatherShelter.cpp`).
- Fog by depth: the haze is drawn as a 16 x 12 grid whose corners are as thick as the scenery there is far: the nearest
  depth layer over each place, else the ground under it (`MapCamera::groundAt`), measured from the nearest ground of the
  whole background; it reaches full thickness two doublings of distance farther (`FogDepth.cpp`). A near wall or tree
  stays clear while the far ground behind it fades; a map whose ground the camera never meets keeps the gradient.
- Wet ground and snow cover (`WeatherGround.cpp`): the ground gets wet in 20 s of rain and dries in 90 s after it; snow
  piles up in 60 s and melts in 150 s (half that in the rain). Wet scenery is darker and a little richer, with a cool
  sheen on the lower, nearer part of the picture; snowed scenery is paler, greyer and cooler, under a white blanket.
  Both go through the scenery's grade (`MapGrade`) and an overlay, never the models; a weather shown at once (another
  area, the option, a forced weather) shows its ground at once. Only the look.
- Light: `TimeOfDayLight` multiplies the models' lights by the weather shown (`weatherLight`, `WeatherLight.cpp`):
  clouds dim them (12% under a cloudy sky), a storm also darkens and cools them (about 0.71, 0.73, 0.77), and the
  sun's shadows fade under clouds and rain (to 15% in a storm). It follows the weather's fade, never during a
  time-of-day change, and clear weather leaves both as they were.
- Sound: the game pack ships its own rain, wind and thunder (`sound/weather/*.wav`, synthesized from seeded noise by
  `packages/tooling/art/make_weather_sounds.py`, CC0, `license.txt` next to them); a pack can replace them, and without
  them the base game's stand-ins play as before. `audio::Audio::setGain` changes a playing voice's volume (the mixer
  ramps it over 10 ms), so the rain loop follows the rain smoothly instead of starting again in steps.
- Custom weathers: a pack can define weathers as data in `field/weather_kinds.yaml`: a look made of the base fields, a
  veil, particles and a sound loop, shown in place of a base weather on the maps it lists or where `--weather <id>`
  forces it; the rolls, the forecast and the save keep the base weather
  ([modding](../../modding/weather-kinds.md#custom-weathers); `WeatherKinds.cpp`, `CustomWeather.cpp`).

## Pending

- Seasons do not change the characters or the world map.

- Real recordings of rain, wind and thunder (the game pack's own are synthesized).
