# Rulesets

Las reglas del juego son datos ([ADR 0010](../adr/0010-own-rules-with-rulesets.md)): un ruleset reúne los números
y la elección de las estrategias de cada sistema, y vive en un paquete de contenido. El primero, `original`, reproduce
el juego original ([ADR 0022](../adr/0022-first-ruleset-faithful-to-the-original.md)). Este documento describe el formato,
dónde está el código que lo lee y cómo lo usa cada sistema.

## Dónde está

| Qué | Dónde |
|---|---|
| Código | [`packages/engine/ruleset`](../modules/engine/ruleset.md) (`dwe::ruleset`), capa de servicios |
| Ruleset `original` | [`packages/content/packs/game/rules/original/`](https://github.com/Indie-Modding-Games/dw-engine/tree/main/packages/content/packs/game/rules/original) |
| Esquemas | `packages/content/schemas/ruleset.schema.json` (manifiesto) y `ruleset_<sección>.schema.json` (una por sección) |
| Reglas de esquema | `schemas:` de [`packages/content/packs/game/pack.yaml`](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/packs/game/pack.yaml) |

**Por qué un módulo de servicios y no `packages/game/ruleset`.** Todos los sistemas del juego (partner, batalla, inventario,
guardado) leen su sección del ruleset, y la regla 4 de las [reglas de dependencias](dependency-rules.md) prohíbe que
los módulos de `packages/game/` se usen entre sí. El núcleo del ruleset no sabe nada de cuidado ni de batalla: solo lee YAML,
sigue `extends`, cuenta revisiones y crea estrategias por nombre. Eso es un servicio, como `script` o `ui`, y los
módulos de `packages/game/` ya pueden usar servicios. No hace falta ninguna excepción a las reglas. El reloj de juego vive en
el mismo módulo porque lo comparten el partner, la batalla, el campo y el autotest, y su sección es parte del
ruleset.

## Formato

Un ruleset es una carpeta `rules/<id>/` de un paquete:

```
rules/original/
├─ ruleset.yaml      manifiesto
├─ clock.yaml        una sección por fichero
├─ care.yaml
└─ *.lua             estrategias en Lua (más adelante)
```

### Manifiesto

```yaml
id: original                 # el nombre de la carpeta
name: "Original"             # un texto, o uno por idioma (ver abajo)
version: 0.1.0
description:                 # opcional
  en: "The original game's rules..."
  es: "Las reglas del juego original..."
extends: original            # opcional: otro ruleset del que parte
tables:                      # las tablas que usa, por papel; ids de asset de los paquetes
  digimon: data/digimon
  raise: data/raise
sections: [clock, care]      # las secciones que define este ruleset
sections_from:               # opcional: secciones que toma de otra carpeta de ruleset
  all_species: todas
scripts: [evolution.lua]     # opcional: ficheros Lua de la carpeta
```

- **Ids y nombres:** letras minúsculas, dígitos y `_`. El id tiene que coincidir con la carpeta.
- **Nombre y descripción:** texto para jugadores y diseñadores. Cada uno es un solo texto para todos los idiomas, o un
  mapa de códigos de idioma (`en`, `es`, `pt_br`) a textos que tiene `en`: un idioma que el mapa no tiene muestra el
  texto en inglés. Los rulesets del motor dan inglés y español. Los logs y el panel de ajuste muestran el inglés.
- **Tablas:** las tablas por Digimon, técnica u objeto no se copian en el ruleset. El ruleset dice qué tabla de los
  paquetes cumple cada papel; `original` usa las del paquete base que extrae `dwx`, y otro ruleset puede traer las
  suyas en su paquete. Cada tabla tiene que existir al cargar. `dwx validate` comprueba los ids de un ruleset
  (`entryReference`) contra la tabla de id por defecto de su papel (`data/items`, `data/moves`, `data/maps`), no contra
  la que el ruleset pone en su lugar; esa la comprueba la sesión al cargar.
- **Secciones:** cada una es `rules/<id>/<sección>.yaml` y tiene su esquema `ruleset_<sección>`, con su regla en
  `schemas:` del `pack.yaml` (`ruleset_care: [rules/*/care]`). Quien añade una sección añade los dos.
- **`sections_from`:** sección → ruleset cuyo `rules/<ruleset>/<sección>.yaml` se lee como propio, sin estar en su
  cadena de `extends`. Así `todas_oculto` (que extiende `oculto`) comparte el fichero de `todas` sin copiarlo. Sigue la
  regla de `extends`: si un ruleset de la cadena nombra la misma sección, gana el más cercano.

### `extends`

Un ruleset puede partir de otro y cambiar solo una parte: sus secciones **sustituyen enteras** a las del otro, sus
tablas sustituyen a las del mismo papel, y sus scripts se suman. Lo que no define viene del otro. Así cada fichero de
sección está completo y se valida solo con su esquema. La cadena se sigue hasta 8 rulesets, y un ciclo es un error.

```yaml
# rules/dificil/ruleset.yaml
id: dificil
name: { en: "Hard", es: "Difícil" }
version: 0.1.0
extends: original
sections: [care]             # su care.yaml sustituye al de original; el reloj y las tablas son los de original
```

### Parches: `section_patches` y `table_patches`

Un ruleset puede cambiar una parte de una sección o unas pocas entradas de una tabla en vez de copiarlas, así los cambios
posteriores del resto le siguen llegando:

```yaml
# rules/modo_dificil/ruleset.yaml
id: modo_dificil
extends: original
sections: []
section_patches: [gym]          # rules/modo_dificil/section_patches/gym.yaml
table_patches: [moves, items]   # rules/modo_dificil/table_patches/moves.yaml, items.yaml
```

- **Parches de sección:** van sobre la sección que da la cadena de `extends` (un ruleset de la cadena tiene que
  definirla, y el mismo manifiesto no puede listarla también en `sections`). Un mapa conserva sus claves en su sitio con
  los valores del parche y añade las nuevas al final; una lista de mapas que llevan todos la misma clave (`id`, si no
  `map`, si no `item`, única en la sección) cambia sus elementos por esa clave y añade los nuevos al final; cualquier otro
  valor se sustituye entero. El resultado se comprueba como la propia sección. A lo largo de la cadena, una sección que un
  ruleset define entera empieza de nuevo y cada parche más cercano va encima. El panel de ajuste no guarda en un fichero
  una sección parcheada.
- **Parches de tabla:** cambian entradas de las tablas de técnicas, objetos, efectos de objetos, especies (`digimon`) y
  crianza (`raise`), solo mientras se juega con ese ruleset. Cada fichero tiene las secciones propias de la tabla con
  filas que nombran una entrada por su clave (`id`, o `item` en `item_effects`) y los campos que cambian, fusionados como
  arriba; una entrada que la tabla no tiene, una fila sin la clave o una fila que cambia `index` es un error. Cada
  ruleset de la cadena aplica sus parches, el más lejano primero, después de que los paquetes compongan la tabla y antes
  de `species_extra`.

```yaml
# rules/modo_dificil/table_patches/moves.yaml
moves:
- id: fire_tower
  learn_chances: [30, 20, 15]
```

`dwx validate` comprueba los ficheros de parche con los esquemas `ruleset_section_patch` y `ruleset_table_patch` (solo
su forma); la sección fusionada y la tabla parcheada se comprueban cuando el juego carga el ruleset.

### Parches por especie

`extends` sustituye tablas enteras, y una tabla de evolución o de crianza entera es dato del disco que no se puede
subir al repositorio. Un ruleset que añade compañeros (el [contenido oculto](../modules/game/evolution.md#contenido-oculto))
dice solo lo que añade en la sección `species_extra` (esquema `ruleset_species_extra`), por id de especie, y
`dwe::ruleset::loadPatched{Digimon,Raise,Evolution}Table` (`packages/engine/ruleset/src/SpeciesExtra.hpp`)
lo aplica sobre las tablas que el ruleset nombra:

| Campo | Qué hace |
|---|---|
| `requirement` | Su fila de requisitos (formato de `EVOLUTION_REQS`: stats mínimos, errores, peso ± 5, un extra) |
| `gate` | Lo que tiene que cumplirse antes de puntuar: `triggers` (disparadores de la historia), `hours` (`from`/`to`, hora del día; da la vuelta a medianoche si `to < from`) y `cup` (número de la copa en `data/tournaments`, ganada alguna vez: el disparador 15 + copa que ponen los torneos; abierta donde no hay torneos) |
| `evolves_from` | Formas que evolucionan a ella: toma la primera ranura libre de `to` tras el último destino de cada una, y la fila crece si no quedan |
| `evolves_to` | Sus propios destinos, si no tiene fila de caminos |
| `stats_gains` | Su fila de referencia de stats (`EVOLUTION_STATS_GAINS`), o `{copy: <id>}` para tomar la de otra especie |
| `raise` | Fila de crianza copiada de otra especie (`copy`) con valores cambiados (comida, peso, energía y su umbral, horas de hambre) |
| `moves` | Técnicas en las ranuras vacías de su fila de especie; o `{copy: id}`, la fila entera de otra especie (la del disco), antes de esas ranuras: la forma cuyos [clips de compañero](../modules/engine/animation.md#clips-de-compañero) salen de esa especie toca el clip de técnica de la misma ranura |
| `level` | Su nivel en su fila de especie (1 bebé a 5 ultra), para una especie que la tabla deja en 0 |
| `partner_type`, `partner_moves`, `effect_type` | El tipo con el que lucha de compañero, valores de técnica solo de compañero (`power`, `iframes`) y la especie cuyos efectos usan sus técnicas |
| `clips`, `field_scale` | Clips del original que le faltan o tiene como pose quieta → el que se reproduce en su lugar, y su tamaño en el campo y en combate (el compañero lucha con su radio y su altura a ese tamaño) |
| `chart` | Su casilla del árbol: `x`, `y` (píxeles del árbol; fuera de la rejilla de su caja, o en un hueco ocupado, va al primer hueco libre de esa caja, en la página siguiente si la caja está llena), `icon` (casilla de otra especie) y `palette` |
| `trait` | El id de un rasgo de la [sección `traits`](#rasgos-traits) del conjunto de reglas que tiene la especie; un parche que nombra un rasgo que la sección no tiene es un error. En `all_species` una entrada con solo `trait` no es un destino de reserva, y también da su rasgo a una especie que parchea otra sección |

Un id que la tabla no tiene, o un `copy` de una especie sin fila, es un error al cargar. Las filas de caminos
tienen las 5 ranuras de origen y 6 de destino del disco, y un parche las alarga en vez de fallar. La sección `mega_step`
(esquema `ruleset_mega_step`) se lee junto a ella con `readSpeciesExtra`: `check_hours`, `lifetime_hours`,
`tamer_level_chance`, la lista `mega` y un `species` opcional cuyas entradas sustituyen, campo a campo, las de
`species_extra`. Las dos son
secciones normales, así que siguen la regla de `extends`: un ruleset que nombra `species_extra` sustituye el fichero
entero del que extiende.

La sección `all_species` (esquema `ruleset_all_species`, de `todas` y compartida por `todas_oculto` y
`todas_oculto_mega` con `sections_from`) es la de [todas las especies como compañero](../modules/game/extra-evolutions.md):
un `species` con el formato de `species_extra` y una lista `wake_up` con el de `specials.wake_up` de `evolution.yaml`,
que se suma tras la del original. `readSpeciesExtra` la lee la última: una especie que ya parchea `species_extra` o
`mega_step` se queda con ese parche. Sus destinos son de reserva (`SpeciesPatch::yields`): la selección solo los mira
cuando ningún destino del original pasa.

`species_extra` también puede traer `extra_prizes`, con el formato de `tournament.yaml` (`{cup, item, amount}` o
`{cup, money}`, por número): `TournamentAdapter` los suma a los de la sección de torneos, así que un ruleset que
extiende otro da premios de copa sin copiar su `tournament.yaml` entero.

La sección opcional `rare_items` (esquema `ruleset_rare_items`, en `oculto` y `oculto_mega`) dice dónde pueden salir
los [objetos raros de evolución](../modules/game/evolution.md#objetos-raros-de-evolución): `chance_percent` por
punto, `pool` (ids de objeto, los del paquete con su `game:`) y `maps.<id>` con sus `spots` (`[x, y]` de casilla) y
un `unless_trigger` opcional. `FieldItemsAdapter` la lee con `readRareItemRules`; un ruleset sin ella no tiene objetos
raros, y solo se usa con el ajuste «Objetos raros» encendido. Añadir un mapa es añadir una entrada a `maps`.

La sección opcional `earned_evolutions` (esquema `ruleset_earned_evolutions`, en ningún ruleset base) lista las
[evoluciones ganadas](../modules/game/evolution.md#evoluciones-ganadas): `evolutions`, cada una con `on`
(`lost_life`), `chance_percent`, `to` y un `from` opcional. `EvolutionAdapter` la lee con `readEarnedEvolutions`; un
ruleset sin ella no cambia nada.

La sección opcional `partner_rewind` (esquema `ruleset_partner_rewind`, en ningún ruleset base) enciende el
[retroceder y el rito del regreso](../modules/apps/game.md#retroceder-y-el-rito-del-regreso) de la máquina de guardado:
`devolve`, `devolve_needs_new_game_plus`, `rite_from_level`, `keepsake`, `keepsake_happiness` e `intro` (claves de
texto que se muestran la primera vez que la máquina ofrece un extra). `PartnerRewind` la lee con
`readPartnerRewindRules`.

La sección `daily_pickups` (esquema `ruleset_daily_pickups`, encendida en el ruleset `original` y por tanto en todos los base) enciende las
[recogidas diarias del suelo](../modules/apps/game.md#recogidas-diarias-del-suelo): `once_per_day` para los objetos de
los scripts del mapa y `maps.<id>` con puntos que añade un paquete (`cell`, `item`). `DailyPickups` la lee con
`readDailyPickupRules`.

### Añadidos de combate: `specialties` y `battle_extras`

Dos secciones opcionales que el ruleset de un paquete lista para cambiar el combate sin copiar `battle.yaml`:
`specialties` (esquema `ruleset_specialties`) añade especialidades tras las siete base, con sus nombres, iconos, filas de
técnicas y factores de afinidad, y `battle_extras` (esquema `ruleset_battle_extras`) enciende los golpes críticos, una
subida mínima de estadísticas por victoria, un porcentaje de los bits que da una victoria, estadísticas por encima de 999 y variedad en las técnicas enemigas. Un
ruleset sin ellas juega el combate del original. Las dos se leen sobre la sección de combate
(`game::battle::applyRulesetAdditions`) y `specialties` también en las reglas de evolución; los campos están en
[el módulo de combate](../modules/game/battle.md#anadidos-para-paquetes).

### Rasgos: `traits`

La sección opcional `traits` (esquema `ruleset_traits`, en ningún conjunto de reglas base) define rasgos de especie, y
un parche de especie le da uno a una especie con `trait: <id>` (`species_extra`, `mega_step` o `all_species`). Cada
rasgo tiene un `id`, un `until_level` opcional (1 bebé a 6 mega: solo vale mientras el nivel del compañero es como
mucho ese) y sus `effects`; cada porcentaje es un cambio con signo (`-10` es un diez por ciento menos) redondeado al
más cercano:

```yaml
# rules/<id>/traits.yaml
traits:
  - id: sturdy
    effects: {damage_taken_percent: -10, sickness_chance_percent: -20}
  - id: quick_eater
    until_level: 3
    effects: {food_fill_percent: 25}
```

| Efecto | Qué cambia |
|---|---|
| `food_fill_percent` | Cuánto le llena la comida |
| `training_tiredness_percent` | El cansancio que da una sesión de entrenamiento |
| `sickness_chance_percent` | La tirada de enfermedad de cada hora y la probabilidad de enfermar por comida en mal estado |
| `injury_chance_percent` | La tirada de herida después de un combate |
| `sleep_later_hours` | Le entra sueño esas horas más tarde y se despierta a la misma hora (como mucho sus horas de sueño menos una) |
| `learn_roll_bonus` | Puntos que se suman a la tirada de aprender una técnica en combate (solo para técnicas que puede aprender) |
| `toilet_interval_percent` | El tiempo entre ganas de ir al baño |
| `happiness_loss_percent` | La felicidad que quitan los sucesos de cuidado (regañar, enfermar, el cansancio, una siesta perdida...) |
| `low_hp_damage_percent` + `low_hp_below_percent` | Más daño mientras su PV está por debajo de esa parte de su máximo (van juntos) |
| `first_hit_damage_percent` | Más daño en su primera técnica que acierta en cada combate |
| `critical_chance_percent` | Sustituye su probabilidad de crítico donde `battle_extras` activa los críticos |
| `versus_damage_percent` | Más daño en los combates versus |
| `status_chance_percent` | La probabilidad de los estados de sus técnicas, salvo el veneno |
| `melee_damage_percent`, `ranged_damage_percent`, `area_damage_percent` | Más daño para las técnicas de ese alcance |
| `damage_taken_percent` | El daño que recibe, después del mínimo de daño |
| `status_duration_percent` | Cuánto le duran el aturdimiento y el aplastamiento (al menos un fotograma) |
| `status_immunity` | Una lista de estados que nunca le afectan: `poison`, `confusion`, `stun`, `flatten` |
| `mp_cost_percent` | El coste de PM de sus técnicas, redondeado y nunca por debajo de 1 |
| `enemy_accuracy_points` | Puntos que se suman a la probabilidad de acierto de los enemigos contra él (la fórmula de daño original) |

Los rasgos que valen son los de las formas de la vida actual del compañero (una involución quita los de las
posteriores), cada uno una vez, mientras se cumple su `until_level`; sus efectos se suman (gana el
`critical_chance_percent` más alto y las inmunidades se juntan). Un huevo nuevo empieza sin ninguno. No se guardan: el
compañero los vuelve a calcular al evolucionar, eclosionar, renacer, involucionar y cargar, así que una partida antigua
carga con los rasgos de las formas que lista su linaje. Los aumentos de daño se suman y se aplican antes del mínimo y
del máximo de daño; los remates y el Contraataque nunca cambian. Un luchador de versus (local y en línea) y un
visitante cooperativo tienen solo el rasgo de su propia especie actual, sacado solo del id de la especie y del conjunto
de reglas, para que los dos lados coincidan; los enemigos no tienen. Las fórmulas propias del sistema de combate
Folder no leen rasgos. Un paquete da a cada rasgo su nombre y su descripción en las tablas de texto `trait_names` y
`trait_descs` (`localization/<idioma>/trait_names.yaml`: `sturdy: "Robusto"`), que muestra la página de rasgos del menú
del compañero. El código está en `packages/engine/ruleset/src/Traits.hpp`; los ganchos de cuidado están en
[el módulo del compañero](../modules/game/partner.md#rasgos) y los de combate en
[el módulo de combate](../modules/game/battle.md#rasgos).

### Ventajas por nivel del jugador: `tamer_perks`

La sección opcional `tamer_perks` (esquema `ruleset_tamer_perks`, en ningún conjunto base) lista, por nivel del
jugador (1 a 10, cada uno una vez), ajustes que cambian algunos sistemas desde ese nivel. Para cada ajuste vale el del
nivel listado más alto que no pase del del jugador y que lo fije, así que un nivel posterior reemplaza a uno anterior
(la regeneración 12 del nivel 7 reemplaza la 6 del nivel 1) y el nivel 0 no tiene ninguno:

```yaml
# rules/<id>/tamer_perks.yaml
levels:
  - {level: 1, move_regen_percent_per_hour: 6}
  - {level: 2, fishing_line_bonus: 1000}
  - {level: 3, battle_bits_percent: 10}
  - {level: 4, learn_roll_bonus: 5}
  - {level: 5, birth_lifetime_hours: 12}
  - {level: 7, move_regen_percent_per_hour: 12}
```

| Ajuste | Qué cambia |
|---|---|
| `move_regen_percent_per_hour` | El compañero recupera ese porcentaje de sus PV y PM máximos (al menos 1) por cada hora de juego que el jugador camina por el campo; un minuto de juego cuenta si el jugador se movió en él |
| `fishing_line_bonus` | Se suma al límite de tensión del sedal con cualquier caña (los del original son 5000 y 10000) |
| `battle_bits_percent` | Un cambio con signo de los bits que da un combate ganado, después del `won_bits` de `battle_extras` |
| `learn_roll_bonus` | Puntos sumados a la tirada de aprender una técnica en combate, junto a los de los rasgos del compañero |
| `birth_lifetime_hours` | Horas de vida sumadas a cada huevo nuevo cuando el compañero renace |

La sesión lee la sección con las suyas (`packages/session/src/SessionRules.hpp`) y aplica los ajustes en
`SessionPerks.hpp`: allí la regeneración al caminar en cada tick y la vida del huevo nuevo, la tirada de aprendizaje y
los bits en el luchador del compañero (`Combatant::learnRollBonus`, `wonBitsPercent`) y el sedal en el adaptador de
pesca. La página del jugador muestra una pestaña de ventajas con cada nivel, sus ventajas en frases y los niveles
alcanzados ([pantallas](../modules/apps/screens.md)). El código está en `packages/engine/ruleset/src/TamerPerks.hpp`.

### Efectos del clima: `weather_effects`

La sección opcional `weather_effects` (esquema `ruleset_weather_effects`, en el conjunto base) ajusta qué cambia el
clima del campo en el juego mientras la opción «Efectos del clima» está activa. Sin la sección, o con la opción
apagada, el clima no cambia nada. Cada bloque es opcional:

```yaml
# rules/<id>/weather_effects.yaml
battle:
  storm: {air: 20, mech: -10, fire: -20}
  heavy_snow: {ice: 20, fire: -20}
spawns:
  heavy_snow: {chance: 12, species: {ykag: 2, yuki: 2}}
mood:
  every_minutes: 120
  liked: 1
  disliked: -1
  specialties:
    fire: {likes: clear, dislikes: heavy_rain}
  species:
    otam: {likes: heavy_rain, dislikes: clear}
exposure:
  after_minutes: 180
  every_minutes: 60
  weathers:
    storm: {tiredness: 3, sickness: 2}
fishing:
  heavy_rain: 30
  storm: -40
harvest:
  scripts: [164, 207]
  items: [meat, giant_meat, sirloin]
  look_back_hours: 48
  rain: [light_rain, heavy_rain, storm]
  wet: {rainy_hours: 22, percent: 40}
  dry: {rainy_hours: 6, percent: -30}
```

| Bloque | Qué cambia |
|---|---|
| `battle` | Por clima (`clear`, `cloudy`, `light_rain`, `heavy_rain`, `light_snow`, `heavy_snow`, `fog`, `storm`, `wind`), el porcentaje (-100 a 200) que gana o pierde el daño de las técnicas de cada especialidad (base o añadida por `specialties`) en los combates de campo |
| `spawns` | Por clima, `chance` (0 a 100) y `species` (id a peso): cada enemigo salvaje corriente (los `enemies` de la sección del randomizer) puede ser una de esas especies de su misma etapa mientras dura el clima |
| `mood` | El clima que le gusta y el que no a cada primera especialidad (`specialties`) o especie (`species`, que gana); al aire libre, cada `every_minutes` minutos de juego la felicidad del compañero cambia `liked` o `disliked` bajo ellos |
| `exposure` | Tras `after_minutes` minutos de juego seguidos al aire libre bajo climas de la lista, cada `every_minutes` el `tiredness` y las posibilidades `sickness` sobre 100 del clima; bajo techo o con el clima favorito del compañero la cuenta vuelve a empezar |
| `fishing` | Por clima, el porcentaje (-100 a 200) que ganan o pierden las posibilidades de picar de los peces mientras el jugador pesca al aire libre bajo él |
| `harvest` | Lo que dan de `items` los scripts de la granja (`scripts`): el `percent` de `wet` más tras al menos sus `rainy_hours` horas bajo climas de `rain` en las últimas `look_back_hours` horas en el mapa del jugador, el `percent` de `dry` menos tras como mucho sus `rainy_hours`; nunca por debajo de 1 |

El `WorldWeather` de la sesión la lee (`packages/session/src/WorldWeather.hpp`); el código de la sección es
`packages/game/weather/src/WeatherEffects.hpp`. El cuadro completo está en
[weather](../modules/game/weather.md#efectos-del-clima).

### Rarezas: `quirks`

El original es solo la referencia mínima (decisión del 2026-11-28, que sustituye a la del 2026-10-20 que reproducía
todas las rarezas y bugs): sus fallos se corrigen en el código sin bandera ni opción, y cada uno figura como
«Corregido» en la tabla de paridad de su módulo. Solo queda una bandera `quirks:` para una rareza que es diseño
previsto, que un ruleset todavía puede cambiar. Cada sección las agrupa en su mapping `quirks:`; `true` mantiene el
comportamiento del original. Todas son obligatorias, así que cada ruleset decide cada rareza:

```yaml
# rules/original/care.yaml
quirks:
  # partner_impl.c: handleToilet: en la versión americana el siguiente aviso tarda el doble.
  toilet_doubles_poop_interval: true
```

El sistema las lee con `readQuirks(reader, nodo, {"toilet_doubles_poop_interval", ...})` y pregunta
`quirks.on("toilet_doubles_poop_interval")`. El esquema de la sección las declara todas (`required` y
`additionalProperties: false`); una sección sin rarezas no tiene la clave `quirks`.

### Desviaciones aprobadas

Cuando el responsable de diseño aprueba que `original` se separe del juego original (por ejemplo, el autoguardado),
el valor lleva un comentario `# Desviación aprobada (AAAA-MM-DD): ...` con el motivo, y si se puede apagar, una
bandera en la sección (por ejemplo, `autosave: { on_map_change: true, ... }` en la sección del guardado).

### Citas

Cada constante de `original` lleva encima el fichero y la función del decomp que reproduce, como en
`field/rules.yaml`: `# partner_impl.c: tickHungerMechanics: ...`. Las unidades van en el comentario de la cabecera de
la sección.

### Decisiones del responsable de diseño (2026-10-20)

Estas cuatro reglas del formato están aprobadas y son definitivas:

1. `extends` sustituye secciones y tablas **enteras**; no hay mezcla profunda de valores.
2. `reload()` **descarta** los valores ajustados en vivo: los ficheros mandan.
3. Cada rareza que lee una sección se **declara en cada ruleset**; no hay valores por defecto. (Desde el 2026-11-28
   solo quedan como rarezas las de diseño previsto; los fallos del original se corrigen en el código.)
4. La velocidad del reloj es un **multiplicador real** (`setSpeed(x)`), no una lista de pasos.

## Rangos e ids

Un ruleset nombra cada objeto o técnica suelto **por su id** (`item: bandage`, `evolves_to: species_b`), nunca por número:
el número de una entrada que añade un mod lo pone el motor y depende de los paquetes montados.

**Los rangos solo cubren el juego original; los mods usan ids.** Las clases que el decomp define por intervalos de
números (las comidas de `item_use.meals`, `never_taken`, el umbral `discipline_checked_below`) siguen siendo rangos y
umbrales de números del original, con su cita, pero solo casan con entradas del original, nunca con una que numeró el
motor. Cada una admite además ids:

```yaml
meals:
  - { from: 38, to: 70 }   # números del original
  - example_mod:honey_bun  # una comida de un mod, por id
refusal:
  discipline_checked_below: 38
  discipline_checked_ids: [example_mod:honey_bun]
```

Las técnicas siguen la misma regla, con claves hermanas opcionales de ids junto a cada rango o umbral:

| Sección | Rango o umbral del original | Ids |
|---|---|---|
| `battle.moves` | `finisher_first_index`..`finisher_last_index` | `finisher_ids` |
| `battle.moves` | `learnable_below_index` | `learnable_ids` |
| `evolution.requirements` | `mastered_moves_below` | `mastered_move_ids` |
| `evolution.moves` | `finisher_first`..`finisher_end` | `finisher_ids` |
| `evolution.moves` | `specialty_blocks` + `block_size` | `specialty_block_ids` (especialidad → ids) |

Así un mod añade un remate o una técnica de un bloque de especialidad sin código: la define en `data/moves` y nombra
su id en la clave de ids de su ruleset.

Al cargar, cada número de un rango debe ser una entrada del original y cada id una entrada de la tabla compuesta; si
no, la sesión no arranca y dice qué regla y qué número o id. `dwx validate` comprueba los ids con la anotación
`entryReference` de los esquemas.

## Cómo lo usa un sistema

1. **Su sección.** El sistema define su struct y lo lee de la sección con `assets::YamlReader`, con los errores
   en la línea y columna del fichero (`reader.finish(valor, section.file)`).
2. **Su comprobación.** Da una `SectionCheck` que lee la sección y descarta el resultado. La app junta las de todos
   los sistemas en `SectionChecks` y se las da al `RulesetStore`: así una carga, una recarga o un valor ajustado que
   el sistema no aceptaría se rechaza antes de que lo vea nadie.
3. **Revisión.** Guarda la `revision()` con la que leyó su sección y la vuelve a leer cuando cambia.

```cpp
// packages/game/partner (ejemplo)
core::Result<CareRules> readCareRules(const ruleset::Section& section);

ruleset::SectionChecks checks{{"care", [](const ruleset::Section& s) -> core::Result<void> {
    if (auto read = readCareRules(s); !read) return std::unexpected{read.error()};
    return {};
}}};
auto store = ruleset::RulesetStore::load(vfs, "original", checks);
auto care = readCareRules(*store->current().section("care"));
auto clock = ruleset::GameClock{*ruleset::readClockRules(store->current())};
std::uint64_t seen = store->revision();
// cada tick:
clock.advance(dt);
if (store->revision() != seen) { care = readCareRules(*store->current().section("care")); seen = store->revision(); }
```

### Estrategias

Una regla que es lógica y no un número (cómo se elige una evolución, cómo decide la IA de batalla) va detrás de una
interfaz. El sistema declara la interfaz y un `StrategyRegistry`, registra `original` y las demás, y la sección dice
cuál usar:

```cpp
struct EvolutionSelection { virtual ~EvolutionSelection() = default; virtual int pick(/*...*/) = 0; };
ruleset::StrategyRegistry<EvolutionSelection> selections{"evolution selection"};
selections.add("original", [] { return std::make_unique<OriginalSelection>(); });

// En la comprobación de la sección: un nombre desconocido es un error en su línea.
selections.check(section, "selection");
// Al leer la sección:
auto selection = selections.create(section, "selection");   // evolution.yaml: `selection: original`
```

El error dice el fichero, la línea, la columna y los nombres conocidos:
`.../rules/original/evolution.yaml: line 3, column 12: unknown evolution selection 'newest'; known: original`.
Las estrategias en Lua llegarán con su propia implementación del registro; el manifiesto ya puede nombrar los
scripts (`scripts:`).

### Aleatoriedad

El ruleset `original` usa las probabilidades y distribuciones del original, pero no su generador: no se reproducen las
tiradas bit a bit (decisión del responsable de diseño, 2026-10-20). Las reglas tiran con `ruleset::Random`, un PCG32
con semilla: con la misma semilla, un test o una simulación juega igual en todas las plataformas. `below(n)` da de 0
a n − 1, como `randomLimit(n)` del original (`math.c`), y `chance(p)` acierta p veces de cada 100.

## Reloj de juego

La sección `clock` describe el reloj del original (`clock.c: tickGameClock`): 20 fotogramas por segundo, un minuto
cada 20 fotogramas, 30 días por año, el año vuelve a 0 en 100, y una partida empieza a las 8:00.
`ruleset::GameClock` lo hace avanzar con el tiempo real:

- **Fotogramas.** Cuenta en fotogramas del original, porque las reglas de cuidado van "cada 200 fotogramas":
  `frameOfDay()` es el `CURRENT_FRAME` del original.
- **Avance.** `advance(segundos)` devuelve cuántos minutos, horas, días y años ha cruzado. Un sistema que hace algo
  cada hora lo repite `hours` veces, así que avanzar días de golpe da lo mismo que jugarlos.
- **Velocidad.** `setSpeed(x)` es el avance rápido: 1 es la velocidad del original (un minuto de juego por segundo
  real), 0 lo para, 60 hace una hora de juego por segundo y 3600, 60 horas de juego por segundo. Lo usan los tests, el autotest, las simulaciones y el panel de depuración.
- **Pausa y saltos.** `setRunning(false)` es el `stopGameTime` del original. `jumpTo(hora, minuto)` es el salto al
  dormir (`advanceToTime`): solo cuenta el cambio de día, no las horas saltadas.
- **Uno por partida.** El reloj lo tiene la partida (`packages/session`), que lo avanza solo en los ticks en que el campo
  corre tiempo de juego (`FieldTiming::gameTimeRan`) y lo guarda con sus fracciones (`restore(fotogramas, pendientes)`),
  así que una partida cargada sigue igual que la guardada.

## Recarga en caliente y ajuste

`RulesetStore` tiene el ruleset activo:

- `reload()` lo vuelve a leer de los paquetes tras editar sus ficheros, y `select(id)` cambia a otro ruleset.
- `setValue(sección, ruta, yaml)` cambia un valor (`"care"`, `"hunger.window_minutes"`, `"45"`) para el panel de
  ajuste. La ruta va por claves separadas por puntos, y un número elige un elemento de una lista.
- Cada cambio vuelve a pasar las comprobaciones. Si falla, el ruleset anterior sigue activo y el error dice por qué.
  Si se acepta, la revisión sube.
- Una recarga descarta los valores ajustados: los ficheros mandan.

La VFS lee los ficheros cada vez, así que editar una sección y recargar basta. Un fichero nuevo necesita volver a
montar los paquetes.

El [panel de ajuste](../modules/engine/debug.md#panel-de-ajuste) del overlay de depuración usa todo esto: elige
el ruleset, edita sus valores, enseña qué cambiaría una recarga, controla el reloj y guarda una sección en su fichero.
Guardar no reescribe el documento con `emitYaml`, que perdería los comentarios (el árbol de YAML no los guarda):
`saveSection` cambia solo el texto de cada valor que difiere del fichero, en su línea, así que las citas del decomp y
el orden se quedan. Un cambio de forma (un valor que pasa a lista, una clave nueva) no se guarda: se edita el fichero.

Las [simulaciones](../guides/simulations.md) (`dwe-sim`) cargan un ruleset igual que el juego y aceptan los mismos
cambios por la línea de órdenes (`--set care.hunger.window_minutes=45`) para comparar variantes sin tocar los
ficheros.

## Validación

- **Al cargar** (`loadRuleset`): el manifiesto, que cada tabla, sección y script exista, `extends`, la sección `clock`
  y las comprobaciones de los sistemas. Los errores dicen el fichero, la línea y la columna.
- **`dwx validate --engine --with <content>/base packages/content/packs/game`**: el manifiesto y cada sección contra su esquema, y las
  referencias del manifiesto (tablas, secciones, scripts y `extends`) con `assetReference`, así que una tabla que
  falta en el paquete base es un problema.
- **Test del disco** (`packages/engine/ruleset`, con `DWE_CONTENT`): cada tabla de `original` está en el paquete base
  extraído y cumple su esquema.
