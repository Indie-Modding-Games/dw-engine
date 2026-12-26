# ambience

El sonido de naturaleza de los mapas del campo (`dwe::game::ambience`, capa `game`): el bosque, las hojas, el agua, los
grillos y los animales, según la hora, el clima y dónde está el jugador. **Añadido del motor**: el original no tiene.
Solo suena: ninguna regla, valor guardado, traza ni mensaje de red lo lee, su reloj son los segundos de los cuadros y sus
números al azar son suyos, así que en cooperativo cada jugador oye los propios.

El módulo no reproduce nada. `AmbienceDirector` responde en cada cuadro qué bucles suenan, con qué volumen y lado, y qué
llamadas empiezan; `NatureAmbience` (`apps/game/src/ambience`) lo convierte en voces del bus `Nature` de
[audio](../../architecture/audio.md), cuyo volumen es la opción «Volumen de naturaleza» ([juego](../apps/game.md)).
`ClipLoader` lee y decodifica los sonidos en un hilo propio la primera vez que hacen falta y los suelta seis segundos
después del último uso. Con el volumen a 0 no se lee, carga ni reproduce nada.

## Qué suena

- **Fondo**: un bucle para todo el mapa, otro al atardecer y de noche y otro con lluvia. Pasa al del mapa siguiente en
  1,5 s, y un fondo que comparten dos mapas sigue como la misma voz, sin corte. La hora cambia a lo largo de 20 s; al
  entrar en un mapa se empieza en la hora que es.
- **Fuentes**: bucles que nacen en un punto o a lo largo de una línea. El volumen baja con suavidad desde el lugar hasta
  `radius` y el lado sigue la posición del lugar. Suenan a la vez las tres más fuertes donde está el jugador; la que cede
  el turno se apaga antes de que entre la siguiente, y lo conserva frente a una apenas más fuerte.
- **Olas**: en un [mapa por capas](../../formats/map-layers.md) que dibuja su orilla, cada ola tiene un sonido de
  su tamaño que empieza con la antelación justa para romper en la arena cuando lo hace la ola de la imagen, desde la
  orilla más cercana al jugador. El bucle de la orilla (`shore_waves`) calla ahí, y vuelve si el jugador quita el
  movimiento del mapa.
- **Animales**: llamadas sueltas, cerca o lejos, de cualquier lado, con 8 a 26 s de silencio entre ellas. Una fuente
  también puede ser un animal, que entonces llama desde su lugar. Cada uno respeta sus horas; la lluvia y la nieve fuerte
  los callan y traen a los de `weather: wet`, y una tormenta los calla a todos.
- El **viento** sube las hojas (`wind` de cada sonido).
- **Escena**: la mitad del volumen mientras alguien habla, hay un menú abierto o el juego está en pausa; casi nada en
  combate; silencio en una evolución, una muerte o una noche de sueño. Ningún animal empieza fuera del campo abierto.

La lluvia, las ráfagas y los truenos son del [clima](weather.md) y siguen en el volumen de efectos.

## El catálogo: `field/ambience.yaml`

Esquema `field_ambience.schema.json`. Cada pack puede tener uno: sus nombres se suman a los de los packs de debajo, un
nombre repetido se sustituye y sus `regions` se miran primero.

| Clave | Qué tiene |
|---|---|
| `sounds` | Un nombre para cada bucle: `file` (sin extensión), `gain` (0 a 1), `wind` (lo que multiplica el volumen con todo el viento). `shore_waves: true` es un bucle que no hace falta en un mapa que dibuja sus propias olas. Con `animal` en vez de `file`, un animal que llama desde el lugar |
| `aliases` | Otros nombres para los mismos sonidos, `alias: nombre` |
| `beds` | `day`, `dusk` y `night` (el que falte es el del día), `rain`, y los `animals` y `rain_animals` de los mapas que no nombran ninguno |
| `animals` | `calls` (archivos), `hours` (`day`, `dusk`, `night`), `weather` (`fair` o `wet`), `gain` |
| `waves` | Los sonidos de las olas dibujadas, de la más pequeña a la mayor: `from` (la fuerza mínima; 1 es la mayor de un mar y las de un lago no llegan a 0,2), `calls`, `to_sand` (segundos desde que empieza el sonido hasta la arena) y `gain`. La lista de un pack sustituye a la de debajo |
| `regions` | El `bed` y los `animals` de los mapas sin archivo propio: `maps` son ids o prefijos terminados en `*` |
| `mix` | Los tiempos, partes y límites de todo lo anterior |

## Un mapa: `map/<id>/ambience.yaml`

Esquema `map_ambience.schema.json`. El archivo del pack más alto es el del mapa, entero; lo que omite sale de su región.

```yaml
map: fall_08
picture: [896, 640]
ambience:
  bed: leaves
  sources:
    - { sound: waterfall, line: [[380, 265], [520, 265], [650, 265]], radius: 600 }
    - { sound: campfire, at: [210, 480], radius: 260, hours: [dusk, night] }
  animals: [tit, robin]
```

- Los píxeles son los de una imagen del tamaño `picture`, tenga el tamaño que tenga el fondo del mapa: el juego convierte
  la posición del jugador. El acercamiento, la pantalla ancha y el tamaño de la ventana no cambian lo que se oye.
- `bed: none` es un mapa sin fondo, y `animals: []` uno sin animales.
- `at` es un punto y `line` de dos a ocho puntos: el sonido sale del más cercano de la línea.
- `object: 7` es una fuente que suena solo mientras se ve el sprite 7 de los objetos del mapa, y `unless: 7` una que suena
  solo mientras no se ve: una fuente que la historia enciende, una cascada que apaga. El número y el estado son los de las
  mismas claves de una [pieza de las capas del mapa](../../formats/map-layers.md); una fuente lleva una clave o la otra.
  El sonido entra y sale en medio segundo, y al entrar al mapa solo empieza lo que la historia deja encendido.
- `shore` nombra el mapa en cuya costa rompen las olas.

Un mapa sin archivo y sin región queda en silencio, y así se quedan los interiores.

## Los mapas del original

El pack del juego da a los mapas de exterior del original un fondo por región (`regions` de su `field/ambience.yaml`) y un
archivo a los 49 que tienen agua en la imagen. Donde la canción ya trae pájaros e insectos (`mayo`, `trop`, `miha` y
`trai00`) no hay fondo ni animales, solo agua. La opción «Sonidos de la isla»
(`island_nature`, activa por defecto) apaga todo esto: esos mapas suenan entonces como en el original, y solo conservan su
naturaleza los mapas de un pack, cuyo id lleva su nombre. Es una fila del grupo
[clásico o retail](../../architecture/game-variants.md), y el modo Clásico la deja apagada.

`dwx validate` revisa todos los packs: nombres que ningún catálogo tiene, sonidos sin archivo, un sprite que el mapa no tiene, un mapa que no existe y un
`picture` con otra forma que el fondo del mapa. En el juego un archivo malo es un aviso y el mapa se queda con el sonido
de su región.

## Sonidos {#level}

Ogg Opus a 48 kHz. Un bucle lleva `LOOPSTART` y `LOOPLENGTH`; sin ellos vuelve a empezar cuando acaba. Los del juego
miden -23 LUFS, así que `gain` por sí solo fija el nivel; los de un pack deberían estar cerca. Están en
`sound/nature/`, todos sintetizados para el motor. El mezclador sube la naturaleza 6 dB a volumen completo y la opción
empieza en 7 de 10: un fondo suena unos 14 dB por debajo de las canciones y una cascada junto al jugador, unos 9.

## Verlo funcionar

`--audio-capture <archivo.wav>` ([línea de órdenes](../../guides/vertical-slice.md)) escribe la mezcla del juego en un
archivo en vez de en la tarjeta de sonido, y el registro recibe una línea `[ambience]` cada medio segundo con el lugar
del jugador en la imagen, la hora, el volumen y el lado de cada bucle, cuántas llamadas suenan y el reloj de las olas
dibujadas.

## Pruebas

`packages/game/ambience/tests` (fondos, fuentes, olas, animales), `packages/engine/assets/tests/AmbienceTests.cpp` (documentos
y comprobaciones) y `apps/game/tests/NatureAmbienceTests.cpp` (voces, carga, volumen a cero).
