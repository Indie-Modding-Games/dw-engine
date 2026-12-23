# weather

El clima del campo (`dwe::game::weather`, capa `game`): despejado (soleado de día), nublado, lluvia ligera y fuerte,
nieve ligera y fuerte, niebla, tormenta y viento, los frentes que viajan entre zonas, las probabilidades por momento
del día y las estaciones. **Mejora del motor**: el original no tiene clima ni estaciones. Son dos
opciones («Clima» / "Weather" y «Estaciones» / "Seasons"), activas por defecto, y por sí solas nunca cambian una
regla: stats, encuentros, comida, evolución, precios, eventos, tiempos y colisiones son los mismos con o sin ellas. Las
reglas que sí leen el clima dependen de una tercera opción, «Efectos del clima» (ver
[Efectos del clima](#efectos-del-clima)).

El módulo no dibuja nada: depende de `core` y `assets`. Decide qué clima toca; el juego (`apps/game`) lo dibuja y lo
suena, y la sesión guarda su semilla.

## Reglas por zona

Las reglas son datos del paquete: `field/weather.yaml` (esquema `field_weather.schema.json`, clave `field_weather`
del `pack.yaml`), que lee `loadClimateRules`.

- `period_hours` (3): cada tantas horas de juego la zona vuelve a tirar.
- `keep_chance` (0,45): probabilidad de seguir con el clima del periodo anterior; si no, sale uno por los pesos.
- `fade_seconds` (8): segundos reales que tarda en fundirse un cambio.
- `no_weather`: mapas sin clima (patrones con `*` al final; los mapas de un pack van con su prefijo, `pack:map01`). Además, ningún mapa con hora fija (interiores, cuevas,
  edificios, la arena del torneo) tiene clima, lo liste o no una zona.
- Un mapa también puede nombrar su zona en su propia entrada de `data/maps.yaml` (`climate: <id de la zona>`), por
  encima de las listas de aquí: un paquete da clima a sus mapas sin sustituir este fichero. Un nombre que ninguna zona
  tiene es un aviso y deja el mapa sin clima.
- `areas`: zonas con sus mapas y pesos (`clear`, `cloudy`, `light_rain`, `heavy_rain`, `light_snow`, `heavy_snow`,
  `fog`, `storm`, `wind`; el que falta no sale nunca), sus vecinas (`neighbours`, ver Frentes) y qué lleva su viento
  (`wind`: `leaves`, hojas, por defecto, o `dust`, polvo, en las zonas secas). Todos los mapas de una zona comparten clima, así que no cambia al pasar de un mapa a
  otro de la misma zona. La primera zona que casa gana.

| Zona | Mapas | Pesos (despejado / nublado / lluvia / lluvia fuerte / nieve / nieve fuerte / niebla / tormenta / viento) |
|---|---|---|
| Bosque Nativo | `mayo*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Jungla tropical | `trop*` | 3 / 2 / 3 / 2 / - / - / 1 / 2 / 1 |
| Monte Panorama | `miha*` | 4 / 4 / 2 / 1 / - / - / 2 / 1 / 2 |
| Overdell | `dgha*` | 1 / 5 / 3 / 1 / - / - / 2 / 1 / 1 |
| Gran Cañón | `gcan*` (no `gcan11`) | 7 / 3 / 1 / - / - / - / - / 1 / 3 (polvo) |
| Sabana de engranajes | `gias*` | 6 / 3 / 1 / 1 / - / - / - / 1 / 2 (polvo) |
| Región glaciar antigua | `koda01`-`koda03` | 2 / 3 / - / - / 4 / 2 / 1 / - / 2 |
| Regiones antiguas | resto de `koda*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Freezeland | `frzl*` | 2 / 2 / - / - / 4 / 3 / 1 / - / 2 |
| Tierra de escarabajos | `betl*` | 4 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |
| Árboles Brumosos | `mist*` | 1 / 4 / 3 / 1 / - / - / 3 / 1 / - |
| Pantano Geko | `stic*` | 2 / 3 / 3 / 2 / - / - / 3 / 2 / - |
| Villa Volumen | `gkyo*` | 4 / 3 / 2 / - / - / - / 1 / - / 1 |
| Ciudad de los Juguetes | `omoc*` | 5 / 3 / 1 / - / - / - / - / - / 1 |
| Ciudad Factorial | `fact*`, `gomi*` | 3 / 4 / 2 / - / - / - / 2 / - / 1 (polvo) |
| Ciudad File | `twna*`, `twnb*`, `trai*` | 5 / 3 / 2 / 1 / - / - / 1 / 1 / 1 |

Las zonas frías no tienen tormentas (su lluvia es nieve) y las secas no tienen niebla.

Sin clima: `tunn*`, `room*`, `tend*`, `topn*`, `mgen*`, `yaka*`, `chka*`, `saib*`, `icsa*`, `leom*`, `ogre*`,
`gcan11` y los mapas de hora fija.

## Estaciones

Primavera, verano, otoño e invierno se turnan cada `seasons.days` días de juego (3) desde el año 0, día 0, empezando
por la primavera (`seasonOfDay`, `seasonOfHour`): el mismo contador de horas que usa el clima. Con 3 días, un partner
nuevo (unos 15 días de vida, `rules/original/life.yaml`) ve las cuatro y vuelve la primavera; un día de juego son unos
24 minutos reales, así que una estación dura más de una hora de juego. El ciclo (12 días) no va con el año del
calendario (30 días): es solo aspecto.

Cada estación del bloque `seasons` de `field/weather.yaml` tiene:

- `odds`: multiplica el peso de cada clima de la zona. `rain_to_snow`: la parte de la lluvia que cae como nieve
  (ligera como ligera, fuerte como fuerte) en las zonas con `snow_from_rain` (sí por defecto). `seasonalWeights` da
  los pesos en centésimas.
- `grade`: el color del escenario. Los verdes del follaje (unos 60 a 170 grados de tono, con algo de color) giran
  hacia `foliage_hue` en `foliage`; luego `saturation`, `gain` por canal y `lift` (más pálido).
- `petals`, `leaves`: pétalos o hojas que caen, de 0 a 1.

| Estación | Clima (multiplica) | Color | Partículas |
|---|---|---|---|
| Primavera | lluvia ×1,5, lluvia fuerte ×1,2, nieve ×0,4, viento ×1,3, niebla ×1,2 | verdes hacia 105° (frescos) 0,25, saturación 1,18, algo más verde | pétalos |
| Verano | despejado ×1,8, nublado ×0,8, lluvia ×0,6, tormenta ×1,6, niebla ×0,5 | saturación 1,15, ganancia cálida (1,1 / 1,05 / 0,9), algo más claro | — |
| Otoño | nublado ×1,3, lluvia ×1,5, lluvia fuerte ×1,3, niebla ×1,5, viento ×1,4 | verdes hacia 25° (naranja, algo más oscuros) 0,42, ganancia (1,06 / 0,97 / 0,86) | hojas |
| Invierno | nieve ×1,6, nublado ×1,3, tormenta ×0,3; 75 % de la lluvia como nieve | saturación 0,6, ganancia fría (0,94 / 0,99 / 1,08), más pálido (0,07) | — |

Las zonas con clima propio guardan su identidad: `season_strength` acerca la estación a «sin cambio» (los factores,
el color y las partículas) y `snow_from_rain: false` impide la nieve.

| Zona | `season_strength` | `snow_from_rain` |
|---|---|---|
| Jungla tropical | 0,5 | no |
| Gran Cañón | 0,4 | no |
| Sabana de engranajes | 0,7 | no |
| Región glaciar antigua, Freezeland | 0,4 | (sin lluvia) |
| Resto | 1 | sí |

Con estaciones, `weatherAt(..., seasonal = true)` saca el clima con los pesos de la estación del periodo que tira
(un clima sacado al final de una estación puede seguir en las primeras horas de la siguiente). Apagadas (o sin bloque
`seasons`), sale exactamente el clima de siempre: mismas tiradas, mismos pesos.

El aspecto es `SeasonLook` (color, pétalos y hojas); `SeasonBlend` lo funde como el clima (`fade_seconds`) al cambiar
de estación a medianoche, y cambia de golpe al entrar a otra zona, a un mapa sin clima (neutro) o al cambiar la
opción. Solo hay estación visible en los mapas con clima: los interiores, cuevas y mapas de hora fija no cambian.

## Momentos del día

El bloque `day_parts` de `field/weather.yaml` da probabilidades por momento del día: amanecer (`dawn`), día (`day`),
tarde (`dusk`) y noche (`night`). Cada uno tiene `from`, la hora del día (0 a 23) en que empieza (dura hasta el
siguiente; la noche sigue hasta el amanecer), y `odds`, que multiplica el peso de cada clima como los de las
estaciones. Se apilan: con estaciones, el peso es el de la zona por el factor de la estación (acercado a 1 por
`season_strength`) por el del momento del día. Los momentos del día no dependen de la opción «Estaciones» ni de
`season_strength`.

El reloj del juego solo tiene día (desde las 6), tarde (16) y noche (20), y el amanecer no existe; por eso las horas
son datos de estas reglas. Las del paquete siguen al reloj en la tarde y la noche y ponen el amanecer de 5 a 8.

| Momento | Desde | Clima (multiplica) |
|---|---|---|
| Amanecer | 5 | niebla ×3, nublado ×1,3, despejado ×0,8, viento ×0,7, tormenta ×0,4 |
| Día | 8 | viento ×1,3, despejado ×1,2, tormenta ×1,2, niebla ×0,4 |
| Tarde | 16 | tormenta ×1,8, lluvia fuerte ×1,4, viento ×1,2, nublado ×1,1 |
| Noche | 20 | niebla ×1,5, despejado ×1,1, lluvia fuerte ×0,8, tormenta ×0,8, viento ×0,8 |

Así hay más niebla al amanecer (y algo de noche) y más tormentas por la tarde.

Como con las estaciones, cuenta el momento en que empieza el periodo que tira el clima (`dayPartOfHour`), así que un
clima sacado al final de la tarde puede seguir de noche. `oddsWeights(rules, area, season, part)` da los pesos con
los dos factores, en centésimas; sin bloque `day_parts` el clima sale exactamente como antes.

## Frentes

Un clima que una zona saca de nuevo (un periodo que no sigue con el de antes) puede viajar a las zonas de al lado, como
un frente. Solo lo leen los efectos del clima, como parte del clima. Los datos son el bloque `fronts` de
`field/weather.yaml` y la lista `neighbours` de cada zona:

- `chance` (0,2): probabilidad de que un clima nuevo viaje. Con 0,2 el tiempo de una zona cambia unas 5,6 veces al día
  en vez de 3,4 sin frentes; con 0,5 serían más de 7.
- `delay_hours` (2): horas de juego que tarda en llegar a la zona siguiente; a dos zonas, el doble.
- `reach` (2): hasta cuántas zonas de distancia llega.
- `kinds`: los climas que viajan (nublado, lluvias, nevadas, tormenta y viento; la niebla es local); todos si falta.
- `neighbours`: las zonas de al lado. Basta con listar un lado: cuentan en los dos.

Llega a una zona a `distancia × delay_hours` horas del principio del periodo en que salió, y se queda allí
`period_hours` horas; mientras está, es el clima de la zona. Solo llega a una zona que puede tener ese clima a esa
hora (peso mayor que 0 con la estación y el momento del día), así que un frente de nieve nunca entra en la jungla ni
en el cañón. Viaja el clima propio de la zona de salida, nunca uno que le llegó de otra. Si hay varios, gana el
último en llegar, luego el más cercano, luego la primera zona de la lista.

Las vecinas salen de las salidas entre mapas de zonas distintas (las de a pie y los pasos de la historia, como el del
Bosque Nativo a la Tierra de escarabajos); los teletransportes de la ciudad no cuentan. Están escritas en el YAML y
no se leen de los mapas al cargar, porque así un paquete las cambia sin tocar los mapas.

| Zona | Vecinas |
|---|---|
| Ciudad File | Bosque Nativo |
| Bosque Nativo | Ciudad File, Monte Panorama, Jungla tropical, Tierra de escarabajos |
| Jungla tropical | Bosque Nativo, Gran Cañón, Overdell, Regiones antiguas |
| Monte Panorama | Bosque Nativo, Sabana de engranajes |
| Overdell | Jungla tropical, Gran Cañón |
| Gran Cañón | Jungla tropical, Overdell, Freezeland |
| Sabana de engranajes | Monte Panorama, Ciudad Factorial, Pantano Geko |
| Regiones antiguas | Jungla tropical, Región glaciar antigua |
| Freezeland | Gran Cañón, Árboles Brumosos |
| Tierra de escarabajos | Bosque Nativo, Ciudad Factorial |
| Árboles Brumosos | Pantano Geko, Freezeland, Ciudad de los Juguetes |
| Pantano Geko | Sabana de engranajes, Árboles Brumosos, Villa Volumen |
| Ciudad Factorial | Sabana de engranajes, Tierra de escarabajos |
| Región glaciar antigua | Regiones antiguas |
| Villa Volumen | Pantano Geko |
| Ciudad de los Juguetes | Árboles Brumosos |

`frontAt` dice el frente que hay sobre una zona a una hora (clima, zona de salida, hora de llegada, distancia) y
`weatherAtHour` el clima que se ve: el del frente o, sin frente, el propio del periodo (`weatherAt`). `areaSteps` da
la distancia entre dos zonas por sus vecinas.

## Determinismo

`weatherAt(rules, area, seed, period)` es una función pura: el clima sale de un hash (splitmix64) de la semilla de
clima, la zona y el periodo (`periodOf(rules, gameHour)`, horas desde el principio del reloj). Los frentes también
(`weatherAtHour(rules, area, seed, gameHour)`, que es lo que usa el campo): una tirada más por periodo y zona, así que
cargar una partida o cruzar de zona no cambia el clima. No tira nunca los
números aleatorios del juego, así que el orden de tiradas que compara el oráculo es el mismo con o sin clima.

La semilla es el sistema de sesión `WeatherSeed` (`packages/session`, sección `weather` del guardado, `{seed}`). En una
partida nueva sale de la semilla de la sesión (`weatherSeedOf`); una partida guardada antes de que existiera el clima
no trae la sección y toma la misma semilla derivada, que se guarda en el siguiente guardado.

## Transiciones

`WeatherLook` es el aspecto del clima: cobertura de nubes, lluvia, nieve, sol, niebla (`fog`), relámpagos (`storm`)
y viento (`wind`), cada uno de 0 a 1. La tormenta es nubes y lluvia a tope, relámpagos y algo de viento (0,55); el
viento solo, pocas nubes y viento a tope; la niebla, algo de nube y niebla a tope. `WeatherBlend`
lo lleva hacia el del clima que toca a `1 / fade_seconds` por segundo. Cambia de golpe (sin fundido) al entrar a otra
zona o a un mapa sin clima, al cambiar la opción y con `--weather`.

## Dibujo (`apps/game`)

- `FieldWeather` (`field/weather/FieldWeather.cpp`) elige la zona al cargar cada mapa, avanza el fundido cada fotograma (la
  animación se para con la pausa, no en un combate: `sceneryMoves`) y pasa los quads a `WeatherDrawer`.
- `weatherQuads` (`weather_particles.cpp`) genera los quads sin estado, por hash del número de partícula y su ciclo:
  velo gris oscuro del nublado y la lluvia, sombras de nubes que pasan (textura de ruido que se repite), calor del sol
  de día, gotas inclinadas con salpicaduras en el suelo, copos que caen con deriva. Tamaños y velocidades en píxeles
  del original, así que se ven igual a cualquier escala; la densidad sigue el ancho. De noche la lluvia y la nieve
  son más tenues, y el sol y las sombras de nubes se van.
- Niebla: una capa de bruma (forma `Fog` del shader) sobre el rectángulo del fondo, más espesa arriba (lo lejano en
  las cámaras fijas del campo) que abajo, con jirones que se mueven despacio (la misma textura de ruido, más grande
  y con algo de paralaje). Su color es claro de día y azul oscuro de noche. Además apaga y aclara el escenario: el
  color del mapa (`MapGrade`) pierde un 35 % de saturación y sube un poco (`lift`), encima del de la estación; el
  fondo prerrenderizado se sigue viendo por debajo, solo más pálido.
- Tormenta: la lluvia fuerte inclinada por su viento y relámpagos: `lightningStrike` decide por hash de cada tramo de
  6 s si cae uno (7 de cada 10), cuándo y con qué fuerza; `lightningFlash` da un doble parpadeo de medio segundo que
  aclara todo el mapa, fondo y personajes (un quad aditivo azulado).
- Viento: hojas amarillentas, pardas, verde claro y naranja (26 por el ancho del original) o motas de polvo (70) que
  cruzan de izquierda a derecha con algo de vaivén, unas rayas tenues de aire, y en las zonas de polvo un velo
  arenoso. Inclina la lluvia (hasta 0,85 píxeles a la derecha por píxel que cae) y empuja de lado la nieve y los
  pétalos y hojas de la estación.
- `seasonQuads` (`weather_particles.cpp`) genera los pétalos (óvalos rosados) y las hojas (puntiagudas, con nervio;
  naranja, rojo, amarillo y marrón) que caen despacio con el viento, giran y se voltean. Pocos (18 pétalos o 14
  hojas por el ancho del original), un 40 % bajo lluvia o nieve fuerte, más tenues de noche.
- El color de la estación lo aplica `render::MapColors::setGrade` (`MapGrade`, shader `map.slang`) al fondo, las
  capas de profundidad y los objetos del suelo, nunca a los modelos ni a las bandas; el `lift` es más suave de noche.
  Un color neutro dibuja los colores tal cual.
- `WeatherDrawer` (`weather_drawer.cpp`, shader `weather.slang`) dibuja en la pasada de escena, sin profundidad,
  recortado al rectángulo del fondo del mapa (nunca sobre las bandas), después de los modelos traslúcidos y antes de
  la niebla, los destellos, los fundidos de la historia y la UI.
- No se dibuja con el mapa oculto, en escenas de cámara de la historia ni con el escenario escondido.
- Donde el mapa dibuja su propia niebla (Árboles Brumosos, `overworld.c: renderMist`, `field_mist.cpp`), la niebla
  del tiempo no añade nada: ni bruma ni el escenario más apagado y pálido (`FieldWeather::weather` deja su `fog` en 0).
  La niebla del original ya es todo lo espesa que se pone la zona, y con las dos el campo y sus combates se leían mal.
  El resto de un tiempo con niebla (sus nubes) sigue viéndose.

## Sonido

`WeatherAmbience` (`weather_ambience.cpp`) suena un bucle de lluvia, ráfagas de viento con la nieve y con el viento,
con su propio contador de hash, y los truenos de la tormenta. No hay grabaciones de lluvia, viento ni truenos en los
bancos extraídos; el paquete del juego trae los suyos (ver Presentación) y, si faltan, usa sustitutos que se leen en tiempo de ejecución: lluvia
`sound/esall/008/sample_004` (siseo continuo, en bucle con fundido cruzado de 0,25 s), viento
`sound/esall/011/sample_004`, cada 3 a 8 s (hasta la mitad con viento fuerte), y trueno `sound/esall/005/sample_006`,
un retumbo largo y grave, algo más lento. Cada trueno sale del mismo relámpago que se ve (`lightningStrike`), entre
0,4 y 3,5 s después: los cercanos antes, más fuertes y menos graves. Va con los segundos de animación del clima
(`FieldWeather::weatherSeconds`), así que se para con la pausa y un salto (otro mapa, una carga) no suelta truenos
viejos. El bucle de lluvia sigue sonando mientras su volumen sigue a la lluvia (`audio::Audio::setGain`). Un paquete puede cambiar esos clips por otros.

## Interfaz para la iluminación

`FieldWeather::weather()` devuelve el `WeatherLook` fundido de este fotograma (solo lectura): `cloudCover`, `rain`,
`snow`, `sunshine`, `fog`, `storm`, `wind`, `intensity()`. Una pasada de luz puede usarlo para bajar el sol o apagar las sombras con nubes sin
conocer el módulo ni sus reglas. `FieldWeather::weatherArea()` dice la zona (`nullptr` sin clima).

## Efectos del clima

**Mejora del motor**, opción «Efectos del clima» (`weather_effects` en `settings.yaml` bajo `rules`, activa por
defecto; el preset original la apaga). Apagada, el juego se juega igual que sin clima: ninguna regla lo consulta. No
depende de la opción «Clima», que solo lo dibuja: con el dibujo apagado las reglas siguen el mismo clima.

El `WorldWeather` de la sesión (`packages/session`) responde qué clima ven las reglas. Tira la misma función pura que
dibuja el campo (`weatherAtHour` con la semilla de la partida, la zona del mapa y la hora de juego, con las estaciones
cuando el campo las tiene), así que las reglas y el cielo siempre coinciden. `kindOn(session, map)` y
`kindHere(session)` responden `None` con la opción apagada o en un mapa sin clima; `--weather <kind>` fuerza también el
clima de las reglas. Un invitado del cooperativo tira con su propia semilla.

El ajuste son datos del ruleset, sección `weather_effects` (schema `ruleset_weather_effects.schema.json`, clave de pack
`ruleset_weather_effects`, archivo base `rules/original/weather_effects.yaml`). Un ruleset sin la sección no tiene
efectos. Cada bloque es opcional.

### Combate

`battle` da, por clima, el porcentaje que gana (positivo) o pierde (negativo) el daño de las técnicas de cada
especialidad, de -100 a 200. Las especialidades son las base (`fire`, `battle`, `air`, `earth`, `ice`, `mech`,
`filth`) y las que añade un ruleset (`affinity.added`); una desconocida falla al cargar el ruleset. Solo vale en los
combates de campo (no torneos, combates con tiempo ni duelos), sobre los mismos movimientos que los rasgos de especie
(no remates ni Counter), y se suma a ellos. La tabla base:

| Clima | Favorece | Frena |
| --- | --- | --- |
| despejado | fuego +10 | hielo -10 |
| lluvia ligera | hielo +5 | fuego -10 |
| lluvia fuerte | hielo +10 | fuego -20 |
| nevada ligera | hielo +10 | fuego -10 |
| nevada fuerte | hielo +20 | fuego -20 |
| niebla | mugre +10 | aire -10 |
| tormenta | aire +20 | máquina -10, fuego -20 |
| viento | aire +15 | tierra -10 |

El HUD del combate muestra el icono del clima con las especialidades favorecidas bajo una flecha verde y las frenadas
bajo una roja (API de UI `weather.battle()`, settings `battle.weather.*`), con una variante por skin; sin clima no
muestra nada. Los nueve iconos por skin están en `ui/skins/<skin>/assets/weather/` (clases `.weather-icon.<kind>` en
cada `theme.rcss`, dibujados por `packages/tooling/art/make_weather_icons.py`); sus nombres son `weather.kind.<kind>`.

### Apariciones

`spawns` da, por clima, a quién trae: `chance` (0 a 100) y `species` (id de especie a peso). Cada enemigo salvaje
corriente de un mapa con ese clima (los huecos que la sección del randomizer lista como `enemies`; jefes, reclutas,
combates de la historia y el resto de personajes conservan los suyos) tiene `chance` sobre 100 de ser en su lugar
una de las especies listadas, elegida por peso entre las de su misma etapa con modelo, así que un novato sigue siendo
novato y sus stats, sitio y script siguen siendo los del mapa. Toma las técnicas de esa especie
(`game::randomizer::equipMoves`). Una especie listada solo bajo algunos climas solo se encuentra con ellos. La tirada
mezcla la semilla del clima, el mapa, la hora de juego y el hueco (`weatherRoll`), así que un mapa conserva los
mismos enemigos mientras dura la hora y en cada recarga; corre al cargar el mapa, después del randomizer
(`WorldWeather::swapWildEnemies`, desde el gancho de NPC del mapa de `RulesetSpecies`). Las filas base son raras a
propósito (5 a 12 sobre 100): los climas fríos traen especies de hielo, la lluvia de agua, la tormenta y el viento
voladoras, la niebla fantasmas.

### Clima favorito

`mood` da a cada especie un clima que le gusta y otro que no. `specialties` los nombra por primera especialidad (base o
añadida) y el bloque opcional `species` por id de especie, que gana. Con la opción activa y el compañero al aire libre
(un mapa con clima), cada `every_minutes` minutos de juego su felicidad cambia `liked` bajo el clima que le gusta y
`disliked` bajo el que no; con cualquier otro clima, bajo techo o con la opción desactivada, no cambia. Las filas base
van por especialidad (fuego quiere despejado y no lluvia fuerte, hielo quiere nevada fuerte y no despejado...) y unas
pocas especies de agua y eléctricas tienen la suya; el paso es 1 punto cada 2 horas de juego, lento a propósito.

El `WeatherCare` de la sesión (`packages/session/src/WeatherCare.hpp`) lo aplica en los ticks del reloj
(`partnerLikes`, `feelFor`) mediante `PartnerMood::feel`, así que un compañero que las reglas de cuidado dejan quieto no
cambia. La página de estado del menú del compañero muestra los dos como iconos del clima con una marca que sube y otra
que baja (ajustes de la interfaz `partner.weather.likes` y `partner.weather.dislikes`, los nombres del tipo; vacíos con
la opción desactivada): a la derecha de las pestañas en las skins original y pixel, a la izquierda de las vidas en la
moderna y bajo los corazones, con sus nombres, en devvago.

### Mal tiempo prolongado

`exposure` da `after_minutes`, `every_minutes` y, por clima, `tiredness` y `sickness` (posibilidades sobre 100). Cuando
el compañero lleva `after_minutes` minutos de juego seguidos al aire libre bajo climas de la lista, cada `every_minutes`
más gana el cansancio de la fila y tira por enfermar; bajo techo (un mapa sin clima), con un clima fuera de la lista o
con su clima favorito la cuenta vuelve a empezar, así que un techo siempre lo corta. Las filas base empiezan a las tres
horas de juego: lluvia ligera y nevada ligera cansan 1 punto por hora, lluvia fuerte 2 (1 sobre 100 de enfermar),
nevada fuerte 2 (2 sobre 100) y tormenta 3 (2 sobre 100). Una enfermedad así es la de siempre
(`PartnerHealth::catchSickness`: la pérdida de felicidad de las reglas de cuidado al enfermar, las mismas curas); un
compañero sin necesidades se libra. Las tiradas son un hash de la semilla del clima, el clima, la hora de juego y el
paso (`weatherRoll`), así que nunca tocan los números aleatorios del juego. La cuenta vive en `WeatherCare`
(`exposeFor`) y empieza en cero en cada carga.

### Pesca

`fishing` da, por clima, el porcentaje (-100 a 200) que ganan o pierden las posibilidades de picar de los peces mientras
el jugador pesca al aire libre bajo él; con cualquier otro clima, bajo techo o con la opción desactivada, son las del
original. Las filas base: nublado y niebla +10, lluvia ligera +20, lluvia fuerte +30, nevada ligera -10, nevada fuerte
-20, viento -15, tormenta -40. La caña toma el porcentaje al salir (`WeatherFishing`, `FishingBoosts::biteBonus`); los
detalles están en [fishing](fishing.md).

### Cosechas

`harvest` cambia lo que dan los scripts de la granja: cuando un script de `scripts` da un objeto de `items` (por id), la
cantidad crece el `percent` de `wet` si el mapa del jugador tuvo al menos las `rainy_hours` de `wet` horas bajo un clima
de `rain` en las últimas `look_back_hours` horas de juego, y baja el `percent` de `dry` si tuvo como mucho las
`rainy_hours` de `dry`; redondeada y nunca por debajo de 1. El bloque base cubre la granja de carne (scripts 164 y 207;
carne, carne gigante y solomillo) sobre 48 horas, con lluvia ligera, lluvia fuerte y tormenta como lluvia: 22 horas de
lluvia o más dan un 40% más, 6 o menos un 30% menos (el pueblo de la granja es lluvioso: más o menos un día de cada
cinco es húmedo y uno de cada seis seco). Con la opción desactivada, en un mapa sin clima o antes de que la partida haya
vivido todas las horas que mira, los scripts dan las cantidades del original. `give_item` pregunta a
`harvestUnderWeather` (`packages/session/src/WeatherCrops.hpp`) con el script de la sección en curso.

## Opción y depuración

| Qué | Dónde | Notas |
|---|---|---|
| Opción «Clima» / "Weather" | Opciones del título y del menú de pausa; ajuste `weather` de `settings.yaml` | Mejora, activa por defecto; se aplica al momento |
| `--weather <clima>` | Línea de órdenes | Fuerza un clima (`clear`, `sunny`, `cloudy`, `rain`, `heavy_rain`, `snow`, `heavy_snow`, `fog`, `storm`/`thunderstorm`, `wind`, `none`, o el id de un clima propio de un paquete) en los mapas con clima |
| Opción «Estaciones» / "Seasons" | Opciones del título y del menú de pausa, debajo de «Clima»; ajuste `seasons` de `settings.yaml` | Mejora, activa por defecto; se aplica al momento; apagada = como sin estaciones |
| Nombre de la estación | Menú de pausa: tras el día en la piel moderna, en una placa sobre el recuadro del menú en las pieles original, pixel y devvago (ajuste de UI `season`) | Vacío (y la placa oculta) con la opción apagada |
| `--season <estación>` | Línea de órdenes | Fuerza el aspecto y el nombre de una estación (`spring`, `summer`, `autumn`/`fall`, `winter`; el clima sigue el calendario); `none` las apaga como la opción |

## Pruebas

- `dwe_weather_tests`: zonas del paquete y mapas sin clima, la nieve solo en zonas frías, función pura y periodos,
  fundido, nombres, reglas malas. Estaciones: estación por día (3 días, primavera primero, días negativos), nieve en
  invierno y más sol en verano en el bosque, las zonas de clima propio (Freezeland sigue nevando, la jungla y el
  cañón nunca nievan), apagadas = mismo clima en cada periodo que sin estaciones, fundido del aspecto, estaciones
  malas.
- `dwe_weather_tests` (`day_parts_tests.cpp`): momento del día por hora (horas negativas y días siguientes), los
  factores multiplican los pesos y se apilan con la estación, un momento sin lluvia no la saca nunca, sin bloque es
  como antes, momentos malos.
- `dwe_weather_tests` (`fronts_tests.cpp`): las vecinas del paquete van en los dos sentidos y unen todas las zonas;
  un frente llega a la zona de al lado a las `delay_hours` horas y se queda un periodo; a dos zonas tarda el doble,
  no pasa del alcance y no entra en una zona sin ese clima; función pura de semilla, zona y hora; ningún frente lleva
  nieve a la jungla, el cañón ni la sabana; frentes y vecinas malos.
- `dwe_weather_tests` (`kinds_tests.cpp`): nombres de niebla, tormenta y viento; su aspecto y su fundido; en el
  paquete, polvo en las zonas secas, ni nieve en la jungla ni tormentas en Freezeland, mucha niebla en los Árboles
  Brumosos; más niebla al amanecer y más tormentas por la tarde (pesos y tiradas); viento malo.
- `dwe_weather_tests` (`schema_tests.cpp`): el `field/weather.yaml` del paquete cumple su esquema y carga.
- `dwe_session_tests` (`weather_seed_tests.cpp`): los números aleatorios del juego y del partner son los mismos con y
  sin clima; ida y vuelta del guardado; guardado viejo sin sección; sección mala.
- `dwe_field_scene_tests` (`WeatherParticlesTests.cpp`): nada en despejado de noche, gotas y salpicaduras, determinismo,
  copos, fundido a la mitad, nubes; pétalos y hojas (cuántos, se mueven, menos con lluvia, más tenues de noche);
  niebla (una bruma más espesa arriba que se mueve), viento (hojas o polvo, se mueven, inclina la lluvia de la
  tormenta), relámpagos (deterministas, dentro de su tramo, el trueno después, el quad aditivo del destello).

## Presentación

- Reducir destellos (opción de accesibilidad, desactivada por defecto; [game.md](../apps/game.md#reducir-destellos)):
  el rayo de la tormenta crece una vez, lento y tenue (`lightningGlow`, `WeatherFrame::reduceFlashes`) en lugar del
  doble parpadeo; el trueno no cambia.
- Nombre de la estación en todas las pieles: la moderna lo muestra tras el día; la original, pixel y devvago en una
  placa sobre el recuadro del menú, con el estilo de recuadro de cada piel (`#field-season`, oculta con el nombre vacío).
- Refugios: la lluvia, la nieve, las salpicaduras y las hojas que caen se paran bajo techos y aleros.
  `field/weather_shelters.yaml` lista los rectángulos a cubierto del fondo de un mapa
  ([modding](../../modding/weather-kinds.md#refugios)); el paquete del juego los tiene para la plaza y las calles de la
  ciudad. Las salpicaduras nunca caen sobre las capas de profundidad del fondo (paredes, techos, árboles delante): eso
  sale del propio mapa, en todos los mapas (`shelterParticles`, `WeatherShelter.cpp`).
- Niebla por profundidad: la bruma se dibuja como una rejilla de 16 x 12 cuyas esquinas son tan espesas como lejos está
  el escenario allí: la capa de profundidad más cercana sobre cada sitio, o si no el suelo debajo
  (`MapCamera::groundAt`), medido desde el suelo más cercano de todo el fondo; llega a todo su espesor dos duplicaciones
  de distancia más lejos (`FogDepth.cpp`). Una pared o un árbol cercanos quedan claros mientras el suelo lejano detrás se
  difumina; un mapa cuyo suelo la cámara nunca encuentra mantiene el degradado.
- Suelo mojado y nieve acumulada (`WeatherGround.cpp`): el suelo se moja en 20 s de lluvia y se seca en 90 s después;
  la nieve se acumula en 60 s y se derrite en 150 s (la mitad con lluvia). El escenario mojado es más oscuro y un poco
  más intenso, con un brillo frío en la parte baja y cercana de la imagen; el nevado es más pálido, gris y frío, bajo
  un manto blanco. Ambos van por la gradación del escenario (`MapGrade`) y una capa encima, nunca los modelos; un clima
  que se muestra de golpe (otra zona, la opción, un clima forzado) muestra su suelo de golpe. Solo el aspecto.
- Luz: `TimeOfDayLight` multiplica las luces de los modelos por el clima mostrado (`weatherLight`,
  `WeatherLight.cpp`): las nubes las atenúan (un 12% con cielo nublado), una tormenta además las oscurece y enfría
  (unos 0.71, 0.73, 0.77), y las sombras del sol se desvanecen bajo nubes y lluvia (hasta el 15% en tormenta). Sigue el
  fundido del clima, nunca durante un cambio de hora del día, y con cielo despejado deja ambas como estaban.
- Sonido: el paquete del juego trae su propia lluvia, viento y trueno (`sound/weather/*.wav`, sintetizados con ruido
  sembrado por `packages/tooling/art/make_weather_sounds.py`, CC0, `license.txt` al lado); un paquete puede
  sustituirlos, y sin ellos suenan los sustitutos del juego base como antes. `audio::Audio::setGain` cambia el volumen
  de una voz que suena (el mezclador lo lleva en 10 ms), así que el bucle de lluvia sigue la lluvia suavemente en lugar
  de volver a empezar a saltos.
- Climas propios: un paquete puede definir climas como datos en `field/weather_kinds.yaml`: un aspecto hecho con los
  campos base, un velo, partículas y un sonido en bucle, que se ven en lugar de un clima base en los mapas que lista o
  donde `--weather <id>` los fuerza; las tiradas, el pronóstico y la partida guardada siguen con el clima base
  ([modding](../../modding/weather-kinds.md#climas-propios); `WeatherKinds.cpp`, `CustomWeather.cpp`).

## Pendiente

- Las estaciones no cambian los personajes ni el mapa del mundo.

- Grabaciones reales de lluvia, viento y truenos (los propios del paquete del juego son sintetizados).
