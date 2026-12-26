# Recogida de cacas y puntuación de cuidador

Una mejora del motor: el jugador recoge las cacas del compañero con una bolsita y una pala, vacía la bolsita en canecas
y gana una puntuación de cuidador con niveles, premios, una racha de limpieza, logros y los elogios de los vecinos de
File City. Es la opción `poop_cleanup` (fila «Recoger cacas» en la pestaña Juego, activa por defecto; el modo Clásico la
apaga). Apagada, el juego es el original. Los números están en `rules/original/poop_care.yaml` del paquete del juego; el
código, en [`game/carer`](../modules/game/carer.md).

## El original

- **Verificado** (createPoopPile, partner_impl.c): la caca va a la casilla delante del compañero (un paso al azar si esa
  está ocupada), 16 por mapa como mucho y 100 en total. Cada una suma a la barra de virus salvo si el compañero es
  Sukamon.
- **Verificado** (handleWildPoop): hacer fuera del baño cuesta un error de cuidado, 10 de felicidad y 5 de disciplina;
  la caca se queda en el suelo.
- **Verificado** (tickPoopDetection, handleEatingPoop): solo Numemon y Sukamon hacen algo con una caca: cerca del
  jugador se la comen (PV, PM, peso, posibilidad de curarse) y sale del suelo.
- **Verificado**: el jugador nunca toca una caca. La barra de virus cuenta las cacas hechas, no las que hay en el suelo,
  así que quitar una no cambia ningún contador.

Con la opción activa, el único cambio al original es que la caca recogida sale del mapa (Numemon y Sukamon ya no pueden
comerse esa). Los tiempos de las cacas, los baños, los errores de cuidado y la barra de virus siguen iguales.

## El kit y las canecas

- **Bolsita y pala** (`game:poop_kit`, objeto clave): Jijimon la entrega la primera vez que el compañero deja una caca
  en el suelo. Las tiendas también la venden por 100 bits mientras falte. La bolsita lleva 5 cacas (10 con Maestro
  cuidador) y el HUD enseña `n/5`.
- **Recoger**: junto a una caca la tecla de acción dice «Recoger» (el jugador se agacha con el clip de recoger). Con la
  bolsita llena: «La bolsita está llena: busca una caneca».
- **Tirar**: junto a una caneca con algo en la bolsita, «Tirar» la vacía. El alcance se mide desde la casilla sólida
  de la caneca y sale del cuerpo del jugador y de su paso más largo: quien se detiene contra cualquier lado de una
  caneca siempre lo tiene, también con la caneca de un mod. Una caca al alcance va primero, salvo con la bolsita llena.
- **Tecla de recoger**: X (o la cruceta abajo del mando) hace lo que dice el aviso. Sin aviso llega más lejos: la caca
  más cercana a 260 unidades (120 con la tecla de acción) o, con algo en la bolsita, la caneca más cercana a 100
  unidades más que la tecla de acción. El jugador se gira hacia la caca y se agacha; la cuenta de la bolsita salta en
  el HUD.
- Una persona con la que se puede hablar, o una casilla que responde a la tecla de acción, va antes que la caneca; la
  tecla de recoger tira igual.
- **Pista de campo**: mientras se tiene el kit y no hay aviso, una flechita en un anillo alrededor del jugador apunta a
  la caca más cercana del mapa o, con la bolsita llena, a la caneca más cercana. Cada skin la pinta con sus colores.
- **Casilla de herramienta**: el kit deja la bolsa por su propia casilla en la página del jugador, junto a las cañas,
  con su propio icono (`icon_image` de `data/items`) y la cuenta de la bolsita debajo. Con más de cuatro herramientas
  las casillas se pasan de cuatro en cuatro con flechas a los dos lados.
- El aviso sale por encima de la caca o la caneca a la que se refiere, sin taparla, y se esconde con la pista mientras
  hay abierto un menú, una página, un diálogo o la pausa. La pulsación que recoge o tira solo hace eso: no
  abre el menú de duelo del cooperativo en el mismo fotograma.
- **Canecas**: objetos de mapa en `field/trash_bins.yaml` (esquema `field_trash_bins.schema.json`), con nuestros
  modelos y sólidas. Las posiciones van en los ejes del original. La regla es una caneca por baño público, justo a su
  lado: la bolsita va adonde va el compañero. Cada una está contra la pared del baño, en una casilla libre que no tapa
  camino ni puerta, con la etiqueta hacia la cámara; nunca dos en la misma pantalla ni fuera del alcance de la cámara.
  Las zonas sin baño no tienen caneca, y File City tiene solo la de su baño, en todas las etapas de crecimiento.

| Caneca | Cómo es | Mapas | Posición (x, z) | Por qué ahí | Ciudad |
|---|---|---|---|---|---|
| `city_toilet` | Un pilar revocado sobre ladrillo con un techito de tablas | File City, todas las etapas (`twna01`..`twna13`) | −1750, −1850 | Contra el pilar derecho del baño público del pueblo, de cara a la plaza | sí |
| `native_forest` | Un tocón hueco con musgo, una hoja de tapa y hongos | `mayo01` | 350, −1350 | Contra el pilar derecho de la caseta del baño, al borde de los arbustos | |
| `tropical_jungle` | Una planta jarra gigante, con su capucha de tapa | `trop02` | −1050, 1050 | Contra la pared derecha de la cabina del baño, junto a la esquina del frente | |
| `mt_panorama` | Un anillo de piedras con una tapa de tablas a medio abrir | `miha04a`, `miha04b` | −2650, −550 | Contra el borde derecho de la tarima del baño, lejos del reloj de la esquina | |
| `great_canyon` | Una vasija de barro con franjas pintadas y soga en el cuello | `gcan09` | −1450, −650 | Contra el risco, entre la puerta del baño y la caja de la derecha | |
| `grey_lord_mansion` | Una urna de hierro con aros de latón y alas de murciélago de tapa | `yaka15` | 250, 850 | Contra la pared del fondo, entre la puerta del baño y el barril | |
| `gear_savanna` | Un tambor de acero con franja de peligro y un engranaje de tapa | `gias08` | −750, −450 | Junto al edificio «Public poo», contra la reja de rayas | |
| `ancient_dino` | Un huevo fósil roto entre dos costillas y helechos | `koda00` | 850, 150 | Contra el tronco de la letrina, del lado del camino de salida | |
| `freezeland` | Ladrillos de hielo entre la nieve con una trampilla de tablas | `frzl03` | 2850, −2250 | Contra la esquina del frente de la cabina nevada del baño | |
| `geko_swamp` | Un barril con musgo atado con juncos y un nenúfar de tapa | `stic02` | 250, 1750 | Contra la pared derecha de la choza del baño | |

Cada zona tiene su propia caneca, `props/trash_bin_<id>`, hecha de lo mismo que el lugar. Todas llevan el mismo letrero
de la huella, para reconocerlas en cualquier parte. `packages/tooling/art/trash_bins/make_trash_bins.py` genera las diez
con Blender, con un archivo por zona en `areas/`.

Una caneca más es otra línea en `bins`: `{id, maps, position: [x, z], facing, city, model}`. `model` es el id de un glTF
binario en unidades del mundo (100 = una casilla, +Y arriba, el letrero hacia +Z) que cabe en una casilla. Una caneca sin
`model` usa el del documento, la caneca de parque `props/trash_bin` (`packages/tooling/art/make_trash_bin.py`). Un mod
cambia la caneca de una zona llevando su propio `props/trash_bin_<id>.glb`; su propio `field/trash_bins.yaml` reemplaza
la lista entera.

## Puntos y niveles

| Acción | Puntos |
|---|---|
| Cada caca recogida | +10 |
| Una caca del propio compañero, antes de 2 horas de juego | +5 más |
| Cada caca tirada en una caneca | +5 |
| Una bolsita llena vaciada de una vez | +15 más |
| Cada caca del compañero que siga en el suelo al acabar el día de juego | −5 (como mucho −20 al día) |

La puntuación nunca baja de 0. Los niveles: Novato 0, Aprendiz 100, Cuidador 300, Experto 700, Maestro cuidador 1500. La
barra está en la página del compañero (estado), en una caja bajo el panel de la página, y sale unos segundos en el HUD
cuando cambian los puntos. Al salir de la partida al título o a la sala, el HUD de la recogida se va con ella.

**Pantalla del cuidador**: la entrada Cuidador del menú de pausa (sale mientras se tiene el kit; en la rejilla del
original comparte una fila de arriba con Pescar) abre la pantalla de la lista en su sección Cuidador: el nivel con su
barra hasta el siguiente, el premio del siguiente nivel, la racha limpia con su próximo premio y la medalla de Cuidador
maestro. El estado de la página del compañero la sigue abriendo con la tecla de pestaña siguiente.

El premio de cada nivel llega una sola vez (la partida guarda el último nivel cobrado) y el compañero gana +5 de
felicidad (nunca disciplina ni estadísticas, así que no compra ninguna evolución):

| Nivel | Premio |
|---|---|
| Aprendiz | 2 Super recovery, 2 Large MP, 2 Omnipotent, 3 Sirloin y una carta que falte |
| Cuidador | 3 Portable potty, 1 Restore y un objeto de evolución |
| Experto | 1 Super restore, una carta que falte y un objeto de evolución |
| Maestro cuidador | 2 Super restore, un objeto raro, la bolsita de 10 y el título |

**Racha de limpieza**: días de juego seguidos terminados sin ninguna caca del compañero en el suelo. 3 días: un objeto
raro y 2 Super recovery; 7 días: una carta que falte y un objeto raro; 14 días: un objeto de evolución, un objeto raro y
un Super restore. Después de 14 la cuenta empieza de nuevo.

**Regalos** (premios, rachas y elogios) prueban en orden: una carta que le falte al álbum, luego un objeto de evolución
de una especie nunca criada y luego un consumible raro de `rare_items` por peso. Los sorteos usan números aleatorios
propios de la recogida, sembrados con la semilla de la partida, así que nunca mueven los del original.

## Los vecinos de File City

Un vecino reclutado al que se pasa a menos de 300 unidades en File City, fuera o en sus casas (mapas `twna`, `twnb` y
`room`), puede elogiar al jugador: nunca con Novato, luego 25 / 40 / 55 / 70 % según el nivel, una vez por vecino y día
de juego. Un elogio puede traer regalo (20 / 25 / 30 / 35 %): uno por vecino al día y dos al día en total. Las frases
son plantillas genéricas en los 9 idiomas (`poop_care.praise.<nivel>.<n>`, con la especie del vecino como `{name}`).

## Logros

| Logro | Cómo |
|---|---|
| Primera bolsita | Recoger la primera caca |
| Manos a la obra | Recoger 10 cacas |
| Barrendero | Recoger 50 cacas |
| Héroe de la limpieza | Recoger 100 cacas |
| Bolsita llena | Vaciar una bolsita llena de una vez |
| Ciudad limpia | Vaciar la bolsita en la caneca de File City 10 veces |
| Día impecable | Acabar un día de juego entero sin cacas del compañero en el suelo |
| Buen vecino | Recoger una caca de otro jugador (cooperativo) |
| Digimon pulcro (compañero) | 3 días impecables seguidos en esta vida |
| Siempre limpio (compañero) | Una vida terminada con todas sus cacas recogidas |

Cada logro da una recompensa, puesta en `achievements.rewards` de `rules/<id>/poop_care.yaml` como un premio (objetos,
regalos, `bits` para el jugador y felicidad para el compañero; nunca disciplina ni estadísticas):

| Logro | Recompensa |
|---|---|
| Primera bolsita | 50 bits |
| Manos a la obra | 100 bits y un Portable potty |
| Barrendero | 300 bits y un Super recovery |
| Héroe de la limpieza | 500 bits y un objeto raro |
| Bolsita llena | 50 bits y +2 de felicidad |
| Ciudad limpia | 200 bits y una carta que falte |
| Día impecable | 50 bits y +2 de felicidad |
| Buen vecino | 100 bits |
| Digimon pulcro | +5 de felicidad |
| Siempre limpio | +5 de felicidad y un Sirloin |

Los logros del compañero son de su vida: al renacer pasan a la lista de legado con la especie. Un aviso sale con cada
logro, seguido de su recompensa; la ficha de la lista también la nombra. Los logros de una partida de antes de las
recompensas (los del cuidador y los del compañero actual) dan su recompensa una vez, con su aviso, al cargarla con la
opción activa; la partida guarda qué recompensas ya se dieron (`rewarded`). La pantalla de la lista se abre desde la
entrada Cuidador del menú de pausa o desde el estado de la página del compañero con la tecla de pestaña siguiente.

**Medalla de Cuidador maestro** (`game:master_carer`, `data/medals.yaml` del paquete del juego): se da al llegar al
último nivel, con la condición de medalla `carer_level` (el nivel de cuidador, 1 para Novato, 0 con la recogida
apagada). Sale en las colecciones como cualquier medalla de paquete, secreta y con una pista hasta tenerla, y la
sección del cuidador tiene su fila. Con la opción apagada no aparece en las colecciones (`option: poop_cleanup`).

La pantalla de la lista sigue a la de colecciones: el nivel, su puntuación y su barra y la puntuación del siguiente
nivel en una franja arriba, con cuántos logros están conseguidos junto al título; la sección Cuidador, los logros del
jugador, los del compañero y los del legado como cuatro pestañas (Q / E las cambian); las filas de la sección a la izquierda, una
conseguida con la cinta de medalla y una bloqueada atenuada bajo su sombra, y un logro que cuenta algo (montones,
veces, días) con su cuenta y, mientras está bloqueado, una barra corta; a la derecha, la ficha de la fila bajo el
cursor con la cinta más grande, la descripción, la cuenta sobre una barra entera y el estado, y en uno del legado la
especie y la vida que lo consiguió. Las flechas mueven, Esc la cierra.

## Partida y cooperativo

- La partida guarda una sección `poop_care` (puntuación, bolsita, cacas recogidas, el kit, el último nivel cobrado, la
  racha, las canecas usadas, las bolsitas vaciadas en File City, los logros y el legado). Una partida anterior empieza en
  0, sin cambio de formato.
- Cooperativo: el anfitrión decide cada recogida, como cuando un compañero se come una caca (protocolo 17,
  `PileAction::Scoop`), así que dos jugadores nunca se llevan la misma; cada jugador tiene su propia puntuación, bolsita
  y logros. El agacharse se ve con la réplica de animaciones que ya existe.

## Comando de depuración

`carer_points("<n>")` (consola y scripts de autotest) suma n puntos a la puntuación de cuidador como lo haría una
recogida, con los premios de nivel y los avisos que alcance; con n negativo los quita.

## Pendiente

- El título de Maestro cuidador sobre la cabeza de los demás jugadores en cooperativo (sale en la página del compañero
  del propio jugador y en `carer.state().title`).
- Apagar la opción dentro de un mapa deja sólida la casilla de la caneca hasta la siguiente entrada al mapa.
