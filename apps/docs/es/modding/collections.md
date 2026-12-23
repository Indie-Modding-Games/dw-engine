# Medallas, copas y cartas

Un paquete puede añadir medallas y copas a las colecciones del juego y darle a una carta su propio nombre e icono. Todo
es dato: entradas en `data/medals`, `data/tournaments` y `data/cards`, compuestas entrada a entrada como las otras
tablas ([paquetes e ids](packs.md)). Las medallas, copas y cartas base siguen funcionando exactamente igual.

## Medallas

Un paquete añade una medalla a `data/medals` con un id `<id del paquete>:<nombre>` y sin `index` (lo numera el motor).
Necesita `name` y hasta tres líneas de `description` (claves de texto o texto), y puede llevar `picture` (un id de
asset de imagen que muestra la cuadrícula de medallas) y una lista `award`:

```yaml
medals:
- id: "my_pack:veteran"
  name: "my_pack.medal.veteran"
  description: ["my_pack.medal.veteran.1", "my_pack.medal.veteran.2", ""]
  picture: "texture/my_pack/veteran"
  award:
  - kind: tamer_level
    at_least: 5
  - kind: cups_won
    cups: ["grade_c", "my_pack:fire_cup"]
```

Una medalla secreta lleva `hidden: true` y puede llevar una `hint` (clave de texto o texto llano): hasta conseguirla,
la pantalla de colecciones la llama `???`, muestra solo la pista en lugar de sus líneas y ninguna fila de condiciones.

Una medalla de una opción del motor lleva `option` (el ajuste de la opción, como `poop_cleanup`): mientras esa opción
está apagada, la medalla no aparece en la pantalla de colecciones y nunca se da, así que el juego queda igual que sin la
opción. La medalla `game:master_carer` del paquete la usa.

Una medalla puede subir `tiers` (hasta cuatro, de menor a mayor) sobre la cuenta de su primera condición, que sigue
contando pasada su meta:

```yaml
  tiers:
    - {id: bronze, at: 10, tint: "#c08040"}
    - {id: silver, at: 50, tint: "#d0d8e0"}
    - {id: gold, at: 100, tint: "#f0c040"}
```

Cada nivel alcanzado muestra su propio aviso (`collections.tier_reached.<id>`) y se guarda en la partida por id de
medalla; una partida de antes de los niveles no tiene ninguno y se pone al día en la siguiente comprobación. La
ficha muestra una barra por nivel (`collections.tier.<id>`) en lugar de las filas de condiciones, y la imagen de una
medalla conseguida toma el `tint` del nivel más alto. Los textos base nombran bronce, plata y oro; un paquete con
otros ids trae los dos textos.

Se tienen que cumplir todas las condiciones de la lista; el campo las comprueba como las medallas base y muestra el
mismo aviso. Una medalla de paquete se guarda por id (la sección `collections` de la partida), así que una partida
hecha antes del paquete carga bien. Las medallas base mantienen las condiciones del ruleset
(`rules/<id>/medals.yaml`) y sus disparadores de historia.

### Condiciones de premio

| `kind` | Claves | Se cumple cuando |
|---|---|---|
| `moves_learned`, `species_raised`, `cards_held` | `first`, `end`, `at_least` | `at_least` de los números en [first, end) están aprendidos, criados o en posesión; todos sin `at_least`; `end` por defecto es la cuenta del ruleset |
| `stats` | `at_least` o `exactly`: `{hp, mp, offense, defense, speed, brain}` | cada estadística dada pasa la prueba |
| `money`, `year`, `fish_caught`, `cups_won_count`, `tamer_level`, `medals_held`, `carer_level`, `duel_cards` | `at_least` o `exactly` | el número pasa la prueba (`carer_level`: el nivel de cuidador, 1 el primero, 0 con la limpieza de cacas apagada; `duel_cards`: las cartas de duelo distintas, 0 sin los sobres de cartas) |
| `story_variable` | `variable`, `at_least` o `exactly` | la variable de historia pasa la prueba |
| `story_trigger` | `trigger` | el disparador de historia está activo |
| `cups_won` | `cups` | se ganaron todas las copas de la lista |
| `game_cleared` | ninguna | se vio el final de la historia |
| `difficulty` | `is` | la partida se juega en esa dificultad (`easy`, `normal`, `hard`) |

## Copas

Un paquete añade una copa a `data/tournaments` con un id `<id del paquete>:<nombre>`, un `name` y un `grade`, y puede
añadir:

```yaml
tournaments:
- id: "my_pack:fire_cup"
  name: "my_pack.cup.fire"
  grade: "C"
  entry:                       # cada lista dada debe admitir al compañero; vacía o ausente admite a cualquiera
    stages: [rookie, champion] # in_training, rookie, champion, ultimate, mega
    attributes: [vaccine]      # free, data, vaccine, virus
    specialties: [fire]        # fire, battle, air, earth, ice, mech, filth (la primera de la especie)
    species: ["my_pack:ember"]
  days: [1, 2, 15]             # días del ciclo del calendario, o `every`
  banner: "texture/my_pack/fire_cup"
  arena: "model/stddat/e_togi"   # una de las arenas del ruleset por id de modelo
  rivals: ["my_pack:ember"]
- id: "my_pack:rink_cup"
  name: "my_pack.cup.rink"
  grade: "B"
  game: curling                # battle (por defecto) o curling
  curling: { mode: free_for_all, teams: 4, rivals: [] }   # singles, doubles o free_for_all; de 2 a 4 equipos
  days: every
```

La victoria en una copa de paquete se guarda por id. `rivals` son ids de especie; sin ellos los rivales salen de los
residentes de la ciudad como en una copa base. `arena` nombra una de las arenas del ruleset
(`rules/<ruleset>/tournament.yaml`) por su id de modelo; si no existe se registra un aviso y se usa la arena de la
ciudad. Las copas base mantienen sus participantes de los scripts de la arena, su calendario y sus disparadores de
victoria; un paquete aún puede renombrar una escribiendo su id.

### Inscribirse en una copa

Cuando un paquete añade copas, el calendario del mostrador de la arena muestra un recuadro bajo su cuadrícula con la
tecla de pestaña siguiente, con el estilo del calendario en cada aspecto; sin copas de paquete el calendario es el del
original. Abre la pantalla de colecciones en su página de copas, con las copas añadidas, y confirmar inscribe
en la que está bajo el cursor; el calendario se oculta mientras está abierta y vuelve al cerrarla. El mostrador comprueba la copa contra el día y el compañero: una copa base, una copa que
no se celebra hoy, la falta de compañero o un compañero que sus reglas `entry` no admiten dejan la frase del mostrador
en la ficha de la copa. Una copa admitida se juega al momento, como una copa base en su día: el cuadro con el
estandarte de la copa, sus rivales y su arena, con tantas victorias como una copa base del mismo grado. Ganarla la
marca como ganada por id, y las medallas cuyo `cups_won` la nombra se conceden en el siguiente paso libre. Una copa
inscrita así no toca la inscripción de la historia (disparador 37) ni su variable de resultado, así que los scripts de
las copas base no ven nada; a un compañero ya inscrito en una copa base el mostrador le contesta como siempre.

### Copas de curling

Una copa con `game: curling` se inscribe en el mismo mostrador y se juega en la pista de curling con la partida del
original (las reglas, las piedras y los controles de [curling](../modules/game/curling.md)). Cuando el mostrador la
acepta, el jugador va a la pista (frzl17) y juega una partida por encuentro; en cada partida se ve un panel pequeño
con el nombre de la copa, el número de partida y su marca, y al terminarla la tabla entera se ve unos segundos con el
siguiente rival o el resultado. Luego empieza la siguiente partida, o el jugador vuelve al mapa del mostrador de la
arena. `curling.mode` dice cómo se juega la copa:

- `singles`: una partida contra cada rival por turno (`teams` - 1); la primera partida perdida termina la copa. Con
  `teams: 2` es una partida rápida: un solo juego, se gane o se pierda.
- `doubles`: cada encuentro son dos partidas y lo decide la suma de puntos; el primer encuentro perdido termina la
  copa.
- `free_for_all`: una liga. El jugador se enfrenta una vez a cada equipo y los encuentros entre los demás se sortean
  según avanzan sus rondas; la tabla ordena por encuentros ganados y luego por puntos, y la copa solo se gana en
  lo más alto.

Una copa de curling ganada queda marcada por id y da sus medallas como una copa de combate. Una partida de copa nunca
escribe las variables de curling de la historia, así que la partida del rival, su medalla y su reclutamiento quedan
como estaban; la partida propia de la pista empieza como antes cuando no hay copa en curso. El rival en el hielo es el
del original (Penguinmon para los rivales impares, MetalMamemon para los pares).

## Cartas

Una carta puede llevar su propio `name` (clave de texto o texto, que la tienda de cartas muestra en lugar del nombre
de la especie) e `icon` (un id de asset de imagen para la lista de cartas, en lugar de la celda de la hoja compartida).
La imagen grande de una carta es el asset `card/<index>`: un paquete la sustituye trayendo su propio archivo con ese
id. El número de cartas no cambia.

## La pantalla de colecciones

En la página de medallas del menú de pausa, la tecla de pestaña siguiente (o el aviso) abre la pantalla de
colecciones. Su página de medallas muestra todas las medallas en cuadrícula, conseguidas u oscuras, con la imagen, el
nombre y las líneas de la que está bajo el cursor; una pequeña marca dorada distingue una medalla de paquete de una
base. Una medalla base conseguida gira en 3D en la ficha, como en la página clásica de medallas; una medalla de
paquete muestra su imagen. Su página de copas lista todas las copas con una estrella en las ganadas, cuándo se celebran (hoy o mañana) y una
ficha de reglas: estandarte, reglas de inscripción, la partida de curling y si el compañero puede inscribirse ahora.
Izquierda y derecha cambian el filtro (todas, hoy, sin ganar, añadidas, curling); la tecla de cancelar la cierra. La página clásica de
medallas se queda como está.

La ficha de una medalla con lista `award` muestra además cuánto le falta a cada condición, desde el juego
(`collections.medal.<n>.progress`, `tipo=hecho/meta` separados por comas): una sola condición como fila con su cuenta
y una barra, varias como lista de verificación cuyas marcas se llenan al cumplirse cada una; una medalla conseguida
muestra todas las filas llenas y su etiqueta dice «Conseguida». Una condición de número cuenta hasta su `at_least`,
una de rango los números que se tienen, `stats` las estadísticas que pasan y `cups_won` las copas ganadas; las de sí o
no (`exactly`, un disparador, el final, la dificultad) son 0 o 1 de 1. Los nombres de las filas son las claves de texto
`collections.goal.<tipo>`. Las medallas base mantienen las condiciones del ruleset y no muestran filas.

Cada skin de la interfaz dibuja la pantalla con su propio aspecto, copiado de su página de medallas: la caja de borde
azul, las pestañas de carpeta y el título Medals Chart de la skin original, la caja azul marino con esquinas doradas de
la skin pixel, la caja azul noche de la skin devvago y el panel oscuro de la skin modern
(`ui/skins/<skin>/collections/`). Las skins modern y devvago no tienen pestaña de medallas, así que en ellas la
pantalla solo se abre desde el mostrador de la arena.

## Lo que aún no está

La pista solo tiene los dos rivales del original, así que `curling.rivals` se lee pero aún no se ve en el hielo. Una
medalla de paquete no tiene modelo propio, así que muestra su imagen en vez de girar.
