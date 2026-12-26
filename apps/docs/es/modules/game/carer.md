# carer

La recogida de cacas y la puntuación de cuidador (`dwe::game::carer`, capa `game`). **Mejora del motor**: en el
original nadie recoge las cacas del compañero. Es la opción `poop_cleanup`, activa por defecto; apagada, el juego es el
original. Las reglas para el jugador están en [Recogida de cacas](../../reference/poop-care.md).

El módulo es puro: depende de `core`, `assets` y `ruleset`, no dibuja nada y no lleva reloj. La sesión
(`PoopCareAdapter`) le pasa los eventos del juego y guarda su registro; el juego (`apps/game`, `FieldCare`) dibuja las
canecas, los avisos de tecla y el HUD.

## Reglas

`parseCarerRules` lee la sección `poop_care` del ruleset (`rules/original/poop_care.yaml`, esquema
`ruleset_poop_care.schema.json`): el objeto del kit, el tamaño de la bolsita, los puntos, los niveles (puntuación,
premio, tamaño de bolsita, título y probabilidades de elogio y regalo), las rachas de limpieza, los objetos raros por
peso, el alcance, las variantes, los regalos diarios y los mapas de los elogios, y los conteos y las recompensas de los logros (`achievements.rewards`: el premio de cada logro, con los mismos campos
que el de un nivel: objetos, regalos, bits y felicidad; un id de logro desconocido se rechaza).

`parseTrashBins` lee `field/trash_bins.yaml` (esquema `field_trash_bins.schema.json`, clave `field_trash_bins` de
`pack.yaml`): el modelo por defecto y las canecas, cada una con un id, su propio modelo si lo tiene, sus mapas, una
posición en los ejes del original, una orientación (0 a 4095) y si es de File City (para Ciudad limpia).

## El registro

`CarerRecord` es todo lo que guarda la partida: puntuación, bolsita, cacas recogidas, el kit entregado, el último nivel
cobrado, los logros, las canecas usadas, las bolsitas vaciadas en File City, las cacas del propio compañero en el suelo
(mapa, casilla y minuto de juego), la racha, los logros de la vida del compañero, el legado, los elogios y regalos del
día y el estado de su propia secuencia aleatoria. Empieza con la semilla de la partida (`newRecord`), así que sus
sorteos nunca mueven los otros números aleatorios del juego.

## Operaciones

- `noteDropped`, `scoop`, `throwAway`, `endDay` y `endLife` cambian el registro y devuelven un `Outcome`: los puntos (lo
  que de verdad se movió la puntuación, nunca por debajo de 0), los logros desbloqueados, una racha alcanzada y si la
  bolsita está llena.
- `claimLevels` y `claimStreak` dan cada premio una sola vez: objetos fijos, regalos y bits. `achievementReward` da el
  premio de un logro, o nullptr si las reglas no le dan ninguno.
- `drawGift` prueba una carta que falte, luego un objeto de evolución de una especie nunca criada y luego un objeto raro
  por peso; lo que sale deja el `GiftPool` que armó el adaptador.
- `meetResident` decide si un vecino reclutado elogia al jugador (nunca en el primer nivel, una vez al día por vecino) y
  si trae regalo (uno por vecino, `gifts_per_day` en total).
- `levelOf`, `levelProgress`, `bagCapacity` y `hasTitle` responden al HUD; `achievementProgress` da la cuenta y la
  meta de un logro que cuenta algo (como mucho la meta) para la pantalla de logros.

## Sesión y juego

- `PoopCareAdapter` (packages/session): sección de partida `poop_care` (una partida anterior la lee como ausente y
  empieza en 0), el kit con la primera caca en el suelo (al guardaobjetos si la bolsa no tiene sitio), los premios a la
  bolsa, las cartas al álbum, los bits a la cartera, +5 de felicidad por nivel, la recompensa de cada logro al
  desbloquearlo (un logro que la partida tenía sin ella, de antes de las recompensas, la da una vez al cargar:
  `CarerRecord::rewarded`), la penalización del fin del día, la marca de cooperativo (una caca del compañero de otro
  jugador cuenta para Buen vecino) y `gifts().sellsInShop` para el stock extra de las tiendas (`StoryStock::setExtra`,
  `StockTriggers::stocksExtra`).
- `FieldCare` (apps/game): los avisos de Recoger y Tirar, el agacharse con el clip de recoger del ruleset, las canecas
  dibujadas con `setProps` y sólidas en cada entrada al mapa, los vecinos que se cruzan en File City (los NPC de la
  ciudad son copias de historia de la especie, como `eand` para Andromon, que se emparejan con el vecino por el nombre)
  y los ajustes `poop_care.*` que lee el espacio `carer` de la API de interfaz (pantallas `care_hud` y
  `care_achievements`, la entrada Cuidador del menú de pausa y la barra de cuidador en la página del compañero). Un
  aviso se oculta mientras hay un menú u otra pantalla abierta, con su tiempo detenido, y vuelve al cerrarla
  (`CareToasts::setCovered`).
- Medallas: `MedalsAdapter::attachCarer` alimenta el tipo de premio `carer_level` (el nivel de cuidador, 1 el primero,
  0 con la limpieza apagada); la medalla del paquete `game:master_carer` (`data/medals.yaml`) pide el nivel 5 y queda
  secreta hasta entonces.
- Cooperativo: la recogida de un invitado se le pide al anfitrión como una comida (`PileAction::Scoop`, protocolo 17); el
  anfitrión concede la primera y rechaza la segunda, así que una caca nunca se recoge dos veces.

## Pruebas

- `dwe_carer_tests`: las reglas y las canecas del paquete contra sus esquemas y como se documentan; valores erróneos;
  puntos y el extra por rapidez; la bolsita de 5 y de 10; niveles y progreso; cada premio una sola vez; la cadena de
  regalos y los sorteos sembrados; la penalización del fin del día y su tope; cada logro y la recompensa del paquete para cada uno; el legado; los topes de
  elogios y regalos y la probabilidad por nivel.
- `dwe_session_tests` (`poop_care_adapter_tests.cpp`): el kit una vez; el kit de la tienda; recoger y los bits del
  primer logro; una caneca; el fin del día; ida y vuelta de la partida y una partida anterior; los logros de una partida
  anterior pagados una vez al cargar; apagada es el original.
- `dwe_inventory_tests` (`shop_tests.cpp`): un objeto extra está a la venta, y se compra, solo mientras está en stock.
- `dwe_coop_tests` y `dwe_game_tests` (`coop_poop_piles_tests.cpp`): la ida y vuelta de la recogida, y dos jugadores
  recogiendo la misma caca, con el anfitrión concediendo la primera y rechazando la otra.
