# card_duel

Las reglas del duelo de cartas (`dwe::game::card_duel`, capa `game`): las cartas, mazos y listas de la computadora del paquete de cartas, la máquina de turnos, la batalla, la evolución, los puntos y el lenguaje de efectos de las cartas de apoyo. No dibuja nada y depende de `core`, `assets` y `ruleset`. Los datos vienen del disco del juego de cartas del propio jugador, que dwx extrae a un paquete base; sin ese paquete todos los duelos quedan bloqueados y el motor no incluye datos de cartas.

## Datos del paquete

`loadCardDuelData(vfs)` lee tres documentos del paquete de cartas y no devuelve nada cuando el paquete no tiene `duel/cards`. Los nombres, los nombres de ataque y los textos de las cartas viven en `text/<idioma>/duel_cards` del paquete (claves `card_name.NNNN`, `card_attack_0.NNNN` a `card_attack_2.NNNN`, `card_text.NNNN`), como el texto de todo paquete base, y las reglas nunca los leen. El byte `compare` de una condición se lee entero.

### `duel/cards.yaml`

`cards:` es una lista. Cada carta tiene `id` (su número en el disco, desde 0), `kind` (`creature`, `option` o `evolve`) y `reward_rank` (0: nunca es premio).

| Campo | Tipos | Significado | Campo del disco |
|---|---|---|---|
| `specialty` | creature | 0 a 4 | nibble alto de `attr` (+0x1A) |
| `level` | creature | 0 primero, 1 armadura, 2 segundo, 3 tercero | nibble bajo de `attr` |
| `evolve_cost` | creature | puntos para evolucionar a ella | `dpCost` (+0x1B) |
| `point_value` | creature | puntos que da en una casilla de puntos | `dpBonus` (+0x1C) |
| `hp` | creature | | `hp` (+0x1E) |
| `attacks` | creature | los tres poderes de ataque (círculo, triángulo, equis) | `attack[3].power` (+0x20) |
| `cross_effect` | creature | 0 a 15, lo que añade el ataque equis | `crossEffect` (+0xE4) |
| `support` | creature, option | el efecto de apoyo | ver abajo |
| `evolve_effect` | evolve | 0 a 7, el efecto de evolución | `effect` (+0x1A) |

`support` tiene `priority` (0: nunca corre; 1 a 3: el orden en que corre, 3 primero; criatura +0xE6, opción +0x8C), `conditions` (hasta 2) y `actions` (hasta 3). Solo se listan las entradas activas del disco (su primer byte no es 0).

- Una condición: `operands` (6 pares `[source, value]`), `ops` (4 números) y `compare`. Disco: `SupportCondition`, 0x20 bytes en +0x74 (criatura) o +0x1C (opción): `active, lhs[6], rhs[6], cmp, ops[4]`; `lhs` es la fuente y `rhs` el valor.
- Una acción: `kind`, `operands` (3 pares) y `ops` (2 números). Disco: `SupportAction`, 0x10 bytes en +0xB4 (criatura) o +0x5C (opción): `active, kind, lhs[3], rhs[3], ops[2]`.

### `duel/decks.yaml`

`decks:` es una lista de los mazos predefinidos del disco: `id` (su índice), `cards` (30 ids de carta), `cpu_style` (`place`, `attack`, `redraw`, `support`, 0 a 3 cada uno: `cpuStyle[4]` en +0x64), `stage` (+0x6A), `stage_arg` (+0x69), `prize_pack` (+0x6B) y `partner_armor` (+0x6D).

### `duel/ai.yaml`

Los ids de carta que busca la computadora, como los lista el ejecutable (`kaw_card_queries.c`): `voiding_cards` (`KAW_VOIDING_CARDS`), `pile_effect_cards` (`KAW_PILE_EFFECT_CARDS`), `revive_cards` (`KAW_REVIVE_CARDS`) y `recovery_cards` (`KAW_RECOVERY_CARDS`), cada una solo hasta la cantidad que revisa el código. `pile_effect_min_discard` (opcional) es una lista de `[carta, cantidad]`: la computadora juega esa carta de efecto de pila solo con al menos `cantidad` cartas en su pila de descarte (`KAW_isPileEffectCard`).

`makeCardDuelData` comprueba que cada mazo y lista nombre cartas conocidas.

## El duelo

`Duel::start(data, setup)` prepara a los dos jugadores a partir de `DuelSetup` (semilla, `DuelRules`, las 30 cartas de cada lado, el estilo de la computadora y las cartas compañeras, y un primer jugador opcional), baraja los dos mazos y juega hasta la primera decisión. `apply(move)` toma una jugada legal (`legalMoves()`), sigue hasta la siguiente decisión y devuelve los eventos para que la pantalla los reproduzca; una jugada que no es legal se rechaza y no cambia nada. `pending()` dice de quién es la decisión y de qué tipo. El motor confirma cada jugada: las confirmaciones y el deshacer son de la pantalla.

Los números aleatorios del duelo salen solo de la semilla (`ruleset::Random`), así que la semilla, los mazos y la lista de jugadas (`moves()`) repiten el mismo duelo (`Duel::replay`). Un jugador de la computadora elige con un flujo aleatorio propio, así que la repetición solo necesita las jugadas.

`DuelRules` guarda los números que fija el disco: 8 casillas de puntos, 3 victorias, un total de puntos con tope de 90, estadísticas con tope de 9990, y 600 y 300 pasadas de barajado (apertura y efectos).

| Regla | Origen |
|---|---|
| Primer jugador: al azar (o el que da el setup); luego cada mazo se baraja con 600 pasadas, primero el jugador 0 | `initDuelState`, `KAW_runVersusIntro` |
| Barajado: `passes` rondas sobre las casillas llenas del final del mazo, cada una cambiada con otra de ellas al azar | `shuffleOnlineDeck` |

## Zonas

Las cartas de un jugador son sus posiciones de mazo 0 a 29 (el disco contaba 0 a 59 y tomaba `% 30`).

| Zona | Regla | Origen |
|---|---|---|
| Mazo y pila de descarte | la cima es la primera casilla llena; una carta puesta encima llena la última casilla vacía, y una carta que ya está se rechaza | `drawOnlineDeckCard`, `returnCardToOnlineDeck`, `discardCardToOfflineDeck` |
| Mano (4) | una carta robada llena la primera casilla libre; robar de nuevo descarta la mano desde la casilla más baja y roba hasta 4 | `KAW_drawCardToHand`, `KAW_redrawHand` |
| Casillas de puntos (8) | una carta cargada va encima; el total de los valores de puntos de las cartas, con tope de 90 | `KAW_chargeDpCard`, la suma de puntos de `card_zones.c` |
| Pila de criaturas (3) | se llena desde abajo; la criatura activa es la de arriba | la colocación de la criatura activa de `card_zones.c` |
| Carta jugada | una por jugador; recuerda su casilla de la mano para que cancelar la devuelva ahí | `KAW_playCardFromHand`, `KAW_playOnlineDeckTop`, `KAW_returnPlayedCard` |

Colocar una criatura pone sus PV y ataques en `(valor >> shift) / 10 * 10`, donde `shift` es la penalización menos 1 (al menos 0). Colocar desde la mano pone la penalización en el nivel de la carta (`KAW_setStatPenalty`), así que una carta de tercer nivel colocada directamente queda a un cuarto; una evolución normal mantiene la penalización y una carta de evolución la vuelve 0.

## Pasos del turno

El turno del bucle del duelo (`duel.c`), decisión por decisión:

| Paso | Regla |
|---|---|
| Inicio (1, 2) | se borran las dos elecciones de ataque; el jugador del turno roba hasta 4 |
| Revisión de mano (3) | sin criatura activa y sin carta de criatura en la mano, el jugador roba de nuevo; con el mazo vacío pierde (`NoCreatures`) |
| Robar de nuevo (4 a 6) | mientras el mazo tenga cartas: `Redraw` (y otra vez la revisión de mano) o `KeepHand` |
| Colocar (8, 9) | sin criatura activa: `Place` con una carta de criatura de la mano |
| Puntos (11 a 13) | con una carta de criatura en la mano y una casilla de puntos libre: `ChargePoints` o `Skip` |
| Carta de evolución (14 a 18) | con una carta de evolución en la mano: `PlayEvolveCard` o `Skip`; ver Evolución |
| Evolución (19 a 21) | mientras una carta de la mano sea un objetivo válido: `Evolve` (gasta los puntos y el paso se ofrece de nuevo) o `Skip` |
| Inicio de la batalla (23) | la criatura del jugador del turno ya combatió; sin criatura rival el turno termina |
| Ataques (24, 25) | los dos jugadores eligen (`Attack` 0 círculo, 1 triángulo, 2 cruz), en cualquier orden |
| Apoyos (26 a 31) | el defensor y luego el atacante: `Support` con una carta de la mano que no sea de evolución, `SupportFromDeck` (la cima del mazo, sea cual sea) o `Skip`; se salta cuando la mano y el mazo están vacíos |
| Batalla (32 a 35) | `KAW_resolveBattle`; luego los PV de ambos pasan a ser el resultado de la batalla y se revisan los K.O. |
| Fin del duelo (36) | el ganador tiene las victorias necesarias, o el perdedor no tiene criatura en el campo, en la mano ni en el mazo |
| Fin del turno (37) | los ataques mostrados vuelven a los de base, las dos cartas jugadas van a las pilas de descarte y empieza el turno del otro jugador |

## Evolución

La revisión del objetivo de evolución de `kaw_battle_sim.c`: el objetivo es una carta de criatura de la mano y hay criatura activa. Sin carta de evolución en juego: la activa no es de nivel armadura, el objetivo tiene la misma especialidad y el nivel siguiente (una activa de primer nivel cuenta como nivel 1, así que el siguiente es el segundo nivel) y los puntos cubren su coste. Con una carta de evolución:

| Efecto | Objetivo | Después (`duel.c` paso 18) |
|---|---|---|
| 0 más puntos | no desde armadura; el nivel siguiente; los puntos + 20 cubren el coste; cualquier especialidad | se coloca encima, se gastan los puntos |
| 1 saltar nivel | desde el primer nivel; misma especialidad; tercer nivel; los puntos cubren el coste | se coloca encima, se gastan los puntos |
| 2 gratis | no desde armadura; sin penalización; misma especialidad; el nivel siguiente | se coloca encima, se conservan los puntos |
| 3 mismo nivel | el mismo nivel; los puntos cubren el coste; cualquier especialidad | reemplaza a la activa, se gastan los puntos |
| 4 involución | no armadura y una criatura debajo | sin objetivo: la activa se va, la de abajo vuelve sin penalización y con el doble de PV; luego la batalla (paso 16) |
| 5 siempre | cualquier carta de criatura | toda la pila se va, se coloca, se conservan los puntos |
| 6 subir de armadura | desde armadura; segundo nivel o más; misma especialidad; los puntos cubren el coste | reemplaza a la activa, se gastan los puntos |
| 7 bajar de armadura | desde armadura | sin objetivo; luego la batalla (paso 16) |

Toda carta de evolución vuelve 0 la penalización. Una carta de evolución con la que ninguna regla puede funcionar se descarta y sigue el paso de evolución normal (la revisión de cualquier evolución de `kaw_battle_sim.c`). En el objetivo el jugador puede `Evolve`, `Skip` (la carta se descarta y empieza la batalla, como hace la computadora) o `CancelEvolveCard` (la carta vuelve a su casilla de la mano).

## Lenguaje de efectos

Un efecto de apoyo (`KAW_runSupportEffect`) ejecuta sus acciones solo cuando se cumplen todas las condiciones: `(v0 op0 v1 op1 v2) compare (v3 op2 v4 op3 v5)`. El valor de una acción es `(v2 op1 v1) op0 v0`. Operaciones (`KAW_calcSupportValue`): `+` y `*` con tope de 9990, `-` con piso en 0, `/` da 0 si un lado es 0 y si no el cociente redondeado hacia abajo a decenas y al menos 10. Comparaciones (`KAW_compareSupportValues`): `<`, `<=`, `>`, `>=`, `!=`, `==`.

Una carta tiene ese byte sin poner (255), y en el original su condición nunca se cumple: la carta no hace nada aunque su texto diga para qué sirve. Aquí 255 se lee como `==` (`EffectCompare::Unset`) y la carta funciona. Cualquier otro byte fuera de los seis nunca se cumple.

Orígenes de operando (`KAW_getSupportOperand`), propio es el jugador de la carta: 0 constante, 1/2 especialidad, 3/4 PV antes de la batalla, 5 a 10 daño de círculo, triángulo y cruz, 11/12 cada ataque (para las acciones sobre todos los ataques), 13/14 nivel, 15/16 profundidad de evolución (1 con tres criaturas, 0 con dos cuya base no es de primer nivel, si no -1), 17/18 el ataque usado, 19 el tipo de apoyo del rival (0 criatura, 1 opción, -1 ninguno), 20 si el jugador de la carta defiende, 21/22 cartas en la mano, 23/24 cartas de puntos, 25 pila de descarte propia vacía, 26 el registro, 27/28 cartas en el mazo.

Acciones (`KAW_applySupportAction`); los tipos impares hasta 37, el 43 y el 50 apuntan al rival:

| Tipos | Acción |
|---|---|
| 0, 1 | fija la especialidad (valor mod 5) |
| 2, 3 | fija los PV |
| 4 a 9 | fija el daño de círculo, triángulo o cruz |
| 10, 11 | fija todos los ataques, cada uno con su valor calculado antes |
| 16, 17 | fuerza el ataque usado |
| 25 | fija el registro |
| 26, 27 | descarta cartas de la mano al azar |
| 28, 29 | descarta las cartas de apoyo de la mano |
| 30, 31 | devuelve cartas de la mano al azar al mazo |
| 32, 33 | pasa cartas del mazo a la pila de descarte |
| 34, 35 | devuelve cartas del descarte al mazo |
| 36, 37 | descarta cartas de puntos |
| 42, 43 | baraja el mazo (300 pasadas) |
| 44, 45 | anula el apoyo de criatura del rival, o todos sus apoyos |
| 46 | roba la primera carta compañera del mazo |
| 47 | pasa el ataque del rival al siguiente |
| 48 | revivir con el valor como PV |
| 49, 50 | roba cartas |
| 51, 52, 53 | comer, contraataque, primer ataque |

La previsión de la computadora juega la batalla en silencio: se aplican las acciones de registro y las marcas, no las acciones de cartas.

### Lo que dice una carta

El pack solo trae los textos de las cartas en el idioma del original. En los demás el juego escribe el efecto de una carta a partir de sus reglas: `sayEffect` (`CardEffectWords.hpp`) convierte el guion en frases, cada una una clave de `localization/<idioma>/card_effect` con sus números, colores, ataques y niveles, y `cardEffectTexts`, en la app, las junta como `duel_cards.card_text.<carta>`, la clave que las pantallas ya leen. Un texto que el pack sí trae gana, menos el inglés de las cartas de `duel/texts.yaml`.

`duel/texts.yaml`, en el pack propio del juego, enumera en `own_english` las cartas cuyo texto en inglés del disco dice otra cosa de lo que hace su efecto, o se deja una condición, un límite o una cantidad. El guion del efecto es igual al del disco, byte por byte, así que lo que está mal es el texto. Las condiciones que solo piden que haya las cartas que una acción se lleva no cuentan. Esas las escribe el juego también en inglés. Un pack por encima puede traer su propia lista.

- Una frase dice una acción entera, así que cada idioma ordena sus palabras a su manera. Lo que les pasa a los dos jugadores, y las cuentas que llevan varias acciones (cambiarse los PV, multiplicar por carta descartada), tienen su propia frase. También las cartas que el rival descarta y el jugador roba, para decir quién roba.
- La condición va delante. La que solo pide que haya las cartas que una acción se lleva no se dice: cuando la acción se lleva cartas del propio jugador es el precio del efecto y va delante en su lugar. La que mira las cartas del rival se dice cuando el efecto hace algo más que quitárselas, porque sin ellas no pasa nada de lo demás.
- Una carta de evolución tiene una sola frase, según su regla. La de quitar la armadura dice lo que hace hoy: la carta se va y empieza la batalla, con la misma criatura (ver Pendiente).
- Si a una carta le falta una frase en el idioma, o tiene una forma sin frase, la carta no tiene texto en ese idioma y sale entera en inglés: nunca dos idiomas en un mismo texto.

## Batalla

`KAW_resolveBattle`: se reinician los PV, el daño y las marcas de cada criatura. Los efectos se ejecutan por prioridad, 3, luego 2, luego 1; dentro de una prioridad por orden de casilla: las cartas de opción (primero el jugador del turno), las cartas de criatura jugadas como apoyo y luego los efectos de cruz. Un apoyo anulado no se ejecuta; una carta de evolución jugada como apoyo no hace nada; un efecto de cruz solo funciona con el ataque de cruz. Después:

1. Primer ataque: el defensor golpea primero cuando solo él tiene primer ataque; si ambos lo tienen, ninguno.
2. Contraataque: cuando solo el atacante contraataca, el orden se invierte; si ambos lo hacen, todos los ataques valen 0. La criatura que contraataca (ahora segunda) se queda con el daño del rival y el rival hace 0.
3. Choque: el daño del que golpea pasa a ser sus PV y sus PV pasan a 10 (con contraataque, ese daño pasa al rival que contraataca).
4. Comer cura al que golpea por el daño, como mucho los PV del rival, con tope de 9990.
5. Un defensor en 0 o menos no devuelve el golpe; si no, lo devuelve con las mismas reglas y el atacante tiene piso en 0.

Efectos de cruz (`KAW_applyCrossEffect`, prioridades `CROSS_EFFECT_ICONS`): 1 primer ataque, 2 a 4 anulan el círculo, triángulo o cruz del rival, 5 a 7 contraataque si el rival usó círculo, triángulo o cruz, 8 choque, 9 comer, 10 anula el apoyo de criatura del rival, 11 a 15 triplican el daño de cruz (tope 9990) contra la especialidad 0 a 4.

## K.O. y fin

`KAW_checkKnockout`, primero el jugador del turno y el rival solo si el jugador del turno no quedó K.O.: una criatura con 0 PV da una victoria a su rival. Con revivir vuelve con los PV de revivir salvo que esa victoria termine el duelo; si no, toda su pila va a la pila de descarte, de arriba hacia abajo.

## El duelista de la computadora

`DuelAi` (`CardDuelAi.hpp`) responde la decisión pendiente con una de sus jugadas legales. Juega las siete decisiones del original (las peticiones de `runCpuDecisionTask` en `main/duel/cpu_decision.c`, las funciones de `kawseg/cpu/`), y el `cpu_style` de cada mazo cambia sus ramas: colocar, atacar, robar de nuevo y apoyo, de 0 a 3 cada uno. Tiene su propio flujo aleatorio, así que las jugadas de un duelo se repiten sin él. Una jugada que las reglas rechazan pasa a ser pasar; sin pasar, la primera jugada legal (como hace el duelo cuando el estilo de colocar no da carta).

| Decisión | Fase | Fuente |
|---|---|---|
| Robar de nuevo | `Redraw` | `KAW_decideRedraw` (`kaw_cpu.c`) |
| Colocar | `Place` | la elección de colocar de `kaw_cpu_placement.c` |
| Carta de puntos | `ChargePoints` | el plan de mano de `kaw_cpu.c`, luego `KAW_chooseDpCard` (`kaw_cpu_placement.c`) |
| Carta de evolución | `PlayEvolveCard` | el plan de cartas de evolución en `kawseg/cpu/` |
| Objetivo de evolución | `EvolveTarget`, `Evolve` | la comprobación de objetivo de evolución en `kawseg/cpu/` |
| Ataque | `Attack` | `KAW_chooseAttack` (`kaw_cpu_attack.c`) |
| Carta de apoyo | `DefenderSupport`, `AttackerSupport` | `KAW_chooseSupportCard` (`kaw_cpu_attack.c`) |

**Previsión** (`KAW_simulateBattles`, `kaw_cpu.c`). Para cada uno de sus ataques (solo el elegido cuando ya eligió), cada una de sus casillas de apoyo (las cuatro de la mano sin cartas de evolución y la casilla 4: la carta ya jugada o ninguna), cada casilla del rival y cada ataque del rival, ejecuta una batalla silenciosa sobre una copia de la mesa y guarda los PV de ambos al terminar. Para esto la computadora lee la mano del rival, como en el original. El pronóstico de un ataque: *siempre gana* cuando todas las batallas dejan K.O. al rival, *puede perder* cuando alguna deja K.O. a la computadora sin K.O. del rival, y si no *seguro*. También suma los PV que conserva cada lado.

**Robar de nuevo.** Nunca con el mazo vacío. Sin criatura activa: sí sin criaturas en la mano; no con una de primer nivel; no cuando la mano tiene dos criaturas o más y una carta de evolución que puede usar (más puntos con 20 puntos y un segundo nivel en la mano; gratis con un segundo y un tercer nivel de una especialidad en el mazo; mismo nivel con 20 o 40 puntos y dos criaturas de ese nivel en la mano; siempre). Con criatura activa: no cuando encaja una carta de evolución (más puntos con el siguiente nivel en la mano; saltar nivel desde el primer nivel con un tercer nivel en la mano; gratis sin penalización y con el siguiente nivel de su especialidad en el mazo; mismo nivel con una criatura más fuerte de su nivel en la mano; siempre). Después, solo cuando al rival le falta una victoria y la computadora no tiene carta de recuperación (o el rival tiene una carta de anulación y su criatura anula el apoyo), y ninguna criatura de la mano está lista para evolucionar, decide el estilo. Estilo de robar: 0 roba mientras el mazo tenga al menos tres cartas por victoria que falta, 1 cuatro, 2 una vez de cada tres, 3 nunca sin criatura activa y siempre con una.

**Colocar.** Primero una carta de compañero. Si no, el nivel más bajo de la mano (el de armadura solo cuando es la única carta de ese nivel). Los estilos 0 y 1 reducen las cartas de ese nivel: en el primer nivel, más cartas de armadura de su especialidad en la mano, luego más cartas de su especialidad en el mazo, luego sin efecto de apoyo; en niveles altos, menos de su especialidad en el mazo, luego ninguna otra carta de su especialidad en la mano (este paso nunca reduce, como en el original), luego sin efecto de apoyo, luego el mayor coste de evolución. Un empate se resuelve al azar. El estilo 2 elige al azar y el 3 deja la primera criatura del duelo.

**Plan de mano.** Una vez por turno, antes de la carta de puntos (paso 11 del turno), cada criatura de la mano que está un nivel por encima de la activa (el primer nivel cuenta como el de armadura; el de armadura nunca evoluciona así) y es de la especialidad activa queda *lista* cuando los puntos cubren su coste o los puntos de otra criatura de la mano cubren lo que falta, y si no *corta*. Después cada carta de evolución de la mano se cruza con cada criatura de la mano (salvo que ya haya una criatura lista para el segundo nivel): más puntos con 20 puntos menos de coste; saltar nivel del primer nivel a un tercero de la misma especialidad; gratis sin penalización; mismo nivel cuando ya combatió y es más débil que la carta o está penalizada; involución con una pila evolucionada por debajo de 300 PV; siempre a un nivel mayor; armadura arriba y armadura abajo desde el nivel de armadura (armadura arriba a un segundo nivel por debajo de 300 PV o a un tercero). Un cruce deja la criatura lista con esa carta. Sin cruces, una copia sobrante de una carta de evolución queda marcada para tirarla. La computadora apunta a la última criatura lista, y si no a la última corta.

**Carta de puntos.** Los puntos que faltan: 50 (60 en el nivel de armadura) menos los puntos, o lo que necesita la criatura elegida; nada cuando no falta nada. De las criaturas de la mano con puntos (no la elegida), el estilo de colocar 0 se queda con los menos puntos que aún cubren lo que falta, luego los más puntos, luego una carta sola de su especialidad, luego el nivel activo, luego cartas con efecto de apoyo y luego una al azar; el estilo 1 no carga con una criatura de primer nivel y menos de dos criaturas en la mano, y luego menos puntos, especialidad sola, efecto de apoyo, más puntos, nivel activo y azar; el estilo 2 elige al azar; el estilo 3 no carga nada.

**Carta y objetivo de evolución.** Juega la primera carta de evolución marcada y evoluciona a la criatura elegida cuando encaja la regla de la carta jugada (más puntos: el siguiente nivel con 20 puntos más; saltar nivel: de primero a tercero de la misma especialidad con los puntos; gratis: sin penalización, el siguiente nivel de la misma especialidad; mismo nivel: el mismo nivel con los puntos; las demás siempre) o, sin carta, cuando los puntos cubren el coste. Si no encaja, pasa (y una carta de evolución sobre la mesa se descarta).

**Ataque.** Toma el único ataque que *siempre gana*; entre varios, una elección ponderada (círculo 2, triángulo 3, cruz 5). Si no, toma el único ataque *seguro*. Si no, salvo con estilo de ataque 2, la mitad de las veces el atacante toma el ataque que más PV le deja y el defensor el que menos PV deja al rival, cuando no hay dos ataques empatados en eso. Si no, una elección ponderada entre los ataques seguros, o cualquier ataque al azar.

**Carta de apoyo.** Cada casilla puntúa sus batallas con el ataque elegido contra la carta jugada del rival (o contra todas las casillas del rival cuando el rival no jugó nada): K.O., supervivencias, derrotas y los totales de PV. Con un K.O.: el único; si no, una carta de pila de descarte que deja K.O. (mientras el rival tenga mazo); si no, la que más PV propios deja entre las que dejan K.O.; si no, nada nuevo cuando la casilla jugada deja K.O.; si no, una al azar de las que dejan K.O. Con supervivencias, estilo de apoyo 0: una carta de pila de descarte que sobrevive, si no la que menos PV deja al rival, si no una superviviente al azar cuando al mazo le faltan dos cartas por victoria que falta (o a una victoria del final contra un rival sin ninguna), y si no la carta de arriba del mazo; estilo 1: más PV propios, luego menos PV del rival, luego una carta de anulación cuando la siguiente carta del rival es de recuperación o de pila de descarte; estilo 2 al azar. Cuando todas pierden: el estilo 0 prueba una carta de pila de descarte (salvo a una victoria del final), los menos PV del rival, la carta de arriba del mazo mientras el mazo tenga dos cartas por victoria que falta y luego una perdedora al azar; el estilo 1, los menos PV del rival y luego una carta de pila de descarte. Lo que queda elige al azar entre la carta de arriba del mazo, nada y las cuatro casillas de la mano. El estilo 3 no juega nada en estos casos.

**Habilidad.** `AiSkill.mistakePercent` es la probabilidad de que una decisión sea en su lugar una jugada legal al azar (sin devolver nunca una carta de evolución). `AiSkillTiers` tiene los tres niveles del diseño: 0 jugadas al azar, 1 un error de cada cuatro, 2 todas las decisiones por estilo. Las pruebas enfrentan el tercer nivel al primero: gana al menos 30 de 40 duelos (179 de 200 al medirlo).

## Arreglos del original

- Las acciones 28 y 29 perdían las cartas de apoyo descartadas (el disco descartaba la carta -1); aquí van a la pila de descarte.
- La acción 31 devolvía las cartas del rival al mazo propio del jugador de la carta; aquí vuelven al mazo del rival.
- La elección de apoyo de la computadora leía fuera de la mano (una quinta casilla de mano y un recorrido al azar fuera de su tabla de puntuación cuando todas las cartas pierden); aquí la casilla jugada no juega carta nueva y el recorrido da la vuelta.
- Tres filtros de apoyo de la computadora borraban la marca equivocada y no hacían nada (más PV propios entre las supervivientes, menos PV del rival entre las perdedoras); aquí filtran.
- El paso de más puntos de la carta de puntos saltaba la carta de la posición 0 del mazo, las puntuaciones de colocar contaban los efectos de apoyo desde memoria sin iniciar y una elección de apoyo que no respondía nada dejaba un resultado anterior (leído como carta); aquí no pasa nada de eso.

## Un duelo contra la computadora

`Match` (`CardDuelMatch.hpp`) junta un `Duel` y un `DuelAi`: el jugador decide un lado y la computadora juega el otro. `Match::start` baraja y deja jugar a la computadora hasta la primera decisión del jugador; `Match::play` toma una de las jugadas legales del jugador (`Match::moves`, solo las de su lado, también en la fase de ataque, donde el duelo lista las de ambos) y juega las de la computadora hasta la siguiente decisión del jugador. Cada jugada vuelve como un paso (la jugada, sus eventos y el duelo justo después), para que una pantalla los reproduzca en orden. La computadora saca sus propios números aparte de los del duelo, así que la misma semilla y las mismas jugadas repiten el mismo duelo. `concede` lo da por perdido.

## Armar un mazo

`CardDeck.hpp` dice qué puede llevar un mazo propio del jugador. Los números son datos: `parseCardDeckRules` lee `rules/<id>/card_deck.yaml` (esquema `ruleset_card_deck.schema.json`). `DeckRulebook` los une con el paquete de cartas y las cartas que tiene la partida.

- **¿Sirve para un duelo?** `check(deck)` devuelve lo primero que lo impide (`DeckFault`) con la carta y el número que la pantalla necesita para decirlo: copias que la partida no tiene o que el paquete no trae, más de 4 copias de una carta, cartas de más sobre 30, cartas que faltan, ninguna carta de criatura. Cualquier criatura se puede colocar en el campo desde la mano, sea del nivel que sea, así que basta una.
- **¿Cabe una más?** `checkAdd(deck, card)` rechaza una copia por encima del límite, por encima de las que se tienen o en un mazo lleno.
- **Sitios marcados.** Un mazo puede nombrar cartas que la partida vendió o que el paquete no trae. Se quedan en el mazo, `missing(deck, card)` las cuenta y le impiden ir a un duelo hasta que se quiten.
- **Completar los sitios libres.** `complete(deck)` nunca quita una carta, y el mismo mazo con las mismas cartas da siempre el mismo resultado. Añade de una en una a la clase más lejos de su parte (`auto`: los cuatro niveles, opciones y cartas de evolución). Entre las criaturas sigue los tipos del mazo, o los tipos con las cartas más fuertes que se tienen si aún no hay ninguno, y toma la más fuerte. Las opciones que piden otro tipo y las cartas de evolución que necesitan un plan van al final. Si ya no cabe nada, se queda corto.
- **Va bien con.** `pairs(deck, card)` da hasta 3 cartas de las que se tienen y por qué: de cuál evoluciona una criatura, a cuál evoluciona y opciones que piden su tipo o suben su ataque más fuerte; para una opción o una carta de evolución, las criaturas a las que sirve. Las que ya están en el mazo van primero.

### Los mazos de una partida

`DeckShelf` (`CardDeckShelf.hpp`) guarda hasta 3 mazos con su nombre y cuál está en uso; el que está en uso no se puede borrar. `packages/session: CardDecks` los guarda en la sección `card_decks`:

| Clave | Significado |
|---|---|
| `decks` | `name` (vacío si el jugador no le ha puesto nombre) y `cards`, pares de carta y copias |
| `in_use` | el mazo en uso, desde 0 |

Las cartas con las que se juegan los duelos siguen en `card_duel`, `deck`: `CardDecks::keep` escribe ahí el mazo en uso cuando sirve para un duelo, y deja las que había mientras no sirve. Una partida anterior a la sección tiene un solo mazo, el de sus duelos, en uso. Un juego anterior a la sección la deja de lado y juega los duelos con ese mismo mazo. Las dos secciones son de la partida propia de un invitado del cooperativo.

## Duelos dentro del juego

El `CardDuelAdapter` de la sesión (`packages/session`) lleva los duelos del dispensador de cartas: la práctica y tres niveles de entrenamiento.

| Pieza | Qué hace |
|---|---|
| Reglas (`rules/<id>/card_duel.yaml`) | La variable de respuesta, el mazo inicial que presta el dispensador, el rival de práctica y su nivel, y por nivel de entrenamiento un rango de mazos, un nivel de habilidad (0 al azar, 1 se equivoca una vez de cada cuatro, 2 según los estilos del mazo) y los bits que paga una victoria |
| Paquete de cartas | Se lee una vez de los paquetes montados (`loadCardDuelData`); sin él todos los duelos siguen bloqueados |
| Sección de guardado `card_duel` | Por partida: la colección (copias por carta, 99 como máximo), el mazo (30 cartas), duelos y victorias, si se ganó la práctica y las victorias de entrenamiento por nivel. Una partida de antes de los duelos se lee sin cartas |
| Rutina 265 | Propia del motor: la variable de operando dice el modo (0 práctica, 1 a 3 entrenamiento, 4 el constructor de mazos). Con el paquete de cartas abre la pantalla `CardDuel` y el guion espera; sin él responde 0 enseguida |
| Respuesta | Se escribe en la variable de resultado de las reglas: 0 sin paquete de cartas, 1 ganó, 2 perdió, 3 se fue, 4 se mostró el mazo |

El primer duelo o la primera vista del mazo presta el mazo inicial: sus 30 cartas entran en la colección de la partida y pasan a ser su mazo. Una partida cuyo mazo nombra cartas que el paquete no tiene (otra versión del disco) juega con el mazo inicial. Una victoria de entrenamiento paga los bits de su nivel; la práctica no paga nada.

## La pantalla del duelo

El juego muestra los duelos en el documento `card_duel` (`apps/game/src/card_duel/`), una sola pantalla para toda la partida que comparten el centro de cartas y la máquina de la tienda.

| Pieza | Qué hace |
|---|---|
| `CardDuelPlay` | Guarda un `Match`, las páginas, las opciones y la pregunta, y convierte cada botón en jugadas |
| `CardDuelChoices` | Dónde puede parar el cursor en esta etapa (una carta de la mano, un ataque, el mazo, el botón) y dónde está |
| `CardDuelQuestion` | La pregunta de sí o no sobre la mesa y su respuesta |
| `CardDuelPlan` | Qué puede hacer cada carta de la mano en esta etapa y adónde lleva el botón, probando las jugadas en una copia del duelo |
| `CardDuelPages` | Las páginas que se leen antes de la siguiente elección (lo que hizo la computadora, golpes, K.O., la etapa que empieza), cada una con el tablero como estaba |
| `CardDuelSight` | Todas las cartas a la vista, en el orden en que las pasa el panel de carta |
| `CardDuelPanel`, `CardDuelMenu` | La carta vista de cerca, que pasa a las demás, y el menú sobre el duelo |
| `CardDuelTable` | Un duelo o un mazo, con el panel y el menú encima |
| `CardDuelLook` | Las imágenes del paquete: arte, mesa, dorsos y retratos; lo que falta queda vacío |
| `CardDuelPresenter` | Publica la mesa como ajustes `card_duel.*`, vista desde el lado del jugador; el ataque de la computadora queda oculto hasta el combate, pasados los dos apoyos, como en el original (`renderAttackChoiceIcons`, paso 32) |
| `CardDuelScreen` | Enruta `card_duel_action`, publica tras cada una y guarda el resultado cuando se cierra un duelo |
| Documento `card_duel` | `table_view.lua` dibuja la mesa, `turn_view.lua` el curso del turno, `panels.lua` lo que los cubre y `card_face.lua` una carta; las skins solo cambian el acabado |

Un turno se ve en tres etapas, Preparación, Evolución y Batalla; los pasos sin nada que elegir se saltan y el botón lleva a la etapa siguiente. Pregunta antes si en la etapa aún queda una jugada.

| Tecla | Mando | Qué hace |
|---|---|---|
| Flechas | Stick izquierdo | Moverse entre las cartas, los ataques y el botón |
| Intro, Espacio | Sur | Jugar la carta, elegir el ataque, pulsar el botón, pasar la página |
| 1, 2, 3 | | Atacar con círculo, triángulo o cruz |
| D | L1 | Poner la carta en DP |
| C | R1 | Cambiar la mano |
| V | Oeste | Ver una carta, y con las flechas las demás que están a la vista |
| Esc | Back | Cerrar lo que esté abierto; si no, el menú del duelo |

El puntero hace lo mismo: un clic en una carta, un ataque, una pila o un botón.

Los ajustes (`side.0` es el jugador, `side.1` la computadora):

| Ajustes | Significado |
|---|---|
| `view`, `revision` | `closed`, `duel` o `deck`; un contador que sube con cada cambio |
| `stage`, `step`, `turn`, `round`, `result` | La etapa, el paso de las reglas dentro de ella, de quién es el turno, su número y cómo va el duelo |
| `choosing`, `spot`, `spot.slot` | Si el jugador elige ahora y dónde está el cursor |
| `button`, `goal` | Qué hace el botón (`next`, `attack`, `skip`, `blocked`) y qué viene después |
| `can_charge`, `can_redraw`, `can_draw_support` | Las jugadas con tecla propia |
| `notes`, `note.kind`, `note.side`, `note.card`, `note.value` | Las páginas que quedan y la que se ve |
| `ask`, `ask.yes`, `menu` | La pregunta y su cursor, y el cursor del menú (-1 cerrado) |
| `details`, `detail.*`, `detail.index`, `detail.count` | El panel de carta, su carta y su lugar entre las que están a la vista |
| `table`, `wins_needed` | La imagen de la mesa y las rondas que ganan el duelo |
| `side.<n>.hp`, `.hp_full`, `.hp_lost`, `.points`, `.wins`, `.deck`, `.discard`, `.hand`, `.choice`, `.first`, `.deck_id`, `.back`, `.portrait` | Los números de un lado, su ataque, si golpea primero, su mazo, su dorso y su retrato |
| `side.<n>.attack.<k>`, `.attack.<k>.change` | Lo que vale un ataque ahora y cuánto cambió respecto a la carta |
| `side.<n>.active.*`, `.discard_top.*`, `.played.*`, `.points_card.<i>.*`, `.below.<i>.*` | Sus cartas en la mesa (`points_card.count` y `below.count` dicen cuántas) |
| `hand.<i>.*`, más `.use`, `.useful`, `.charge`, `.evolvable`, `.divisor` | Una carta de la mano y lo que puede hacer ahora |
| `deck.<i>.*`, `cursor` | El mazo mostrado carta por carta |

Los campos propios de una carta son `card` (su id, -1 si no hay), `kind`, `picture`, `level`, `specialty`, `hp`, `points`, `cost`, `attack.<k>`, `cross` y `effect`. Los nombres y textos vienen del texto `duel_cards` del paquete.

Las imágenes son del paquete: la ilustración `duel/art/full/NNN`, si no la del disco `duel/art/large/NNN`, si no un marco simple. El mazo del rival elige la mesa, el dorso y el retrato en [`duel/seats`](../../formats/card-duel.md#el-aspecto-de-la-mesa); sin ellos la mesa es la propia del motor y el emblema del dorso ocupa el sitio del retrato.

## El constructor de mazos

`CardDeckScreen` (`apps/game/src/card_deck/`) muestra una mesa de mazos (`session::DeckDesk`) en el documento `card_deck`. `CardDeckMenu` guarda lo que el jugador está mirando y convierte los botones en cambios, `DeckCards` ordena y filtra, y `CardDeckSettings` lo publica todo como `card_deck.*` ([API de la interfaz](../../modding/ui-api.md)). Una interfaz sin ese documento sigue mostrando el mazo carta por carta.

- **Las cartas que tiene**, en dos filas de cinco, cada una con cuántas lleva el mazo de las que puede llevar. Los filtros son los cinco tipos, opciones y cartas de evolución, el nivel y el orden (vida, mejor ataque, nivel, número); sin pedir ningún tipo ni opción se ven todas.
- **El mazo**, con cada carta entera y sus copias detrás: las criaturas desde la más fuerte y después opciones y cartas de evolución. Las columnas crecen con el número de cartas distintas, para que quepan también treinta. Debajo, las criaturas de cada nivel y tipo y qué falta, en palabras.
- **La carta elegida**, con sus puntos, ataques y texto, y hasta tres cartas con las que va bien.

Cada cambio se guarda al momento. Un mazo puede quedarse a medias: no se puede poner en uso, y uno en uso que pierde una carta deja a los duelos con su última versión completa. Un clic elige una carta; otro la mete o, en el mazo, la saca. Las teclas están en [los controles](../../architecture/controls.md).

| Se abre desde | Mazos | Cartas |
|---|---|---|
| La máquina de cartas, «Mi mazo» | Los de la partida | La colección de la partida |
| Un sobre recién abierto ([card_market](card_market.md#el-menú)) | Los de la partida | La colección de la partida |
| La portada del modo cartas | `card_decks.yaml`, junto a los ajustes del jugador | Todas las del paquete, hasta las copias que admite un mazo |

## Dónde empiezan los duelos

- **Modo cartas** (`--mode cards`): la pantalla `card_duel_hub` ofrece un duelo rápido (el mazo en uso, al principio el inicial, contra un mazo de entrenamiento al azar), el constructor de mazos y salir. Sin el paquete de cartas las dos primeras quedan apagadas.
- **Juego base**: la máquina de cartas de la Tienda de objetos (guion 219, sección 0x33, parcheada por `story/patches/card_duel_219.lua`) pregunta «comprar una carta» o «duelo de cartas». El menú de duelo ofrece práctica, entrenamiento (fácil, normal, difícil) y los mazos de la partida, en el constructor, mediante la rutina 265, y dice la respuesta: ganó, perdió, se fue, o que falta el disco del juego de cartas.

## Pendiente

- La armadura de compañero (evolucionar a armadura un compañero al colocarlo, y el lado de armadura de los efectos 5 a 7) y el mazo especial que manda los compañeros al fondo.
- Las marcas de bonificación y experiencia (`KAW_checkHandBonuses` y las bonificaciones de criatura de `kaw_bonus.c`) y el tutorial.
- Un simulador de línea de órdenes de computadora contra computadora para medir el equilibrio (`card_duel_sim`).
