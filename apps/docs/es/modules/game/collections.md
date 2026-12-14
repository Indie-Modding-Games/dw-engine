# collections

Las reglas de las colecciones (`dwe::game::collections`, capa `game`): las condiciones de premio de las medallas que
añaden los paquetes, y las copas tal como las lee la lista de copas, con sus reglas de inscripción, días, estandarte y
partida de curling. Depende de `core` y `assets` y no dibuja nada: la sesión entrega las medallas y guarda en la
partida lo que añaden los paquetes, el juego muestra la pantalla de colecciones. Lo que escribe quien hace mods está en
[medallas, copas y cartas](../../modding/collections.md).

## Premios de medallas

`parseAwardConditions` lee la lista `award` de una medalla; `awardHolds` la comprueba contra `AwardFacts`, que la
sesión implementa sobre la partida (`session::MedalAwardFacts`). Una lista se cumple cuando se cumplen todas sus
condiciones; una lista vacía nunca. Las medallas base mantienen las condiciones del ruleset
(`game::story::checkMedalConditions`) y sus disparadores de historia; `session::TableMedals` solo entrega las medallas
que llevan lista de premio, y guarda una medalla de paquete por id en la sección `collections` de la partida
(`session::CollectionRecord`). Una partida sin esa sección carga sin ninguna.

## Copas

`parseCupDefinitions` lee el `data/tournaments` compuesto: las copas base como antes más las claves opcionales `entry`,
`days`, `banner`, `arena`, `rivals`, `game` y `curling`. `admits` dice si un compañero (etapa, atributo, primera
especialidad, especie) puede inscribirse; `listCups` lista las copas para un filtro (todas, hoy, sin ganar, añadidas,
curling) con su marca de victoria y si se celebran hoy o mañana. La victoria de una copa base sigue siendo su
disparador de historia; la de una copa de paquete se guarda por id. `entryRefusal` es la respuesta del mostrador a una
elección (`CupRefusal`: copa base, sin pista para una copa de curling, no se celebra hoy, sin compañero, no admitido) y
`refusalKey` su frase; `strengthCupOf` es la copa base de la que una copa de paquete toma la fuerza de los rivales y
las victorias necesarias (la primera copa base de su grado).

## La pantalla de colecciones

`apps/game/src/collections`: `CollectionViews` publica la cuadrícula de medallas y la lista de copas mientras se ve la
pantalla `collections` (ajustes `collections.medal.<n>.*` y `collections.cup.<n>.*`), y vuelve a listar las copas
cuando la pantalla informa de otro filtro (`collections.cup_filter`). La pantalla se abre desde la página de medallas
del menú de pausa; esa página se queda como estaba. En el mostrador de la arena, el calendario muestra la tecla de pestaña siguiente bajo la cuadrícula cuando un paquete
añade copas (`tournament_schedule.pack_cups`), y `CounterCupList` la abre en la página
de copas en modo mostrador (argumento `counter`): confirmar envía `collections_enter_cup`, el rechazo del mostrador se
publica como `collections.notice` (subiendo `collections.notice_count`), y una copa admitida cierra el calendario y pasa
a `StoryTournament::startAdded`, que la juega con `TournamentRun::begin` con el id de la copa.

La ficha de la medalla informa `collections.medal` con la medalla base conseguida bajo el cursor; `MenuFigures` dibuja
entonces el `MedalFigure` del menú de pausa en `/runtime/medal-figure`, que la ficha pone sobre su caja de imagen como
hace la página clásica de medallas.

## Copas de curling

`CurlingCupRun` (`CollectionsCurlingCup.hpp`) lleva la tabla de una copa de curling según sus reglas `curling`: el
rival y la partida que tocan, el marcador de cada partida (`matchOver`), los encuentros sorteados entre los demás
equipos en una liga (`settleOthers`, repartidos entre las rondas del jugador), `over`, `won` y la clasificación
ordenada (`standings`). `apps/game/src/curling/cup/CurlingCupRunner` la juega: el mostrador encola una copa de curling
admitida, el runner lleva al jugador a frzl17 con la partida de la historia en espera (la variable 113 se guarda y se
restaura), empieza cada partida con `CurlingScreen::startCup` (`CurlingAdapter::beginCup`, sin escribir en la
historia), muestra la tabla en el HUD de curling (ajustes `curling_cup.*`) y devuelve al jugador al mapa del
mostrador, marcando la copa ganada y dando sus medallas si gana.
