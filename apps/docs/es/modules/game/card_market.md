# card_market

Las tiendas de cartas por sobres (`dwe::game::card_market`, capa `game`): qué trae cada sobre, cómo se tira, qué tienda lo vende, cuánto vale una copia que sobra y los pasos de la colección. No dibuja nada y depende de `core`, `assets` y `ruleset`. Los sobres necesitan el pack de cartas ([card_duel](card_duel.md)); sin él, o con la opción `card_shop` apagada, todas las tiendas de cartas son las del original.

## Reglas

`parseCardMarketRules` lee `rules/<id>/card_market.yaml` (esquema `ruleset_card_market.schema.json`). Las probabilidades del menú y la tirada leen los mismos números.

| Clave | Significado |
|---|---|
| `sets` | las colecciones: cada carta, por su número en el pack de cartas, bajo su rareza (`c`, `r`, `s`, `ss`). Una carta está en una sola |
| `rolls` | cómo se tira un sobre: `slots` de cartas normales con sus probabilidades, la última carta (`last`: `s` y `ss`; el resto es una criatura R), la garantía (`pity`) y `shiny_one_in` |
| `packs` | un sobre: sus `sets`, `roll`, `price` y `box`; el que no tiene precio solo se gana. Con `duel_wins` llega uno cada tantos duelos ganados en el nivel de entrenamiento más difícil. `original: true` es el de las cartas coleccionables del propio juego, con `always_new` |
| `shops` | las tiendas por número, su `map` y lo que venden, cada una a su precio si lo da |
| `shelf` | cuántos sobres tiene una tienda como mucho (`size`), de todos los tipos juntos, y cuántos más llegan cada día del juego (`per_day`). Sin ella las tiendas nunca se quedan sin sobres |
| `spares` | las copias que usa un mazo (`keep`) y lo que da cada una de más, en bits o puntos |
| `exchange` | los puntos que cuesta una carta elegida. Un conjunto con `exchange: false` no da ninguna |
| `history` | cuántos de los últimos sobres recuerda una partida |
| `album` | los pasos de la colección: un `set`, o un número (`count`) de cartas distintas, y el premio |

## Abrir un sobre

`PackRoller::open(pack, counters, random)` da las cartas del sobre en el orden en que salen. Solo usa el generador que recibe, así que una partida y su semilla abren las mismas cartas.

- La última carta es la mejor: S, SS o una criatura R.
- `PackCounters` es la suerte de una colección: sobres desde la última S o mejor, sobres desde la última SS y si la próxima SS es la destacada. Una S sale en `s_within` sobres como mucho. Desde el sobre `ss_rises_from` sin SS la probabilidad sube `ss_step` en cada uno, y el `ss_sure_at` la trae (`ssChance`).
- La mitad de las SS son la carta destacada de la colección. Si sale otra, la próxima SS es la destacada. Cuando sale, la destacada pasa a ser la siguiente SS. Nada depende de la fecha.
- `boxCard` es la S brillante que añade una caja de diez. Cualquier otra carta es brillante una de cada `shiny_one_in` veces; se juega igual.

`lastCardOdds` da las probabilidades de la última carta con los contadores de una colección, y `longRunOdds` las de un sobre y las de todas las cartas a la larga. Con los números del juego, la mejor carta de un sobre es R 67,9 %, S 26,1 % y SS 6,0 %, y una SS tarda 16,6 sobres de media, 25 como mucho para el 95 % de los jugadores y nunca más de 30.

## El sobre del original

El original da tres cartas por 500 bits, cada una tirada por su cuenta, así que las últimas de las 64 tardan unos 630 sobres. Mientras se venden sobres, `always_new` de las tres se repiten hasta que son de las que el jugador nunca tuvo (`CardCollection::drawMissingCard`), y bastan unos 48. Una carta que se tuvo cuenta como tenida aunque se venda o entregue la última copia: la partida la guarda en `obtained`, en su sección `cards`, y una partida sin esa clave cuenta las cartas que tiene. Cuando ya se tuvieron todas es una tirada normal. Con los sobres apagados nada cambia: las mismas cartas con el mismo estado del generador.

## La colección

`setProgress`, `rarityProgress`, `albumProgress` y `stepProgress` cuentan cartas distintas; las brillantes no cuentan aparte. `prizePack` es el sobre que da un paso: el suyo o, con `another`, el de la colección a la que más cartas le faltan. `spareCopies` lista las copias que pasan de `keep`.

## En el juego

`session::CardMarket` guarda la tienda abierta, vende y abre sobres, recibe las copias y da los pasos ([session](../apps/session.md)). La rutina 267 abre la tienda cuyo número tiene la variable del operando, y sigue de largo mientras no se venden sobres. Los parches de historia preguntan antes con la mejora 4 de la rutina 261. La rutina 14, la tienda de cartas del original, abre el menú de sobres en vez de sus listas de compra y venta.

## El canje

Una tienda con `exchange` no tiene expositor: se abre en las cartas que faltan de la colección y da la que se mira de cerca por los puntos de las copias que sobran (`MarketCounter::exchange`). Es la tienda de puntos de mérito: su encargado pregunta si se quieren puntos de mérito o cartas de duelo (`story/patches/card_market_135.lua`). Es el único sitio para las cartas del conjunto `story`, que no salen en ningún sobre.

## Los estantes

Cada tienda tiene su propio estante, `MarketShelves`: diez sobres, dos más cada día del juego, y empieza lleno, así que una caja de diez necesita uno lleno. Un pedido saca sus sobres del estante de la tienda abierta; los sobres ganados no. Los días son los del calendario (`CalendarAdapter::addNewDayListener`): dormir trae sobres y esperar fuera del juego no. En cooperativo cada jugador tiene sus propios estantes, igual que sus propios bits: un invitado se lleva a casa sus cartas y sus estantes ([cooperativo](../../architecture/multiplayer.md)).

## El menú

`CardMarketScreen` (`apps/game/src/card_market/`) muestra la tienda en el documento `card_market`. `CardMarketMenu` guarda lo que el jugador está mirando y convierte los botones en pedidos, `CardPackOpening` lleva la apertura de los sobres y `CardSpares` las copias marcadas para entregar; `CardMarketSettings` lo publica todo como `card_market.*` ([API de la interfaz](../../modding/ui-api.md)).

- **Comprar**: el expositor, con un sobre, cinco o una caja del elegido, cómo va la suerte del jugador y la SS destacada. Un sobre ganado se abre antes de pagar otro. V muestra qué trae un sobre y V otra vez sus probabilidades completas, sacadas de las reglas con `longRunOdds`.
- **Abrir**: Intro rasga el sobre, da la vuelta a una carta o sigue; mantenerlo pasa por todo, C da la vuelta a todas y Tab salta. La luz del sobre dice su mejor carta y nada mejor, y una carta aún boca abajo se publica sin su número. Las cartas son del jugador antes de empezar, así que saltar no pierde nada. Cuando ya se ven, Tab pone la elegida en el mazo en uso; si no cabe, se abre el [constructor de mazos](card_duel.md#el-constructor-de-mazos) sobre ella.
- **Vender**: las copias que pasan de las que usa un mazo, por bits o puntos, y las cartas del original que el jugador tiene repetidas, por bits, como las compraba la tienda del original.
- **Colección**: la página de cada colección, con sus cartas o solo las que faltan, y los pasos con sus premios.

La opción `card_shop` (fila «Sobres de cartas» de la pestaña Juego, activada por defecto, guardada en `rules`) lo apaga todo: las tiendas y el sobre del original son entonces los del original, y lo ganado se queda en la partida. La fila solo está con el paquete del juego de cartas. Clásico Mejorado la fija desactivada.

Un paquete de contenido puede traer sus propias imágenes de los sobres en `duel/pack/`; sin ellas la interfaz dibuja un sobre sencillo con el color y el signo de la colección.

## La medalla

`game:card_collector`, en `data/medals.yaml`, usa el tipo de premio `duel_cards`, las cartas distintas de la colección: bronce, plata y oro en sus cuartos y la medalla con todas ([colecciones](../../modding/collections.md)).

## Guardado

La sección `card_market`. Las copias están en `card_duel`. Una partida anterior la lee como ausente y empieza sin nada abierto. Se conserva con la opción apagada.

| Clave | Significado |
|---|---|
| `sets` | por `set`: `since_s`, `since_ss`, `featured` (su lugar entre las SS), `featured_sure`, `opened` y `last`, la mejor rareza de los últimos sobres, del más viejo al más nuevo |
| `shiny` | `[carta, copias]` de las brillantes entre las copias |
| `free_packs` | `pack` y `count` de los sobres ganados sin abrir |
| `duel_packs` | `pack` y `count` de los sobres ya dados por duelos ganados; una partida sin la clave no ha recibido ninguno |
| `shelves` | `[tienda, sobres]` que quedan en las tiendas que no están llenas; una partida sin ella las tiene todas llenas |
| `points` | por copias entregadas |
| `steps` | los pasos ya dados |
| `shiny_choices` | las rarezas de las cartas brillantes por elegir |
| `back` | el dorso del jugador; vacío para el del pack |
