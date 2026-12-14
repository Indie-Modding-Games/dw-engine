# Especies

Una especie es una carpeta: sus datos, su modelo, sus textos y sus aristas de evolución viajan juntos, y el launcher
la instala desde un zip. Las especies del juego base usan las mismas carpetas (fase A5, abajo). El
ejemplo es `packages/content/examples/species/sample.pebblemon`, un campeón inventado al que el rookie base puede
evolucionar.
Para hacer la tuya de cero a jugarla, sigue [una especie nueva, paso a paso](new-species.md).

Una especie trae solo su propio trabajo. Nunca lleva datos, imágenes ni textos del original
([política de assets](../legal/assets.md)); puede nombrar una especie base por su id (`agum`) para evolucionar desde
ella.

## La carpeta

```text
sample.pebblemon/          # el nombre de la carpeta es el id de la especie
  species.yaml             # obligatorio: el id, el nivel y las stats
  model.glb                # obligatorio (ninguno en un huevo): el modelo (glTF binario)
  contract.yaml            # obligatorio (ninguno en un huevo): el esqueleto y las animaciones del modelo
  text/en.yaml             # obligatorio: el nombre en inglés
  text/<idioma>.yaml       # opcional: de, es, fr, ja, ko, pt, ru, zh
  evolution.yaml           # opcional (obligatorio en un huevo): las aristas desde y hacia otras especies
  chart.yaml               # opcional: dónde va en la tabla de evolución
  icon.png                 # opcional: el icono de la tabla, 32x16 (normal y encendido, 16x16 cada uno)
  sounds/*.ogg             # opcional: sus propios sonidos (abajo)
  egg.png                  # opcional, solo en un huevo: su cáscara, 128x64 (ver la piel del huevo)
```

Solo se leen archivos `.yaml`, `.glb`, `.png` y `.ogg`; una carpeta tiene como mucho 256 archivos y 64 MB. Las
texturas de `model.glb` son PNG, de 2048 × 2048 como mucho cada una: el launcher rechaza una mayor al instalar el zip,
y el juego deja fuera la especie con el motivo en el informe de carga. Hasta 512 × 512 el juego dobla la textura con
su escalador, como las del original; una mayor se dibuja tal cual, filtrada con mipmaps. 1024 × 1024 sobra para un
compañero.

- **Ids.** `autor.nombre`, cada parte en minúsculas, dígitos y `_`. En el juego la especie es `autor:nombre`, el
  mismo id de contenido que un paquete da a lo que añade ([paquetes e ids](packs.md)).
- **`species.yaml`.** `format: 1`, `id`, `level` (0 a 6: 0 es un huevo, 1 un bebé, 3 un rookie, 6 un mega; ver
  [niveles](#niveles)) y opcionalmente `type`, `size`, `stats`, `care`, `moves` (como mucho 16), `requires` (otras
  especies que necesita), `chibi: false` (deja su modelo fuera del estilo chibi, ver
  [la guía](new-species.md#2-los-datos-speciesyaml)), `sounds` (ver [sonidos](#sonidos)), `specialties` y
  `finisher` (ver [especialidades y remate](#especialidades-y-remate)) y, en un huevo, `shell`.
- **`text/<idioma>.yaml`.** `name`, `description` y `finisher` (el nombre de su remate). Un idioma sin archivo
  muestra el texto en inglés.
- **`evolution.yaml`.** Listas `from:` y `to:` de `{species, requires, priority}`. `requires` admite `stats`,
  `care_mistakes: {max}`, `weight`, `discipline`, `happiness`, `battles: {min | max}` y `techniques`. Cuando dos
  especies declaran la misma arista de forma distinta, gana la que carga después y el informe de carga lo dice.
- **`chart.yaml`.** `near: <especie>`: la celda va al hueco libre de la caja de su nivel más cercano a esa especie.

## Niveles

El juego base tiene cinco niveles, como el original, y sus huevos son el nivel 0 (ver [huevos](#huevos)). Una especie
instalada puede ser además **Mega**, nivel 6, así una línea puede ir de rookie → champion → ultimate → mega. Ninguna especie base es Mega: una especie del disco llega como
mucho a 5, y el original se juega igual que antes.

| Nivel | Nombre | Revisa desde (horas del contador) | Evoluciona a |
|---|---|---|---|
| 0 | Huevo | nunca: eclosiona cuando el compañero renace | su bebé |
| 1 | Bebé | 6 | su entrenamiento |
| 2 | Entrenamiento | 24 | un novato |
| 3 | Novato | 72 | un campeón |
| 4 | Campeón | 144 | un ultra |
| 5 | Ultra | 120, solo si una de sus aristas lleva a un Mega | un Mega |
| 6 | Mega | nunca: es el último paso | — |

Cómo funciona un Mega (reglas en `rules/original/evolution.yaml`, `mega`; diseño en
[ADR 0029](../adr/0029-mega-level-for-community-species.md)):

- **Cómo se llega.** Solo por aristas: una arista de `evolution.yaml` hacia el Mega, normalmente `from:` un ultra, con
  sus `requires`. Un ultra cuyas aristas llevan a un Mega revisa otra vez a las 120 horas de su contador y elige como
  un campeón (la mejor media de stats entre los destinos que pasan); un ultra sin ninguno nunca revisa, como en el
  original. Una arista desde otro nivel funciona como cualquier arista de ese nivel.
- **Al evolucionar.** El contador vuelve a empezar, el compañero gana 72 horas de vida (en vez de las 96 de un ultra) y
  sube el nivel de jugador. Con el paso Mega del contenido oculto activo se usan sus números (los mismos).
- **Reglas por nivel.** Donde una regla tiene un valor por nivel y el original termina en ultra, un Mega toma el del
  ultra: el factor de ganancia del entrenamiento, las probabilidades de victoria del torneo y las filas que presta otra
  especie a una sin stats propios. Un Mega es adulto para el sueño y los cuidados, y rechaza los objetos de un nivel
  menor.
- **En el árbol** va a la caja Mega, a la derecha de la de Ultra, y su etapa se muestra como "Mega" (o su nombre en
  cada idioma: "Supremo" en español).
- **Partidas y cooperativo.** Una partida guarda solo el id de la especie del compañero, así las partidas viejas cargan
  igual y un Mega quitado cae como cualquier especie (ver abajo). El hash del catálogo del cooperativo lo cubre como a
  cualquier archivo de especie.
- **Launcher.** La pestaña Especies muestra el nivel con su nombre: "Nivel 6 · Supremo".

## Huevos

Un huevo es una especie de nivel 0. El compañero nace de uno cuando renace: la caja de huevos tras una muerte ofrece
todos los huevos, y se toma uno al azar cuando al compañero no le quedan vidas. Una partida nueva empieza con el
compañero del ruleset, no con un huevo.

- **`evolution.yaml`** tiene exactamente una arista `to:`, el bebé que nace de él, sin `requires`, y ningún `from:`. El
  bebé tiene que ser una especie de nivel 1.
- **`stats`** en `species.yaml` son las stats con las que nace el bebé (se suma una parte de las de un compañero que
  murió de viejo, como en el juego base). Un huevo no tiene `care` propio: nunca es el compañero.
- **El aspecto.** Todos los huevos son el mismo huevo: la malla de huevo del juego base, que se rompe en seis pedazos al
  nacer. Un huevo no tiene `model.glb` ni `contract.yaml`; trae solo la pintura de su cáscara, `egg.png`, y el juego la
  pone sobre esa malla en la caja de huevos, en la escena del renacer y en los pedazos. Sin `egg.png` se ve como uno de
  los cuatro huevos del juego base: `shell: 0` a `3` (0 si no está). La caja dibuja el icono de un huevo pintado a
  partir del propio huevo, como se ven los iconos de los huevos base, así que `icon.png` es solo su icono de la tabla.

Los cuatro huevos del juego base también son especies: `game:egg_1` a `game:egg_4`, en el paquete del juego, con el
orden, los bebés y las stats del original y sin modelo. La caja los lista primero y luego los huevos instalados, en
orden de carga. Un huevo cuyo bebé no está instalado, o no es un bebé, se deja fuera (`disabled`); un huevo nunca se
guarda, así que quitar uno no rompe nada. La caja guarda ocho huevos, en dos filas de cuatro con el aspecto original: un
huevo instalado más allá del octavo también se deja fuera.

### La piel del huevo

Los huevos base pintan la misma malla a partir de una pequeña textura compartida, cada uno con su dibujo y sus colores.
Un `egg.png` tiene en cambio su propia distribución, para que cada píxel tenga un solo sitio en la cáscara: un PNG de
128x64 que envuelve el huevo como un mapa del mundo envuelve un globo.

- **Las columnas** dan una vuelta al huevo. La columna del medio (64) es su frente; las columnas 32 y 96 son sus lados
  izquierdo y derecho, vistos de frente; los bordes izquierdo y derecho se juntan en su espalda, así que píntalos para
  que encajen.
- **Las filas** van de la punta de arriba (fila 0), por la parte más ancha (fila 32), a la punta de abajo (fila 63): las
  primeras y las últimas filas se aprietan en las puntas, como los polos de un mapa.
- La caja de huevos muestra la mitad de delante, columnas 32 a 95. Los píxeles transparentes son agujeros en la cáscara.

![Plantilla de la piel del huevo](egg-skin-template.png)

La plantilla de arriba mide 128x64, lista para pintar encima: el rojo es la espalda, donde se juntan los bordes; el azul
los lados; el verde el frente; la zona amarilla es lo que muestra la caja de huevos, y las líneas grises marcan los
cuartos de las filas.

## Las especies base

`dwx extract` escribe cada especie del disco del jugador como su propia carpeta, `digimon/<id>/` en el paquete base,
con un id sin autor (`agum`); nada del disco está en el repositorio. Ya no hay ninguna tabla con una fila por especie.

```text
digimon/agum/
  species.yaml      # el formato de carpeta más `original` (número, nombre, archivo y huesos del disco) y `battle`
  evolution.yaml    # `requirement` (la fila del disco) y `paths` (sus casillas de origen y destino)
  chart.yaml        # `cell`: su lugar en el gráfico original
  skeleton.yaml     # `bones`
  text/en.yaml      # `name`
  model.glb, contract.yaml, texture.png, texture_meta.yaml
```

Otros paquetes añaden archivos a la carpeta de una especie base: una traducción su `text/<lang>.yaml`, el paquete del
juego su `animations.yaml` (cómo se hacen sus clips de compañero) y `flame.yaml` (la franja de llama de las especies
de fuego).

Al abrir los paquetes del motor, las carpetas se juntan en memoria en las tablas que leen los sistemas
(`data/digimon`, `data/raise`, `data/evolution`, `data/evolution_chart` y los nombres, `species.digimon_names.<id>`),
como un paquete generado `species`. El juego guarda ese catálogo cocinado en `<data>/cache/species/<hash>/`, con el
hash de todos los archivos de especie como clave, y lo lee de ahí mientras nada cambie. El mismo hash va en el saludo
del cooperativo: un anfitrión rechaza a un invitado con otro catálogo.

Los números del disco solo quedan donde los datos del original aún los usan (personajes de mapa, variables de
historia, scripts de historia antiguos). `species::OriginalIndex` es el único mapa entre un número y un id. Los
scripts de historia nombran especies por id: `story.load_species_model("agum")`; un número aún carga, a través de ese
índice.

## Sonidos

Una especie puede traer su propia voz y sus sonidos de cuerpo, como archivos Ogg Opus de su carpeta. `sounds` en
`species.yaml` nombra un archivo para cualquiera de las claves de abajo, y `like` una especie base cuyos sonidos suenan
donde no tiene uno propio:

```yaml
sounds:
  like: piyo                 # opcional: una especie base por su id sin autor
  happy: sounds/happy.ogg
  step: sounds/step.ogg
```

Un sonido suena cuando uno de los clips de la especie lo marca en un tick, en los `extras` glTF de la animación, junto
a los demás extras del clip:

```json
{ "name": "anim_02",
  "extras": { "id": 2, "ticksPerSecond": 20, "tickCount": 16, "frameCount": 16, "endsInLoop": true,
              "loops": [{ "firstTick": 0, "lastTick": 15, "count": 255 }],
              "sounds": [{ "tick": 3, "sound": "step" }, { "tick": 11, "sound": "step" }] } }
```

Un tick es un fotograma del clip (una clave por tick). Los bancos del original se siguen alcanzando por número,
`{ "tick": 3, "bank": 1, "sound": 12 }`, como hacen los clips de las especies base. Un clip que la especie no
tiene (contento, regañado...) lo hace una copia del más cercano que tiene
([la lista de clips](new-species.md#3-el-modelo-modelglb)), con las marcas de ese clip y, en su primer tick, los
sonidos que la tabla de abajo da al clip que falta y que la copia aún no suena: una copia en lugar del gesto contento
sigue diciendo `happy`.

| Clave | Banco | El original lo toca en | Valor |
|---|---|---|---|
| `sleep` | voz | tumbarse a dormir (clip 9), con sueño (17) | 48 |
| `happy` | voz | contento (5), animando (11), la pose de victoria (42) | 49 |
| `scolded` | voz | al ser regañado (12), triste (7) | 50 |
| `refuse` | voz | negarse (13) | 51 |
| `complain` | voz | con hambre (15), con ganas de ir al baño (16), agachado para hacer caca (10), triste (7) | 52 |
| `cry` | cuerpo | la pose de victoria (42), animando (11) | 53 |
| `charge` | cuerpo | la preparación de una técnica, caer en combate (43) | 54 |
| `attack` | cuerpo | el golpe de una técnica, un golpe recibido (40) | 55 |
| `step` | común | andar y correr (2, 3, 4, 35, 36) | 96 |
| `eat` | común | comer (8) | 97 |
| `hit` | común | un golpe recibido (40, 41) | 98 |
| `fall` | común | caer (43) | 99 |
| `poop` | común | agacharse para hacer caca (10) | 100 |

La voz es el slot de voz del compañero (3) y los sonidos de cuerpo el slot de la especie de la propia entidad (4: el
del compañero, el de un enemigo en combate, el de un aliado del cooperativo). Un sonido común es igual para todas las
especies base, elegido del banco común del juego. Lo que suena, en orden:

1. el archivo propio de la especie para esa clave;
2. el sonido de la especie a la que se parece (`like`), del banco de voz o de cuerpo de esa especie;
3. el genérico: para una voz, el banco de voz que el original da a toda especie sin uno propio; para un sonido de
   cuerpo, el banco de cuerpo de esa misma especie; para un sonido común, el del banco común (un paso toca
   `bank: 1, sound: 16`).

Así una especie nunca se queda en silencio donde el original hace un sonido. Las especies base conservan sus bancos tal
cual.

**Límites.** Ogg Opus, mono o estéreo, como mucho 1 MB y 10 segundos por archivo, grabado a 8–48 kHz (la frecuencia de
su cabecera Opus; suena a su propio tono). Los nombres de archivo usan `a-z`, `0-9`, `_` y `/`. Sirve cualquier
codificador que escriba Ogg Opus, por ejemplo `ffmpeg -i happy.wav -c:a libopus -b:a 48k sounds/happy.ogg`. Los
sonidos tienen que ser obra tuya.

El launcher rechaza un zip cuyo `sounds` rompe estas reglas (`sounds.<clave>:missing`, `not-ogg`, `bad-name`,
`not-opus`, `too-big`, `too-long`, `bad-rate`, `unknown`). Una carpeta instalada a mano carga igual: el juego deja fuera
el sonido malo, toca el siguiente de la lista y lo anota en el informe de carga (`species_sound`). Una clave
desconocida en `sounds`, o un `like` que no es un id sin autor, es un error de `species.yaml`: la especie se deja fuera.

El motor convierte los archivos en un banco de sonidos, `digimon/<autor>/<nombre>/bank_meta`, que suena por los mismos
slots que los bancos del original ([audio](../architecture/audio.md#64-los-efectos-en-detalle)).

## Especialidades y remate

`specialties:` lista de una a tres especialidades (0 fuego, 1 combate, 2 aire, 3 tierra, 4 hielo, 5 máquina, 6
suciedad, o una que añada un ruleset de la 7 en adelante); la primera es de la que aprende técnicas al evolucionar. Sin
ella la especie tiene fuego (0), como antes.

`finisher:` le da a la especie su propio remate. Su paquete añade el movimiento `<autor>:<nombre>_finisher` tras los
`moves` de la especie (cuenta para los 16) y lo nombra con `finisher:` en `text/<idioma>.yaml` (el del inglés, si no
el nombre de la especie, en un idioma que no lo pone):

```yaml
finisher:
  power: 240               # o uno por nivel, { 4: 240, 5: 360 }, para que una línea comparta el bloque
  effect: blaze_blast      # el movimiento cuyo efecto reproduce; el suyo, effect/<id>/, si no se pone
  special: 3               # su especialidad; la primera de la especie si no se pone
  area: false              # true golpea a todos los enemigos a su alcance
  dodgeable: false         # true tira su acierto como el de una técnica; si no, un remate acierta siempre
```

`accuracy`, `status`, `status_chance`, `distance`, `iframes` y `mp_cost` también son opcionales y valen lo más común
en los remates base (100, 0, 0, 360000, 1, 40). El remate va a la casilla de remate cuando el compañero evoluciona a la
especie, como un remate base ([combate](../modules/game/battle.md#remates-de-paquete)). Un huevo no tiene.

## Instalar

La pestaña **Especies** del launcher instala un zip (con la carpeta en su raíz, o la carpeta misma), activa y
desactiva especies, las ordena y las quita. Las guarda en `<data>/species/<id>/` con un `load_order.yaml`, y arranca
el juego con `--species <data>/species`. El juego también se puede arrancar a mano con `--species <carpeta>`.
`dwx validate` lee igual las carpetas `species/<id>/` que trae un paquete y dice por qué el juego dejaría fuera cada
una ([dwx validate](../architecture/assets-pipeline.md#dwx-validate)).

## Cuando falta algo

Cada especie es opcional y se puede quitar sin romper una partida (plan D11). Al arrancar, el juego escribe el informe
de carga (`--load-report`, el `<datos>/load_report.yaml` del launcher), que la pestaña del launcher muestra; cada tipo de
referencia y su plan B está en [Contenido opcional](../architecture/optional-content.md):

| Falta | Qué hace el juego | Tipo de nota |
|---|---|---|
| Una carpeta que no se lee, o una especie que `requires` | La especie se deja fuera | `disabled` |
| El bebé de un huevo | El huevo se deja fuera de la caja de huevos | `disabled` |
| Un extremo de una arista | La arista se deja fuera | `pruned` |
| La misma arista declarada dos veces, distinta | Gana la posterior | `conflict` |
| La especie del compañero guardado | El compañero juega como la última forma instalada de su línea, y la partida guarda la especie para cuando vuelva | `fallback` |
| Un archivo de sonido, o la especie a la que se parece (`like`) | Suena el siguiente sonido de la lista: el prestado y luego el genérico | `fallback` |
| El icono | La celda toma prestado el icono de la especie junto a la que está | — |

Una forma criada de una especie quitada se queda en la partida tal cual y vuelve a contar cuando la especie vuelve.
