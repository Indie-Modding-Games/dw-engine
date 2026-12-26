# game

`dwe-game`, el juego: abre la ventana, monta los paquetes, empieza la partida (`packages/session`), dibuja el campo
(`FieldFeature`) y las pantallas (`ui/*` del paquete `game`, con los modelos de vista de `packages/screens`) y corre los
autotests. Las opciones, los controles y cómo se recorren las rutas están en la
[guía de la prueba vertical](../../guides/vertical-slice.md); la UI y sus comandos, en
[ui.md](../../architecture/ui.md).

## Semilla

`--seed <n>` da la semilla de una partida nueva (`SessionDesc::seed`): los números aleatorios del partner y los de los
sistemas salen de ella, así que una ruta con la misma semilla juega igual cada vez. Sin la opción, el juego toma una del
reloj del sistema y la escribe en el log (`game: new game, seed <n>`) para poder repetir la partida de un informe de
fallo. Con `--load` la opción no cambia nada: la partida cargada sigue con el estado de los números que guardó.

## Variante de juego

El modo de la partida es su [variante](../../architecture/game-variants.md). `PlaySession` construye con él un
`ModeOptions` (`src/mode_options.{hpp,cpp}`): `playSettings()` es la configuración del jugador con las opciones fijas
del modo encima, que leen las opciones de juego, los objetos raros y la exploración libre; publica `options.variant` y
`options.locked.<opción>` mientras vive la partida, y `CommandDispatch` descarta, antes del router de opciones, las que
cambiarían una opción fija (`PlaySession::refusesFixedOption`). El archivo de configuración del jugador nunca se escribe por ello.

## El compañero en el campo

El campo dibuja al compañero con el modelo de su especie: `digimon/<especie>/model` del paquete base, con las
animaciones de `models/partner` del paquete `game`, que tienen los mismos ids en todos los compañeros
([modelos](../../architecture/models.md)). Al empezar, una partida cargada lo dibuja con la especie guardada; después,
el juego toma cada fotograma los eventos del compañero (`SessionCare::takePartnerEvents`). La
[escena de evolución](#la-escena-de-evolución) y la de [muerte y renacer](#muerte-y-renacer) se quedan los suyos y
`showPartnerEvents` (`partner_events.cpp`) mira el resto: `Evolved` (una evolución, la forma virus o su vuelta) y
`Reborn` cargan el modelo de la especie nueva (`SpeciesModels::showPartnerSpecies`) y `GotSick` sale en el
[aviso de premio](#aviso-de-premio) (`AwardScreen::noteSickness`). Los demás no se ven en pantalla y solo se escriben
en el log de depuración. Si el modelo de una especie no se puede cargar, el compañero sigue con el que tenía y el log
lo avisa.

`evolve("<especie>")`, en la consola y en los pasos `script` de las rutas, hace evolucionar al compañero como un guion
de mapa (`EvolutionActions::evolveByScript`, el mismo camino que usan los guiones); es una ayuda de depuración. La ruta
`packages/testing/autotest/route-evolve.yaml` lo usa para comprobar que el modelo cambia (`wait: {partner_model: ...}`).

El radio de colisión sí es el de la especie (el de la tabla de especies): `showPartnerSpecies` lo pasa al campo
(`ActorSpacing::setPartnerRadius`). Hueco: las velocidades de andar y correr del compañero siguen siendo las de `field/rules`
(medidas en el compañero inicial), no las de la raíz de las animaciones de la especie nueva.

## Dar un objeto en el campo

Usar un objeto de la bolsa en el campo no lo aplica al momento: juega la escena del original (`game_menu.c:
startFeedingItem`, `partner.c: partnerTickFeedItem`, en `care/feeding/FeedScene.cpp`). El menú se cierra y el jugador queda quieto
mientras el tiempo corre (`FieldHolds::holdForCare`). El compañero anda hasta la distancia a la que toma objetos: se acerca si
está lejos y se aleja si está cerca (`CareWalks::walkToRange`, `checkEatDistance`). Esa distancia va por especie en
`field_items.feed.take_distance` (`ITEM_TAKE_DISTANCE`). El jugador le tiende el objeto y suena el sonido. Pasado el
cuadro 7, el compañero lo come y el objeto se aplica al acabar, o lo rechaza y el objeto queda en la bolsa. Un
Portable Potty no se come: el compañero reproduce la animación del baño (`toilet_walk.partner_clip`, 10) y el objeto
sale de la mano enseguida, donde el original ponía la de comer ([fallos del original](../../architecture/game-variants.md#fallos-del-original)). Mientras
dura, la muerte y la evolución esperan, porque el jugador no está libre. Al abrir la escena se cierra el menú
(`startFeedingItem` pone `IS_IN_MENU = 0`). Las escenas de cuidado esperan a que un clip acabe su primera vuelta, también
si tiene bucle (`PartnerSceneClip::partnerClipFinished`, `playerClipPlayedThrough`); con un clip en bucle, el rechazo no
terminaba nunca. Sin el bloque `feed` del ruleset, la bolsa usa
el objeto al momento, como antes. `use_item` de la consola también lo usa al momento. Desde que el jugador lo tiende
hasta el cuadro 11 de la animación de comer (o hasta el final del rechazo), el icono del objeto sale de cara a la cámara
en el nodo 9 del modelo del jugador, sin sombra (`renderFeedingItem`, `addObject(0xfa7)`/`removeObject`;
`ItemSprites::setHeldItem`, `feed_item.hpp`; captura `w11-missing/shots/feed-item-after.png`).

Diferencias con el original:

- El compañero decide si lo toma al elegir el objeto, no al tendérselo: es la misma tirada, un momento antes.
- Si el compañero se atasca contra una pared, se para donde está; el original sigue andando.

## Recoger un objeto del suelo y abrir un cofre

Al pisar un objeto del suelo, el jugador se agacha a por él mientras sale el aviso (`tamer.c: tamerTickPickupItem`,
estado 0: `startAnimation(ENTITY_TABLE[0], 0xc)`). La animación es `field_items.pickup_player_clip` (12 en el ruleset
`original`) y la pone `FieldItemsScreen::tick` con `PlayerSceneClip::playPlayerSceneClip`. Se juega una vez y se queda en su
último cuadro hasta responder. Al responder, el objeto entra en la bolsa (o se queda, con la bolsa llena, tras el
segundo aviso, sin cambiar de animación) y el jugador vuelve a andar en el tick siguiente (estado 4: `tamerSetState(0)`,
cuya animación empieza en el fotograma siguiente). Sin la clave, el jugador se queda de pie.

El aviso solo retiene al jugador (estados 7 y 14 del jugador; `FieldHolds::holdForItem`): el resto del campo sigue. El reloj
del juego corre y el reloj y las barras siguen en pantalla (`tickGameClock`); los NPC siguen andando, pero no hablan ni
se tocan con el jugador (sus scripts esperan al estado 0); los cuidados del compañero (necesidades, cacas, sueño) y las
celdas del mapa (el retrete) esperan, como en el original (`tickConditions` y `checkMapInteraction` miran
`tamerGetState() == 0`). Con un objeto del suelo, el compañero sigue en su estado normal: sigue al jugador y muestra su
burbuja (`partnerTickNormal`). Con un cofre, se queda quieto con su animación 0 (`partnerSetState(0xb)`,
`partnerTickIdle`) y sin burbuja hasta cerrar el aviso (`partnerSetState(1)`).

Al confirmar junto a un cofre, el jugador se gira de golpe hacia él y se queda de pie con la animación 0
(`tamerTickTakeChest`, estado 0: `startAnimation(ENTITY_TABLE[0], 0)` y `entityLookAtLocation`). Desde el fotograma
siguiente sale el cajón, y la caja se abre cuando está fuera. La primera confirmación mete el objeto en la bolsa y
marca el cofre (`setTrigger`), pero el aviso sigue; la segunda lo cierra (estado 4). El original da el objeto al
cerrar (`giveItem(..., 1)`); el motor lo da en la primera, sin diferencia visible porque nada puede pasar entre las
dos. Con la bolsa llena, el cajón vuelve a entrar bajo el segundo aviso, que se cierra con otra confirmación.

La caja tarda en aceptar la confirmación lo mismo que en el original. Se abre el fotograma siguiente al de pisar el
objeto (estado 1, `createAnimatedUIBox`), o cuando sale el cajón, y cuenta los fotogramas de `TAKE_ITEM_FRAME_COUNTER`
(`ItemNoticeCounter`): un objeto del suelo acepta una pulsación desde su quinto fotograma (`4 < TAKE_ITEM_FRAME_COUNTER`)
y suena la confirmación (`playSound(0, 3)`); un cofre acepta el botón mantenido desde el sexto (`5 <`, `POLLED_INPUT`) y
no suena. Una pulsación anterior se pierde. El contador vuelve a 0 con cada confirmación y no cuenta mientras se mueve
el cajón. En el aspecto original, la caja crece desde el jugador en 5 fotogramas con su contorno gris y su sonido, y al
cerrarse vuelve a él (`ui/common/original_box.lua`, como el menú del campo). Antes, el aviso paraba todo el campo y el
reloj, salía entero en el mismo fotograma, aceptaba la confirmación en cualquier momento y el cofre se cerraba con la
primera; el jugador no se giraba hacia el cofre y el compañero seguía en lo suyo.

Medido en el original (2026-11-06, un objeto que suelta un enemigo vencido en mayo00, el campo a 20 fotogramas por
segundo): el estado 7 del jugador empieza la animación 12 en el mismo fotograma en que se pisa el objeto; va del cuadro 2
al 15 en 13 fotogramas (unos 0,65 s) y se queda en el 15. La caja se crea al fotograma siguiente, su contorno crece 5
fotogramas y la primera confirmación aceptada llega a los 6 o 7 fotogramas de pisar el objeto (unos 0,3 s). El
compañero sigue al jugador y el reloj corre mientras tanto. Medido en el motor (2026-11-07, control del juego, 60 ticks
por segundo): la caja aparece 3 ticks después de pisar el objeto, su contorno crece hasta el tick 18 y una pulsación en
los ticks 16 y 17 se pierde, en los 19 y 20 se acepta. Igual. El cofre no se pudo medir en el original (no hay forma de
llegar a uno desde las partidas guardadas de referencia); sus números salen del código. Pruebas:
`packages/session/tests/rules_tests.cpp` ("the original's player crouches with clip 12..."),
`packages/game/field/tests/PartnerCareTests.cpp` ("an item on the ground's notice holds the player while the partner
follows...", "a chest's notice stands the partner and turns the player to the chest"),
`apps/game/tests/item_notice_counter_tests.cpp` y las rutas `packages/testing/autotest/route-field-pickup-pose.yaml` y
`packages/testing/autotest/route-field-chest.yaml`.

Diferencias con el original:

- Mientras la caja se encoge al cerrarse (5 fotogramas), el original ya deja andar al jugador; en el motor el aviso
  sigue delante y se queda con las teclas esos 0,25 s. El campo, el compañero y el reloj sí siguen.
- La recogida de cacas por un compañero que se las come (`tickPoopDetection`, en su estado normal) espera a que se
  cierre el aviso de un objeto del suelo; en el original sigue. Es un caso raro y dura menos de un segundo.

## Dormir

«Dormir» del menú del campo juega la escena del original (`partner.c: partnerTickSleep`, en `sleep/sleep/`:
`SleepScreen` enruta los comandos, `SleepRun` lleva las fases, los fundidos y el guardado, `SleepField` la parte del
campo; y `sleep_steps.cpp`); el guardado y los fundidos están en [guardar y cargar](../../architecture/save-and-load.md#36-dormir).

Igual: el reloj se para y el jugador queda quieto (`FieldHolds::holdForCare`, estado 6 del jugador). Si el compañero no está
ya junto al jugador (más cerca de 2,5 radios, `getPartnerTamerCloseness` 2), anda recto hacia él
(`CareWalks::walkToRange`) y los dos se miran. Entonces suena `playSound(0, 15)`, el jugador hace la animación 8
(le da una palmada) y el compañero la 0; al acabar la del jugador (31 fotogramas, 89 vblanks medidos) el compañero
bosteza con la 11 (51 fotogramas, 150 vblanks) y se acuesta con la 9; el fundido a negro empieza 5 fotogramas antes
del final de la 9 (57 vblanks después de empezarla). La 9 lleva al compañero hacia el jugador por su movimiento raíz
(`applyRootMomentum`: 70 unidades medidas en el original y en dwe; `PartnerSceneClip::playPartnerClip(clip, true)`, que
lo mueve por `Field::moveByClip` como las animaciones de los guiones). El campo
sigue (los NPC se mueven) mientras ellos juegan sus animaciones y durante los dos fundidos; solo espera con el menú de
dormir. El fundido de entrada enseña al compañero de pie (animación 0) y al jugador en la última pose de la 8, hasta
que recupera el control. Los números de las animaciones están en `care.yaml` (`sleep.scene`). Medido con un `species_a` en
la ciudad (estado 3 del compañero escrito en RAM).

Igual: sin HUD durante la escena. El original para el tiempo de juego en el primer fotograma de la escena
(`partnerTickSleep` estado 0, `stopGameTime`) y no lo vuelve a poner en marcha hasta que el fundido de entrada pasa de
34 (`startGameTime` con `FADE_IN_CURRENT` 35), y `clock.c: renderGameClock` saca el reloj y las barras mientras el
tiempo está parado (50 píxeles por fotograma, de -135 a -220). Medido en twna01 de noche (07_field_night): el menú ya
había sacado el reloj (-220); al elegir «Dormir» el menú pone el tiempo en marcha un fotograma (-170) y la escena lo
para enseguida; el reloj vuelve a entrar con el fundido en 35. En dwe el campo sujeta al jugador con el tiempo parado
(`FieldHolds::holdForCare(true, CareClock::Stops)`), así que `gameTimeRan` es falso y el HUD (reloj, «Tab Menú» y barras)
se va desde que se elige «Dormir» hasta que el jugador recupera el control; el fotograma suelto del original no se
copia.

Igual: el compañero no se duerme solo. Con sueño hace su gesto (animación 0x11, `updateConditionAnimation`) y, si
llega la hora de despertar sin dormir, es un descuido (`tickSleepMechanics`); en el original no hay cama ni otro
sitio donde dormir que este menú.

Hueco: el original, si el compañero está fuera de la pantalla al empezar, lo pone en la casilla fuera de pantalla más
cercana al jugador (`tickPartnerWaypoints`); aquí anda desde donde está. Si se queda atascado contra algo, el original
sigue andando contra la pared y aquí se para donde está y sigue la escena.

## El baño

Si el jugador pisa la casilla del baño y el compañero tiene ganas, el compañero va al baño del mapa (`FieldToilet`, en
`care/field/FieldToilet.cpp`). Es la sección 0x4e2 del original: `call_partner_routine(0)` y `partner.c: tickPartnerToilet`. El
jugador queda quieto mientras corre el tiempo. La cámara va al baño en 20 cuadros. El compañero corre a los dos puntos
del baño (`TOILET_DATA`, que el paquete base trae en `maps.yaml`, `toilets`) y hace allí la animación del baño. Al
acabarla, el compañero hace sus necesidades (`handleToilet`), la cámara vuelve y el compañero vuelve andando al primer
punto. Entonces suena el sonido del baño. Sin `field_items.toilet_walk`, o en un mapa sin puntos de baño, el compañero
va donde está, como antes.

Igual: los puntos de `TOILET_DATA` van en los ejes del original, con la z al revés que el mundo
(`MapToilet::firstPoint`/`secondPoint`, `core::fromOriginalAxes`), y el compañero corre a ellos sin chocar con el
mapa (`CareWalks::walkTo`: en el estado 6 el clip lo lleva sin `partnerTickCollision`), así que entra en la caseta.
Antes la z no se giraba: en twna02 el compañero corría hacia (−2122, −1930) en vez de (−2122, 1930), se atascaba a unas
3800 unidades y la cámara se iba a un sitio vacío del mapa, así que la animación del baño no se veía. Medido en el
original (2026-10-31, `01_field_outside_jijimon_house`, twna01, el mismo baño 8, condición 8 y el jugador en la
casilla (32, 75)): `species_a` corre desde (−1650, −2400) y pasa al segundo punto al pisar la casilla del primero, en
(−2115, −1939), unos 45 vblanks después; llega a (−2251, −1266), ya dentro de la caseta, y hace la animación 10 (51
fotogramas) con la cámara encima; luego vuelve andando (animación 2) al primer punto. dwe con la partida del usuario
(twna02, `species_a`): la cámara va a la caseta, el compañero entra, hace la animación 10 sobre el retrete y vuelve, sin
atascos (`dwe_assets_tests`: "a toilet's points turn the original's z the other way into world space"; `field_tests`:
"a care walk to a point goes through walls and ends on the point's cell").

### Arreglos de colisión

La colisión del original tiene celdas mal en 73 mapas ([fallos del original](../../architecture/game-variants.md#fallos-del-original)).
`field/collision_fixes.yaml` del paquete del juego (esquema `field_collision_fixes.schema.json`) lista cada una:

```yaml
  - {map: <id del mapa>, cell: [columna, fila], original: <valor en el disco>, fixed: <valor>, reason: "..."}
```

`FieldFeature` carga la lista en `game::field::Field::setCollisionFixes`; `Field::enterMapAt` y `Field::setCollision`
la aplican sobre la colisión del mapa (`applyCollisionFixes`). Una celda cambia solo mientras tiene `original`, así
un mod o un disco con otros datos conserva su valor, y el campo registra cada entrada saltada. `columna` va a lo largo
de x y `fila` a lo largo de la z del original, las mismas celdas que `originalCellAt`; 0 es libre, 128 es sólida y los
demás valores son disparadores (`field/triggers`). Las 175 celdas vienen de dw1horizon (MIT). Pruebas:
`collision_fixes_tests` (la tabla solo se aplica sobre su valor original y, con `DWE_CONTENT`, cada valor original es
el del disco).

### Baños extra

Mejora opcional, apagada por defecto, que propuso un probador para no tener que volver siempre al mismo baño. El
ajuste `extra_toilets` (fila «Baños extra», «Extra toilets» en inglés, pestaña Juego, guardado en los ajustes del
usuario) llega a `game::field::Field::setExtraToiletsOn`. Las casetas salen de `field/extra_toilets.yaml` del paquete
del juego (esquema `field_extra_toilets.schema.json`). Cada entrada da todo lo necesario:

- **La caseta dibujada.** `FieldProps::showExtraToilets` la pone con `setProps`, el mismo camino que los objetos de la
  historia: un modelo 3D en la escena del mapa, con profundidad frente a los personajes y a las capas del fondo, y la
  luz del mapa. El modelo es `props/toilet_booth`, nuestro: una caseta de madera de pocos polígonos, abierta por
  delante, con el asiento a la vista, tejado inclinado hacia atrás y una placa con un dibujo de un váter (sin texto). Lo genera `packages/tooling/art/make_toilet_booth.py` (solo biblioteca
  estándar, siempre igual); está en el espacio del mundo, +Y arriba, sobre 200 × 200 y con el frente hacia +Z.
- **Las casillas.** Al entrar en el mapa (y al encender la opción), las casillas libres bajo la caseta se vuelven
  sólidas y las de la franja de delante (dos casillas de fondo, tan ancha como la caseta) toman el valor del baño
  (120, `field/triggers`). Las paredes, los warps y los demás disparadores quedan como están. Al apagarla vuelven a
  estar libres y la caseta deja de dibujarse.
- **La rutina del baño.** `FieldToilet` ve la casilla; si es de una caseta (`Field::extraToiletAt`), el compañero
  corre al punto justo delante del frente (`ExtraToiletFront`, 200) y entra hasta el centro, en vez de ir a los puntos
  del mapa. Esa carrera no choca con el mapa (`CareWalks::walkTo`), así que entra aunque la caseta sea sólida.

La lista trae una caseta: trai00 (el gimnasio verde), en la hierba junto a la valla, a la izquierda del cartel, en
(−800, −3400) y abierta hacia la cámara y el camino (3584). Comprobado en vivo: se ve desde la cámara del mapa, el
jugador choca con ella y el compañero que necesita ir corre delante, entra y queda tapado por la caseta.

**Añadir una caseta.** Basta una línea más en `toilets` de `packages/content/packs/game/field/extra_toilets.yaml` (o en el mismo
archivo de un mod):

```yaml
  - {map: <id del mapa>, position: [x, z], facing: <0-4095>}
```

- `position` es el centro de la caseta, en los ejes del original (los de `place()` en la consola y los de la tabla de
  mapas). En una esquina de casillas (múltiplos de 100) ocupa justo 2 × 2.
- `facing` es la rotación Y del original hacia la que mira el frente abierto. Con un cuarto de vuelta (0, 1024, 2048,
  3072) encaja en la rejilla; en diagonal, 512 por ejemplo, también ocupa cuatro casillas y deja cinco delante.
- `model` (opcional) cambia el modelo de esa caseta. El de todas es la clave `model` de arriba.
- Para buscar el sitio, el MCP `dwe` (`start` con `scene`, luego `place` y `screenshot`) o la consola sirven: el sitio
  debe estar libre en la rejilla y tener libre la franja de delante.

Pruebas: «an extra toilet's booth is solid and its front takes the toilet trigger only while on» (`NpcTalkTests.cpp`);
«extra toilets read their booth's map, place, facing and model, and refuse a bad one», «an extra toilet's booth stands
on 2 x 2 cells and its trigger strip is in front» y «the game pack's field data is valid», que además carga cada
modelo (`rules_tests.cpp`).

### Recogida de cacas

Una mejora opcional, activa por defecto (el modo Clásico la apaga). El ajuste `poop_cleanup` (fila «Recoger cacas»,
"Poop cleanup" en inglés, pestaña Juego, guardado en los ajustes del usuario) enciende o apaga
`session::PoopCareAdapter`; apagada no dibuja, no retiene y no dice nada, y el juego es el original. `FieldCare`
(`field_care.hpp`) la lleva en el campo: el aviso de Recoger junto a una caca (con el kit) y el de Tirar junto a una
caneca (con la bolsita no vacía), el agacharse con el clip de recoger del ruleset, las canecas de `field/trash_bins.yaml`
dibujadas con `setProps` (cada una con su modelo) y sólidas en cada entrada al mapa, los vecinos reclutados de File City
que se cruzan y los ajustes `poop_care.*` del espacio `carer` de la API de interfaz (pantallas `care_hud` y
`care_achievements`). La recogida de un invitado en cooperativo espera la respuesta del anfitrión
(`FieldPileShare::scoop`). Las reglas, los mapas de las canecas y los premios están en
[Recogida de cacas](../../reference/poop-care.md); el modelo es [`game/carer`](../game/carer.md).

### Zona del evento de Angemon

Una mejora opcional, activa por defecto, pedida por un tester. En el original, el evento de Angemon en la planta baja
del Santuario de Hielo (icsa01, script 93, sección 0x05: «¿Oh? Sobre esa estatua…», Angemon se une a la ciudad) solo
se juega como sección de llegada de la escalera que sube desde el pasadizo de la trampilla: la sección 0x33 del script
94 hace `warp_to(97, 1, 5)` cuando el trigger 322 (la luz de Angemon, tomada en el último piso) está activo. Volver
por el teletransporte a la planta 0 (script 97, sección 0x36, `warp_to(97, 2, 255)`) o por la puerta desde frzl05 no
corre ninguna sección, y la franja del pasillo (celdas de valor 52, filas 47-48, x −800..800, z 100..300; sección
0x34) solo juega el hallazgo del compañero (323/324). Así que el jugador tiene que bajar por la trampilla y volver a
subir. Medido en el original (2026-11-17, `w97_icsa05_after_win` con 322, 323 y 324 activos): el teletransporte de
icsa05 deja al jugador en (0, 0) de icsa01 con el compañero en (0, 200), y cruzar la franja no inicia nada (el
trigger 220 sigue limpio). dwe hace lo mismo con la opción desactivada.

El ajuste `angemon_event_zone` (fila «Angemon en la planta baja» de [más opciones](#mas-opciones) del menú de
desarrollo, guardado en los ajustes del usuario) llega a
`session::StoryScenes::setImprovement(StoryImprovement::AngemonZone)`. El parche de historia
`story/patches/angemon_zone_093.lua` del pack del juego envuelve la sección 0x34: pregunta a la rutina 261 del motor
(el número de la mejora en la variable 254, la respuesta ahí: 1 activa, 0 no) y, activa, con 322 activo y 220 limpio,
salta a la sección 0x05; si no, corre la sección del original. El evento es el del original, desde donde el jugador
cruce la franja. Tests: «routine 261 tells a story patch whether a story improvement is on» y «the Angemon zone patch
plays the event on the corridor band once the light is freed» (`story_improvement_tests.cpp`). Comprobado en vivo
(dwe, `icsa01,2` con 322, 323 y 324 puestos): el teletransporte deja en (0, 0) con el partner en (0, 200), como el
original; con la opción activa, entrar en la franja reproduce el evento hasta el final (trigger 220 puesto);
desactivada desde la pestaña Juego, la franja corre la sección del original y no empieza nada.

### Whamon en el agua

Una mejora opcional, activa por defecto, pedida tras el reporte de un tester. En el original, Whamon (entidad 5 de la
Cueva de la Playa Secreta, ogre10, script 136) aparece al fondo en (752, 4022), fuera de cámara, y solo llega al agua en
(1457, 2916) cuando el trigger 224 (el evento de Ogremon) está activo: la sección de entrada del mapa (0xFE) lo desliza
ahí, y las secciones de llegada del viaje (0x3C, el primer viaje desde frzl16; 0x3D, desde el script 162) hacen lo mismo
cuando el jugador llega a lomos de él. Antes de 224 el jugador ya puede hablarle desde las celdas de confirmar de la
orilla (valor 81, sección 0x51: «Going back to the city?») sin que se vea en pantalla. Medido en el original por w112c
(2026-11-19, hoja `_work/tmp/w112/sheets/whamon.png`): en la celda de confirmar con 224 limpio, Whamon sigue en (752,
4022) y la pregunta sale sin Whamon a la vista; dwe hace lo mismo con la opción desactivada.

El ajuste `whamon_in_water` (fila «Whamon en el agua» de [más opciones](#mas-opciones) del menú de desarrollo,
guardado en los ajustes del usuario) llega a `session::StoryScenes::setImprovement(StoryImprovement::WhamonInWater)`.
El parche de historia `story/patches/whamon_water_136.lua` del pack del juego envuelve la sección 0xFE: con 224 limpio
pregunta a la rutina 261 por la mejora 2 y, activa, a la rutina 262 del motor por la sección de llegada que corre tras
la entrada (`game::story::StoryRunner::arrivalAhead`, respuesta en la variable 254, 0xFF ninguna). Al entrar andando o
al cargar partida con la opción activa, gira a Whamon a la rotación 3584 (la cabeza hacia la orilla), espera un
fotograma (un deslizamiento pedido en el mismo hueco terminaría el giro) y lo desliza hacia (1500, 2800) en 8
fotogramas, esperándolo; mantiene su clip de reposo. Un deslizamiento puede pararse hasta un paso más allá de su punto
(tamer.c: tickEntityMoveTo; el deslizamiento de 2 fotogramas a (1457, 2916) del original tras 224 deja a Whamon en
(1809, 2363)), así que los 8 fotogramas dejan eso a (93, −152) como mucho. Ese punto queda frente a la celda de
confirmar (885, 1561), fuera de las celdas transitables de la orilla y lejos de la máquina verde (objetos 29 a 56 en
torno a (160, 2200)). Después corre la sección del original. Tras 224, al llegar en el viaje (0x3C, 0x3D) y con la
opción desactivada, la sección es la del original, así que las escenas de llegada y el sitio de después del evento no
cambian; hablar y el viaje (sección 0x51) son los del original. Tests: «the map's entry section knows the arrival
section that runs after it» (`story_runner_tests.cpp`), «routine 261 tells a story patch whether a story improvement
is on», «routine 262 tells a map's entry section the arrival section that runs after it» y «the Whamon patch puts
Whamon in the water before the Ogremon event» (`story_improvement_tests.cpp`). Comprobado en vivo (dwe, 2026-11-19,
`ogre11,0` con 224 limpio y luego `warp("ogre10 0")`): la rutina 262 responde 255, Whamon acaba en (1589, 2654) con
rotación 3584, en el agua junto a la orilla, y confirmar en (885, 1561) muestra «Going back to the city?» con Whamon a
la vista; «I'm going back» viaja como antes. El primer viaje desde frzl16 (175 y 352 puestos) corre la entrada con la
rutina 262 respondiendo 60, el parche no hace nada y la sección 0x3C se juega como la del original (Whamon en (1465,
2906), rotación 0). Hoja: `_work/tmp/w112/sheets/whamon-improvement.png`.

## Técnicas potenciadas

El ajuste `boosted_techniques` (fila «Técnicas potenciadas», «Boosted techniques» en inglés, pestaña Juego, activo por
defecto, guardado en los ajustes del usuario) llega a `session::BattleFighters::setBoostedMoves` en `applyPlayOptions`
de `PlaySession`, así que vale desde el siguiente combate. Activo, el compañero pelea con la técnica potenciada de su
especie cuando ya la conoce ([combate](../game/battle.md#tecnicas-potenciadas)). El Clásico Mejorado lo fija en
apagado. La pantalla de versus pasa el valor del anfitrión a la serie (`VersusScreen::setBoostedMoves`,
`SeriesSetup::boostedMoves`).

## Flechas de daño

El ajuste `damage_arrows` (fila «Flechas de daño», «Damage arrows» en inglés, pestaña Interfaz, activo por defecto,
guardado en los ajustes del usuario) es uno de los interruptores propios de la interfaz. La pantalla de combate publica,
junto a cada número, cómo le va a la especialidad de la técnica del golpe contra la del defensor
(`battle.damage.advantages`, `game::battle::advantageOf` sobre la suma de afinidades de la fórmula de daño, 30 la neutra
en las reglas del original): al menos 4/3 de ella es una ventaja, 5/3 una grande, 4/5 o menos una desventaja, menos de la
mitad una grande. `battle.numbers()` la da como `advantage` salvo con la opción apagada, y el documento de combate dibuja
una flecha verde arriba o una roja abajo tras las cifras, dos si la diferencia es grande. Los números no cambian, así que
la opción no oculta nada.

## Efectos del clima

El ajuste `weather_effects` (fila «Efectos del clima», «Weather effects» en inglés, pestaña Juego, activo por defecto,
guardado en los ajustes del usuario bajo `rules`) llega a `session::WorldWeather::setEffects` en `applyPlayOptions`.
Activo, el clima del campo cambia el juego: el daño de las técnicas por especialidad en los combates de campo (el HUD
del combate muestra el clima y lo que favorece y frena), las especies salvajes que trae cada clima y la felicidad del
compañero bajo el clima que a su especie le gusta o no (se ve en la página de estado del menú del compañero), y cansancio y una pequeña posibilidad de enfermar tras horas
al aire libre con lluvia, nieve o tormenta, cuánto pican los peces, y cuánta carne da la granja tras días húmedos o secos. Apagado, ninguna regla lee el clima. `PlayPresenter` mantiene
las estaciones de las reglas al paso de las del campo, y `--weather <kind>` fuerza también el clima de las reglas
([weather](../game/weather.md#efectos-del-clima)).

## Evolución salvaje

El ajuste `wild_evolution` (fila «Evolución salvaje», «Wild evolution» en inglés, pestaña Juego, apagado por defecto,
guardado en los ajustes del usuario) llega a `session::BattleFighters::setWildEvolution` en `applyPlayOptions`. Activo y
con un ruleset cuyo `battle_extras` tenga el bloque `wild_evolution`, `BattleAdapter` arma la forma siguiente de cada
enemigo salvaje (`wildFormOf`) y un enemigo más débil puede evolucionar una vez en el combate
([combate](../game/battle.md#extras-del-ruleset)). La pantalla de combate dibuja el NPC del enemigo con la especie nueva
(`SpeciesModels::showNpcSpecies`) y le devuelve el modelo de antes al terminar.

## Postura inicial

El ajuste `battle_start_stance` (fila «Postura inicial», «Starting stance» en inglés, pestaña Juego, valores
`aggressive`, el de por defecto, `hold`, `distance` y `guard`, guardado en los ajustes del usuario) llega a
`session::BattleFighters::setStartStance` en `PlaySession::applyPlayOptions`, y la petición de combate lo lleva a
`game::battle::BattleSetup::startStance`: un combate Folder empieza con el compañero en esa postura
([Folder](../../architecture/folder-battle.md#la-tira)). Classic no tiene posturas y lo ignora. `BattleScreen` deja
pasar una postura Folder durante la entrada, que no acepta ninguna otra orden. En el cooperativo el compañero de cada
jugador empieza en la postura de ese jugador: el perfil `coopFighter` de un invitado la lleva al anfitrión
(`session::VisitingPartner::startStance`, protocolo 17), que fija el `AllySetup::startStance` de cada aliado.

## Dificultad cooperativa

Una mejora opcional, estándar por defecto, solo para el cooperativo
([dificultad cooperativa](../../architecture/coop-difficulty.md)): el original no tiene juego en línea, así que
desactivada deja sus números. El ajuste `coop_difficulty` (fila «Dificultad cooperativa», «Co-op difficulty» en inglés,
pestaña Juego, valores `off`, `standard` y `hard`, guardado en los ajustes del usuario) lo lee
`PlaySession::applyPlayOptions` en `PlaySession::coopLevel()`. En el anfitrión, `HostBattles` se lo pasa a
`BattleScreen::setCoopScaling` con el número de ayudantes (jugadores del mapa cuyo compañero no pelea), y la petición de
combate lo lleva a `game::battle::BattleSetup::coopScaling`. Un combate con un solo compañero y sin ayudantes es el del
original sea cual sea el ajuste. Solo cuenta el valor del anfitrión: su juego corre todos los combates cooperativos.

## Felicitar y regañar

«Felicitar» y «Regañar» del menú del campo (Tab) juegan la escena del original (`partner.c: partnerTickPraiseScold`,
`tamer.c: tamerTickPraiseScold`, en `partner/field/PraiseScoldCall.cpp`). El menú se cierra, el jugador queda quieto mientras
corre el tiempo y el compañero se acerca hasta quedar a su lado; los dos se miran. Como al dormir, el campo sujeta al
jugador (`FieldHolds::holdForCare`) y, si el compañero no está ya a su lado, lo lleva andando en línea recta hasta menos de
2,5 radios (`walkToRange`; `partner.c: partnerTickPraiseScold` estados 0 y 1, `getPartnerTamerCloseness` igual
a 2). Antes el compañero solo seguía al jugador, y el seguimiento se para entre 2,5 y 3,5 radios: un compañero quieto
a esa distancia no llegaba nunca y la escena no acababa. Al felicitar suena `playSound(0,
14)`, el jugador hace la animación 38 (la 39 si el compañero es campeón o más, salvo `species_ba`, `species_au` y
`species_az`, que son bajos) y el compañero la 11. Al regañar suena `playSound(0, 13)`, el jugador hace la animación 7 y
el compañero la 12, o la 25 si el regaño llega justo después de un rechazo o de una caca en el suelo
(`ITEM_SCOLD_FLAG`). Al acabar la animación del jugador cuenta el elogio o el regaño (`handlePraiseScold`: disciplina y
felicidad), el jugador vuelve a estar de pie y la escena termina cuando la animación del compañero acaba su primera
vuelta. Los sonidos de esas animaciones suenan como los de cualquier clip del campo (`FieldCamera::playClipSounds`). Las
animaciones están en `field_items.praise_scold`; sin ese bloque, el elogio o el regaño cuenta en cuanto el compañero
llega, sin animaciones, como antes.

Medido en el original (2026-10-30, `species_a` junto al jugador en twna01, el campo a 20 fotogramas por segundo):

| Caso | Gesto del jugador | Respuesta del compañero | Cuenta en | Escena | Cambio |
|---|---|---|---|---|---|
| Felicitar | 38, 45 cuadros | 11, 51 cuadros | cuadro 46 del compañero | 50 cuadros | felicidad +7, disciplina -5 |
| Regañar | 7, 17 cuadros | 12, 41 cuadros | cuadro 18 | 41 cuadros | felicidad -10, disciplina +2 |
| Regañar tras un rechazo | 7, 17 cuadros | 25, 17 cuadros | cuadro 10 | 25 cuadros | disciplina +8, felicidad +3 |

En dwe las mismas animaciones con sus sonidos (la 11 suena en sus cuadros 12, 23 y 39; la 12, en el 10) y el mismo
orden: el gesto, el elogio o el regaño al acabarlo y el final con la respuesta.

Diferencias con el original: las animaciones empiezan en el mismo tick en que el compañero llega; en el original, el
del jugador empieza un fotograma después (el compañero pone al jugador en el estado 13 o 9 y el jugador lo atiende en
su siguiente tick). Una evolución especial tras el elogio o el regaño (`handleSpecialEvolutions(3)`) espera a que acabe
la escena, como en el original. El regaño tras un rechazo cambia la felicidad con un valor sin inicializar en el
original (+3 en las dos medidas); dwe usa 0 (`care.yaml`, `boosted_scold_happiness`).

## Las cacas en el suelo

`FieldPoop` (`care/field/FieldPoop.cpp`) coloca en el mapa los montones que el compañero deja (`partner_impl.c: createPoopPile`):
con el campo libre, cada montón pendiente de la sesión (`PoopAdapter`) va a la casilla delante del compañero según hacia
dónde mira, o a una vecina al azar si ya hay uno. Cada fotograma pasa a `FieldProps::setProps` los montones del mapa: el
modelo de `poop_piles.look.model` en el centro de su casilla, a la altura del compañero y a la escala de su tamaño entre
`model_size` (`renderPoop`). Sin la sección `poop_piles` los montones se guardan pero no se ven.

Color (Igual, medido en `twna01` con un montón puesto por RAM en `WORLD_POOP`): el montón es marrón y opaco
(texels 148,99,41 / 132,74,24 / 115,57,8 de la paleta (96, 501), sombreado gouraud cerca de 1.0) con una sombra que
oscurece el suelo. `ETCNA/UNTI.TMD` marca sus primitivas semitransparentes en modo resta, pero la consola solo mezcla
los texels con STP: el montón no tiene ninguno y la sombra sí. Lo resuelve el extractor (versión 9, ver
[semitransparencia por texel](../../formats/models.md)); con un `unti.glb` de antes el montón sale negro. La caca
gigante de `gomi02` (`ETCNA/TRY.TMD`) no es semitransparente y no cambia.

`FieldStoryProps` (`field_story_props.cpp`) dibuja lo que la historia pone en el campo además del mapa y sus personajes
(`session/story_props.hpp`): la vagoneta del Drill Tunnel delante del compañero, a su radio más 100 y girada como él
(`map_object.c: renderDirtCartModel`), el montón de tierra de tunn05 a la escala de su tamaño y la roca de tunn06, todos
con `FieldProps::setProps` (un juego de sitios por modelo); los quita al entrar en otro mapa (`unloadMapParts`).
Lleva el fundido a blanco de las rutinas 45 y 46 (`game::field::WhiteFade`) a 20 fotogramas por segundo y lo pasa a
`render::ScreenFade::setWhiteness`; el tono sale del de `Field` y vuelve a él, porque el original comparte `FADE_PROGRESS`
entre los fundidos, y un cambio de mapa quita el blanco (`fadeToBlack` borra el objeto 4005).
La carga del jefe final de la rutina 40 la pasa a `BossArrivalScene` (`boss_arrival_scene.cpp`), que lleva
`game::field::BossArrival` a 20 fotogramas por segundo: quita al jefe de lo dibujado (`MapNpcActors::setHiddenNpcs`, el
`isOnMap = 0` de `EAB_startBuildup`), dibuja los anillos de `ETCHI/BOSS_EFE.TMD` girados media vuelta donde está, a la
escala de cada fotograma y teñidos a 0x3c/0x80 (`EAB_setModelColor`, con el tinte de `PropPlace`), y pone
el zumbido retenido de la ranura 8 (`playSound2(8, 0)`); al entrar en otro mapa lo quita todo.
La rutina de compañero 8 (el estado 18 del jugador en el original) la juega la misma `BossArrivalScene` desde `StorySceneGlue`:
la llegada pone un `FieldStage` con la pantalla restada a negro (`EAB_renderFlash`, un cuadro sustractivo delante de
todo), el escenario, el jugador y el compañero ocultos y solo el jefe (`FieldStage::shownNpc`) con sus anillos
(`shownProps`), la cámara girando alrededor del hueso raíz del jefe (`EAB_calculateCameraOrbit`, con la proyección del
mapa) y las partículas como cuatro líneas lejanas; pone las animaciones 0x21 y 0x33 del jefe como un `play_animation`
y los sonidos 1, 2 y 3 de la ranura 8. Al acabar devuelve el escenario y la historia sigue
(`StoryScenes::partnerSceneFinished`). Prueba con la ruta `_work/routes-e2/boss-arrival/route-mgen99.yaml` (partida
nueva en mgen99 con todas las etapas): carga, llegada y combate contra el jefe.
Mueve el temblor de la rutina 34 (`screen_shake.hpp`: `ScreenShake`) a 20 fotogramas por segundo, lo pasa a la cámara
(`MapView::setShake`) y dibuja su cuadrado rojo sustractivo sobre la escena con `StoryOverlay::setStoryScreenPrims`
(delante del mapa y de los personajes, detrás de la interfaz), y lleva un
sprite del mapa al nodo de un personaje (`spawnSpriteAtEntity`, con `ActorPoses::entityNodePoint` y
`MapLayers::spriteSize`). La burbuja de humor de la rutina 28 (`mood_bubble.hpp`: `MoodBubble`) crece y sube a 20
fotogramas por segundo y se dibuja con `StoryOverlay::setStorySprites`: un cuadro aditivo de la imagen
`map/<mapa>/texture4/000` en el punto de condición de la especie (`conditionFx` y `entityNodePoint`); con
un contenido extraído sin `condition_fx` no sale. Como en el original (`translateConditionFXToEntity` lee
`CONDITION_FX_OFFSETS[getOriginalType(tipo)]`), una variante toma el punto de su tipo original
(`condition_point.hpp`: `conditionPointRow`, con `effects.original_types` de las reglas de combate): dos de los cuatro
clientes de la tienda del cañón (tipos 93 y 99, que el original lleva a 57 y 25) tienen su propia fila a cero (nodo 0
sin desplazamiento, la raíz del modelo) y la burbuja quedaba dentro del cuerpo. Lo mismo vale para el veneno y la
confusión de los enemigos en combate y la mariposa del compañero.

Una caca en el campo tiene su escena (`partner.c: tickWildPoop`, estado 7), con `poop_piles.wild`: el jugador se para y
mira al compañero, que corre hacia él hasta su distancia de correr (`CareWalks::runUp`), se agacha (`squat_clip`),
deja el montón delante de él y hace `after_clip`; luego el jugador queda libre. La escena empieza cuando el compañero
tiene una caca esperando (`PartnerToilet::wildPoopDue`); el montón y sus efectos (error de cuidado, ánimo, peso) llegan al
dejarlo (`SessionCare::leaveWildPile`, `handleWildPoop`), y la posible bajada del nivel de domador al acabar
(`SessionCare::finishWildPoop`, subestado 3), como en el original. Sin `poop_piles.wild` todo llega a la vez. La caca de
una noche de sueño sale sin escena (`handleSleeping`). Con `poop_piles.eat`, un compañero que come cacas (`care.toilet.poop_eaters`) busca con el
campo libre un montón del mapa con el jugador a menos de `small_reach` de su centro en x y en z (`large_reach` desde
el tamaño `large_from`; `tickPoopDetection`), va andando a él, hace `eat_clip` y se lo come (`handleEatingPoop`). Las
dos escenas dejan correr el tiempo y cierran el menú de pausa.

## La escena de evolución

`EvolutionScene` (`evolution/scene/EvolutionScene.cpp`) juega `evl.c: EVL_tickEvoSequence` cuadro a cuadro: el mapa, el jugador y los
demás se funden a negro en 0x20 cuadros (`EVL_fadeClutBank0/1`, `FieldStage::sceneryDarkness`, que oscurece el fondo,
las capas y los modelos), la cámara gira alrededor del compañero y en el cuadro 0x6A empieza el estallido. Los efectos
van en `EvolutionEffects` (`evolution/scene/EvolutionEffects.cpp`, sin estado del motor, con pruebas) y se dibujan como primitivas del
original sobre la escena (`ScenePrimDrawer`, `scene_prims.cpp`):

- Cuadrados verdes en el suelo a los pies del compañero, nueve de cada 18 cuadros (`EVL_D_80063F28`, `EVL_spawnParticle`,
  `EVL_tickParticle`): crecen de 8 a 0x9C4, se apagan en 0x56 cuadros y van detrás de todo.
- Los huesos se rompen en el orden que se sortea al empezar (`EVL_initEvoSequence`, `rand() & 0xFFF` por hueso): los
  de la tabla `EVL_D_80063EFC` y luego uno por cuadro de 0x9B a 0x11B; los huesos sin objeto se saltan. Cada rotura
  suena (ranura 8, efecto 2 a 4), pasa el hueso a alambre, lanza sus caras como trozos 0x1F cuadros
  (`EVL_buildShardSet`, `EVL_tickShardSet`), un rayo desde el hueso 1 que dura hasta el cambio (`EVL_tickSpark`,
  `DEFEFF` paleta 1, aditivo) y un destello (`EFECreateFlash`, modo 1).
- El cuerpo se aclara de 0x70 a 0xCD con un factor al azar por canal (`ModelInstance::lift`).
- En los cuadros pares de 0xD7 a 0x11B, destellos grandes sobre el hueso 1, delante o detrás según el cuadro
  (`SPOT256`, `renderEFEFlash`; su seno es el de `math.c`, 512 por vuelta).
- En 0x11C cambia el modelo; la forma nueva sale en alambre y se rellena de 0x126 a 0x14E (`renderWireframed`,
  `WIREFRAME_RNG_TABLE`); en 0x162 se repone el campo.

Medido en el original (forzado con la hora en `twna01`) y comparado por fotogramas con dwe en las mismas fases.

- Igual, medido en el original (2026-11-04, estado `01_field_outside_jijimon_house` con `EVOLUTION_TARGET` 5): al
  acabar el fundido (cuadro 0x20 del estado 0, 99 vblanks después de `EVL_initEvoSequence`)
  `EVL_setOtherEntitiesVisible(0)` saca del mapa al jugador y a las dos NPC (la copia `EVL_D_80068938` guarda 1 en
  las entidades 0, 6 y 8) y deja al compañero; en el estado 3 `EVL_setOtherEntitiesVisible(1)` los repone. dwe pone
  `FieldStage::sceneryHidden` en el mismo cuadro (`showsPlayer`, `showsNpcs`) y lo quita con `stage_ = {}`
  (`restoreScenery`). La etapa solo enmascara el dibujo, así que quien estaba oculto antes de la escena
  sigue oculto después, como con la copia del original.
- Igual (2026-11-08, informe de un probador: «el sonido de la evolución no se va hasta cerrar el juego»): en el
  estallido (0x6A) suenan los efectos 1 y 0 de la ranura 8 (banco 18), cuyas muestras se repiten en bucle hasta que algo
  las para; el original las corta en el cuadro 0xD6 con `stopSound` justo antes del rugido (efecto 5, sin bucle). dwe
  las tocaba sin guardar sus voces y no las paraba nunca. Ahora la escena guarda cada sonido que toca
  (`HeldSceneSounds`, `scene_sounds.cpp`, el mismo que usa la muerte), los para en 0xD6 antes del rugido y para lo que
  quede al acabar o al saltarla (`skip_evolution`: un salto antes de 0xD6 también cortaba en dwe el bucle a medias).
  Pruebas: `scene_sounds_tests.cpp` («the burst's looping sounds stop with stopSound…»); en vivo, el registro muestra
  `thunkStopSoundMask` de los dos bucles en 0xD6 y al saltar en el cuadro 181.
- Igual (2026-11-09, informe del usuario: «el globo de evolución no aparece en todos los casos, tampoco con los
  trucos»): antes del fundido el compañero enseña un globo (`main/evl.c: tickEvoSequenceLoading` llama a
  `addConditionBubble(7)` al acabar su primera espera de 56 cuadros, cuando empieza el clip `ready`; `bubble.c`:
  `CONDITION_ICON_EVOLVING`, `CONDITION_SPRITES[9]`, los cuatro cuadros de `CONDITION_EVOLVING_FRAMES`). Sale con
  cualquier causa (natural, objeto, guion, virus, su vuelta y `evolve` de la consola o del menú de desarrollo), porque
  todas pasan por el estado 13 (`partnerTickEvolving`). dwe no lo dibujaba nunca: el globo del HUD solo enseñaba
  necesidades y se ocultaba con el campo parado, y la escena para el tiempo. Medido en el original (estado
  `01_field_outside_jijimon_house`, `EVOLUTION_TARGET` 5): `addConditionBubble(7)` desde `tickEvoSequenceLoading` y
  `frameCount` 15 a los 45 vblanks y 30 a los 90 (un paso por cuadro, a 20 por segundo, contando el cuadro en que
  nace); dura los cuadros 1 a 51 (crece en los 10 primeros, estalla en el 51) y desaparece antes del fundido. Ahora la
  escena cuenta esos cuadros desde el cambio a `ready` (`EvolutionScene::bubbleFrame`, `evolving_bubble.hpp`), la
  partida los publica (`hud.partner.evolving`, con el punto visible aunque el campo esté parado) a la altura de la forma
  que aún se dibuja (`drawnSpecies`: la sesión ya evolucionó al compañero; `addConditionBubble` lee la altura de la
  entidad sin cambiar), y el HUD pone la clase `evolving` en el globo en vez de las necesidades. El aspecto original lo
  dibuja con sus sprites (`ow-evolving`, paleta 2 de `FEEL_EF`); el moderno no enseña el globo, como con las
  necesidades. Pruebas: `evolving_bubble_tests.cpp`, `field_hud_view_tests.cpp` («the evolving bubble's frame goes to
  the field HUD…»), `ui_tests` («the evolving bubble shows over the partner…») y `EvolutionWaysTests.cpp` («every
  way to evolve reports one evolution…»); capturas en vivo con `evolve` desde la consola y desde el menú de desarrollo.
- Igual (2026-11-09): antes de la escena el compañero va andando hasta el jugador (`partner.c: partnerTickEvolving`,
  subestado 0: para la hora, cierra los menús, retiene al jugador, que se gira hacia el compañero, y pone el clip 2,
  andar; subestado 1: el compañero se gira hacia el jugador cada cuadro hasta que `getPartnerTamerCloseness() > 0`, a
  3,5 radios o menos, y entonces `getEvoSequenceState` lo deja quieto y empieza la primera espera de 56 cuadros). No hay
  tope de tiempo. Medido en el original (estado `01_field_outside_jijimon_house`, `EVOLUTION_TARGET` 5, compañero a
  1196 del jugador, radio 120): anda con el clip 2 unos 22 por cuadro en línea recta, atravesando la cabaña que hay
  entre los dos (solo lo mueve el impulso del clip, `anim.c: tickAnimation`, sin prueba de colisión); el jugador no se
  mueve con la cruceta ni abre el menú, la hora se queda quieta, el reloj y las barras se van, y `getEvoSequenceState`
  llega a 414 de distancia (≤ 420) en z −871 tras 109 vblanks. Si ya estaba a 3,5 radios o menos, la escena empieza en
  el primer cuadro. dwe empezaba la escena donde estuviera el compañero. Ahora `EvolutionScene` tiene la fase
  `Approaching`: en su primer tick (cuando otra escena de cuidado ya soltó el campo) retiene el campo con la hora
  parada (`holdForCare(true, CareClock::Stops)`), gira al jugador y manda andar al compañero sin chocar
  (`CareWalks::walkUp`, la marcha de `runUp` con el clip de andar y sin colisión); al llegar se miran y
  empieza `Glowing`, así que el globo sale a los mismos 56 cuadros de la llegada (`partnerBubblePlaced`: la retención
  no le quita el sitio, como sí en las escenas de cuidado). Al acabar suelta el campo. En dwe, mismo estado y mismas
  posiciones: llega a z −872 en unos 100 ticks, sin moverse el jugador ni abrir el menú con Tab. Diferencia: con un
  guion reteniendo el campo (rutinas 2 y 10) el compañero no anda, el guion lo mueve. Pruebas: `field_tests` («an
  evolution walks the partner up to its running distance…», con una pared en medio) y `evolving_bubble_tests` («the
  evolving bubble keeps its place while the walk up holds the partner»); capturas `evo-wait-*.png`.
- Igual: al empezar, `EVL_initShardSets`, `EVL_resetParticles` y `EVL_resetSparks` dejan libres los 30 grupos de
  trozos, los 100 cuadrados y los 16 rayos; `EvolutionEffects::start` empieza con las listas vacías y los mismos topes
  (prueba `a new evolution starts with none of the last one's objects and keeps the caps`). La alineación de la
  memoria de trabajo no aplica.
- Igual (2026-11-19, reporte de un tester: «al evolucionar no suena su propio grito sino el de la nueva forma»): los
  clips del compañero tocan sus voces desde el slot 3 (`anim.c: tickAnimation`, instrucción 0x4000, sound/vlall).
  `main/evl.c: getEvoSequenceState` llama a `loadVLALL` con la nueva forma: su vball llega al slot 4 al empezar la
  escena, pero su vlall solo se lee, y `evl.c:539` (`waitForSoundBufferLoading(3)`) lo pone en el slot 3 en el cambio
  (0x11C). Medido en el original (estado `01_field_outside_jijimon_house`, Agumon con `EVOLUTION_TARGET` 5): ningún
  sonido durante la caminata ni el clip `ready`; en 0x6A los efectos 1 y 0 del slot 8 y las roturas (2 a 4); en el
  frame 117 el clip de estallido (0xC) de Agumon toca `playSound(3, 0x32)` con el vlall de Agumon aún en el slot 3
  (ninguna subida al slot 3 hasta el vblank 23642, frame 0x11C); en 0xD6 `stopSound` y el rugido (slot 8, 5); en el
  estado 4 (frames 372 y 392) el clip `finish` (0xB) de Greymon toca `playSound(3, 0x31)` desde el vlall de Greymon.
  Así, el grito del estallido es el de la forma vieja y el de después del cambio el de la nueva. dwe evoluciona al
  compañero en la sesión antes de la escena y los slots 3 y 4 lo seguían enseguida: el grito del estallido (sonido
  0x32) sonaba desde el vlall de Greymon (`sound/vlall/002` en vez de `001`). Ahora la escena deja los bancos de la
  forma vieja en los slots 3 y 4 desde su inicio (`SessionAudio::keepPartnerSounds`, `SessionSound::keepPartnerBank`),
  devuelve el slot 4 al compañero en `getEvoSequenceState` (el inicio de `Glowing`) y el slot 3 cuando dibuja la
  nueva forma (`drawNewForm`, 0x11C), y suelta ambos al terminar o al saltarla. Todas las formas de evolucionar
  (natural, Numemon y Sukamon, objeto, virus, la vuelta por guion, la consola) pasan por el estado 13 y esta escena;
  la muerte y el renacer (`dooa.c`) cargan el vlall nuevo en el mismo momento en que cambia la forma, y los gritos de
  batalla no usan esto. Prueba: `session_sound_tests.cpp` («slots 3 and 4 keep the old form's banks while the
  evolution scene holds them»); en vivo, el estallido toca `slot=3 sound=50 bank=sound/vlall/001` y el clip `finish`
  `sound/vlall/002`.
- Igual (2026-11-23, reporte de un tester: al salir de la tienda del cañón mientras el compañero evoluciona la pantalla
  se quedaba negra): el original dibuja sus fundidos en cada cuadro (`fade.c: renderFadeIn`), sea lo que sea lo que
  lleva la lógica. La escena paraba el campo, así que el fundido de salida de un cambio de mapa por guion y el de
  entrada del mapa nuevo se congelaban hasta que acababa. Ahora un cambio de mapa pendiente sigue bajo la escena
  (`runFieldFade`), una escena que el guion sostiene empieza cuando el cambio ha llegado, y el fundido
  de entrada sigue bajo la escena y bajo los cuidados (`Field::tickCare`). Pruebas: `MapEntryTests.cpp` («a map change's
  fade in runs on while a care scene holds the player»); `packages/testing/autotest/route-evolve-warp.yaml`.

Suposiciones:

- Los objetos avanzan el mismo cuadro en que nacen.
- Las caras con textura del alambre no llevan luz; el aclarado no se aplica a los trozos.
- El orden de las caras dentro de un hueso es el de los grupos del modelo exportado.
- Los números al azar de los efectos usan una semilla propia, no la del juego.
- Los cuadros de los efectos son constantes del código, no del ruleset.

## Efectos del campo

`FieldEffects` (`field_effects.cpp`, sin estado del motor, con pruebas) corre los efectos propios del campo un cuadro del
original a la vez (los ticks lógicos del campo, `transition.frameSeconds`) y `FieldFeature` los dibuja con las mismas
primitivas que la evolución (`field/effects/FieldFx.cpp`). Las texturas son las de `ETCDAT/ETCTIM.BIN` con su bit STP
(`stpSceneImage`): solo los téxeles con STP se suman (`ScenePrim::stpMask`); el resto sale opaco. Todo se borra al
cambiar de mapa.

- Nubes de humo y polvo (`efe.c: createCloudFX`, `tickCloudFX`, `renderCloudFX`): 14 cuadros, altura, tamaño, columna
  y tono de sus tablas; hasta 60. Las piden el gimnasio (`GymPorts::addCloud`, `TRN_createCloudFXLine`) y cada caca que
  sale (`createPoopPile`).
- Chispas del gimnasio (`createParticleFX(0, 0, …)`, `tickParticleFX`, `renderParticleFX`): 0x13 cuadros, el destello
  (`SPOT256`, dos) solo en el segundo y 25 partículas que se abren con el seno de 512 por vuelta; hasta 4.
- Partículas de curación (`particle.c`): 44 cuadros; una espiral que baja desde encima de la cabeza (una partícula por
  cuadro durante 20) y, con los objetos grandes, un anillo de 4 por cuadro. Qué objetos las lanzan y cuáles llevan
  anillo está en `inventory.yaml` (`effects.healing_particles`); la medicina solo cuando cura la enfermedad.
  `PartnerItemUse::takeHealingParticles` las pasa a `PlaySession`.
- Mariposa (`butterfly.c`): mientras la única condición del compañero es estar distraído y está en su estado normal;
  vuela en círculo alrededor del punto de `CONDITION_FX_OFFSETS` de su especie (tabla de especies: `condition_fx`, un nodo
  del modelo y un desplazamiento) y bate las alas cada 2 cuadros.
- Humo de un personaje que desaparece (rutina 38, `overworld.c: createNinjamonEffect`, `renderNinjamonEffect`):
  `ObjectSmoke` mueve los 41 primeros objetos del mapa a la derecha y abajo con pasos al azar, los devuelve a su sitio
  al pasar de x 160, los pone en la entrada 10 de la tabla de orden (`MapDepthLayers::setOrderValue`) y los esconde a
  los 60 cuadros.
- Niebla de Misty Trees y de dos pantallas de la cloaca (`overworld.c: renderMist`, que llama `renderMapOverlays` en
  las pantallas 115-119, 121, 0xa3 y 0xdc): `MistLayers` (`field_mist.cpp`) y `FieldMistLayer::addMist`. Dos capas de la
  misma imagen, los 256 x 200 téxeles de la página de 4 bits en x 0x2c0 de la VRAM (la segunda imagen de 4 bits del
  mapa, o la única en la cloaca), estiradas sobre la pantalla de 320 x 240 y repetidas: la de atrás (paleta 0, tono
  0x96, B + F/4) se mueve con la cámara y deriva 1 px a la izquierda cada dos cuadros; la de delante, en espejo
  (tono 0x50, B + F), se mueve 12/10 de la cámara (truncado por cuadro, como el original) y deriva a la derecha; las dos
  filas siguen solo los movimientos verticales de la cámara. Va delante del mapa, los personajes y sus efectos (entrada
  20 de la tabla de orden) y detrás de la interfaz. La paleta de la capa de delante es la de `MIST_CLUT_Y` (columna /
  16: 1 en mist01-04 y 07, 5 en mist05) y la da la historia (`StoryScenes::mistOn`, `story_props.hpp:
  mistThisFrame`): el disparador 0x94 la deja en 8 / 12, sin color, y solo queda la capa de atrás; en la cloaca las dos
  usan la paleta 0 y el disparador 0x155 quita la niebla. Entre dos cuadros del original las capas siguen a la cámara
  para no temblar contra el fondo; en una ventana más ancha la niebla llega a sus bordes y no a las barras.

| Niebla | Original (medido 2026-11-03, mist01 y mist05) | dwe | Estado |
|---|---|---|---|
| Deriva parado | `MIST_X_OFFSETS[0]` -51 y `MAIN_D_80134228[0]` +51 en 100 cuadros de `PLAYTIME_FRAMES`; sigue con el menú abierto | -1 / +1 cada cuadro par (10 px/s) | Igual |
| Cámara | cámara +160 x, -47 y en 21 cuadros: capa de atrás -171 (-160 y la deriva), delante -177 con la deriva (12/10 truncado), filas +47 | misma cuenta (`FieldMistTests.cpp`) | Igual |
| Paletas | `MIST_CLUT_Y` 0x50 / 0x10 al llegar; 0xc0 / 0x80 unos cuadros después de poner el disparador 0x94 | 5 / 1 y 12 / 8 | Igual |
| Orden | cubre al jugador y al compañero; el reloj, las barras y el menú quedan encima | igual (contact sheet en `_work/tmp/w19-fog/`) | Igual |
| Al entrar en un mapa | la cámara anterior (`CAMERA_X_PREVIOUS`) da un salto de fase; se envuelve un paso por cuadro | igual, con la cámara de dwe | Suposición (no medido) |

- Reinicio de la animación de objetos del mapa (rutina 21, `overworld.c: resetMapObjectAnimation`):
  `restartObjectAnimations` (`story/scenes/StorySceneGlue.cpp`) pone a cero el reloj y el cuadro de los objetos 2D del mapa desde
  la variable 247, tantos como dice la 248 (`MapDepthLayers::restartAnimation`). Las chispas de la descarga de
  `species_ak` (`gias02`, objeto 41) salen así desde su primer cuadro.
- Cifras sobre el compañero en el campo (`entity_text.c: addEntityText`, `setCombatTextPosition`,
  `renderEntityText`): `FieldNumbers` (`field_numbers.cpp`) toma el daño que hizo `deal_damage`
  (`StoryGameOrders::takePartnerDamage`) y lo pone donde estaban los pies del compañero al añadirlo (en el campo no lo
  sigue); avanza una vez por cuadro del campo (1/20 s) con el mismo bote y la misma cola que las de batalla
  (`screens::DamageNumbers`), 31 cuadros. El documento `field_numbers` usa el estilo de las cifras de batalla de cada
  aspecto. Un combate que empieza las quita.
- `deal_damage` (`script_interp.c`, `scriptPauseGame(0xff)` antes del daño) congela el mundo en cuanto hace daño, no al
  girar los personajes: así la caída del jugador (animación 17) y la del compañero (40) llegan al final.

Medido en el original (2026-11-03, descarga de `species_ak` en `gias02`, script 68, sección 5, tres veces): cada descarga
quita el 20 % de la vida máxima (800 → 640 → 480 → 320) y enseña "160" sobre el compañero desde unos 10 vblanks
después hasta los 94; a los 104 ya no está (31 cuadros del campo ≈ 93 vblanks). Las chispas salen pequeñas a los 10,
grandes a los 18 y se van antes de los 30. El jugador retrocede unas 400 unidades y el compañero unas 380, y los dos
caen; la cifra sigue a la vista con el cuadro de texto abierto. dwe: la cifra se ve hasta +94 y no a +106, el jugador
retrocede 396 y el compañero 383, y las tres descargas dan 640, 480 y 320. Igual.

Las chispas (objeto 41 de `gias02`, cinco cuadros de 1 fotograma) siguen el orden de `renderMapOverlays`: el script las
reinicia (rutina 21), ese fotograma se dibuja el primer cuadro y solo después se cuenta, así que dura un fotograma entero;
`MapDepthLayers::restartAnimation` reinicia también el reloj de 20 fotogramas por segundo, que antes podía pasar al segundo
cuadro en el mismo fotograma. Medido en dwe tras el arreglo (2026-11-04, vblank a vblank desde la tecla): la cifra y la
chispa pequeña a +6, la grande de +13 a +15, ya no están a +19; en el original la cifra y la chispa pequeña a +8..10, la
grande a +16..18 y ya no están a +28. De la cifra a la chispa grande, 7 frente a 8: Igual dentro de un fotograma del campo.
Suposición: toda la escena empieza unos 2 a 4 vblanks antes que en el original (la tecla llega antes al script, no las
chispas), y el cuadro de texto se abre antes (+30 frente a +44..64; depende del giro de `species_ak`, no medido). Las cifras de curación con objetos
en el campo (`item.c`, `addEntityText`) aún no salen.

Medido en el original (2026-10-31): las nubes y chispas del gimnasio (`TRN_tickDefenseTraining`, estado
`trn_def_normal_bonus`) las crea una rutina de la lista de objetos y `tickObjects` las avanza el mismo cuadro, así que
se dibujan por primera vez en el estado 1 (la chispa enseña su destello en el segundo cuadro dibujado y dura uno menos);
la nube de una caca (`createPoopPile`) se dibuja primero en el estado 0. `FieldEffectBirth` lo distingue. Igual: la
partícula 0 del anillo de curación divide 512 entre 0 (`512 / (i * 13 / 4)`); el código del original no comprueba el
divisor (`div` sin `break`) y la división del procesador da -1 con un dividendo positivo, que es lo que se toma. Igual: las
50 direcciones de las partículas (`initializeParticleFX`) son las que el original tira al arrancar, medidas en
`FX_PARTICLE_DATA` (las mismas en una partida del campo y en una de combate).

Suposiciones:

- Los números al azar de los efectos usan una semilla propia, no la del juego.
- Una especie nueva sin `condition_fx` no tiene mariposa.
- La mariposa no se ha medido en pantalla (el estado de solo enfurruñado no se pudo forzar por RAM); sus números son
  los de `renderButterfly`.

Objetos del suelo y cofres al cambiar de mapa (#176): `map.c: changeMap` borra los objetos sueltos y los cofres
(`clearDroppedItems`, `unloadMap`) al cargar el mapa nuevo, antes de su guion de cabecera, que pone los del mapa nuevo.
`PlaySession` llama a `FieldItems::enterMap` con el mapa nuevo justo tras `FieldFeature::finishTick`, en el mismo punto.
Antes solo lo hacía `FieldItemsScreen::tick`, que no corre hasta que acaba el fundido de entrada: durante ese fundido
`FieldItemsScreen::show` seguía dibujando los objetos y cofres del mapa anterior en sus coordenadas, encima del mapa
nuevo. Prueba: `field_items_tests` "map.c changeMap: another map clears the last one's ground and chests, its own
stay"; en la captura cuadro a cuadro de room08 → twna01 con una carne soltada en room08, antes se veía sobre la hierba
de twna01 los 20 cuadros del fundido de entrada y desaparecía en el último; ahora no sale.

Volver a cargar el mismo mapa también los borra (`changeMap` llama a `clearDroppedItems` en cada carga). En el bosque
de la prueba del centauro (trop06, guion 18) la cabecera tira `store_random` siete veces y pone en siete casillas uno
de dos o tres objetos (50 % en las tres primeras, 30 % en las otras cuatro: 2,7 de media) mientras el disparador 236
(el centauro ya en la ciudad) no esté puesto; la rutina 25 que llama antes solo fija qué vuelve a la variable 0 al
acabar. Cada flecha que da al compañero, cada «Missed!» y cada fallo de carril devuelven al jugador con
`warp_to screen=17`, que recarga trop06 y vuelve a tirar. Medido en el original (2026-11-07, entrando en trop06 desde
`01_field_outside_jijimon_house` por RAM): primera entrada con 2 objetos (0 en (49, 53) y 16 en (67, 42)); tras la
flecha y «Let's go back» `DROPPED_ITEMS` queda vacío y la cabecera pone 3 (0, 16 y 1 en (50, 34)); con el disparador
236 puesto, ninguno. dwe ya los ponía al entrar andando y al cargar una partida, pero
`FieldItems::enterMap` solo borraba al cambiar a otro mapa: tras cada vuelta los objetos de la tirada anterior se
quedaban y la nueva se sumaba (dos en la misma casilla, hasta llenar los 11 huecos y perder las tiradas siguientes).
Ahora `PlaySession` llama a `FieldItems::loadMap` con el número de carga de `FieldFeature` (`mapSerial`), que borra en
cada carga, la del mismo mapa incluida; `enterMap` sigue sin borrar para quien solo nombra el mapa. Prueba:
`field_items_tests` "map.c changeMap: a load of the same map clears the last load's ground and chests". Otros mapas con
`spawn_item` en su cabecera comprobados en dwe: mayo01, trop01, miha03 y dgha01 tiran y ponen sus objetos y cofres.

## El campo detrás del menú

Al abrir el menú del juego (Tab) andando, el original pone al jugador y al compañero en su animación de reposo, la 0,
sea cual sea la que llevaban (el estado de andar del jugador y `overworld.c: setPartnerIdling`), y la sigue moviendo
mientras el menú está abierto (`partner.c: partnerTickOverworld` con `IS_IN_MENU`, el jugador en su estado de reposo,
el 6); los NPC se quedan quietos
(`NPCEntityTickOverworld` vuelve en el acto). `FieldClock` (`field_clock.hpp`) lo decide cada fotograma:
`MenuRest` con el menú (o la ficha del compañero abierta desde él), `Battle` en un combate, `Frozen` con cualquier otra pantalla.

| Medida (twna01, menú abierto corriendo) | Original | dwe antes | dwe ahora | Estado |
|---|---|---|---|---|
| Clip del jugador | 3 (correr) pasa a 0 al abrir | se quedaba congelado en mitad de la zancada | reposo desde su inicio | Igual |
| Clip del compañero | 4 pasa a 0 (según el decomp, también desde un clip de estado) | congelado | reposo (`FieldAnimation::Idle`) | Igual |
| Fotogramas del clip con el menú abierto | jugador 2 a 12 y compañero 2 a 6 en 60 refrescos | 0 | avanzan a 20 por segundo | Igual |
| NPC | quietos (`species_af` y `species_ac` sin cambiar de fotograma) | quietos | quietos | Igual |

Al cerrar el menú cada uno vuelve a lo que le toque (el paso del jugador o el seguimiento del compañero). Prueba:
`field_clock_tests.cpp`; comparación en `_work/tmp/w21-trfield/contact_sheet.png`.

En un combate los personajes del campo se quedan quietos, pero el escenario sigue moviéndose: el original dibuja el mapa
con `map.c: renderMap` cada fotograma diga lo que diga `GAME_STATE`, y su `overworld.c: renderMapOverlays` avanza los
temporizadores de los sprites animados y `renderMist` desplaza la niebla con `PLAYTIME_FRAMES`. dwe los paraba, y con
ellos el clima y las hojas de la estación que se dibujan encima, durante todo el combate. `sceneryMoves(FieldClock)`
mantiene ahora en marcha los sprites del mapa (`MapDepthLayers`), la niebla y el clima con `Running` y `Battle`; la pausa de
Start (`utils2.c: handlePause`, que da vueltas hasta la siguiente pulsación) y el menú de pausa lo siguen parando todo,
también en el campo.

| Medida (mayo00, combate con Agumon) | Original | dwe antes | dwe ahora | Estado |
|---|---|---|---|---|
| Temporizador de un sprite animado del mapa | 189 a 193 en 10 refrescos (`GAME_STATE` 1), 164 a 168 al empezar el combate | parado | sigue contando | Igual |
| `PLAYTIME_FRAMES` (deriva de la niebla) | 5070 a 5073 en 10 refrescos | niebla parada | se desplaza | Igual |
| El mismo temporizador con la pausa de Start | se queda en 17 durante 32 refrescos | en el campo la lluvia, las hojas y los clips seguían | parado | Igual |
| Lluvia y hojas (mejora, sin original) | no hay | quietas todo el combate, cartel de inicio incluido | caen | Mejora |

Prueba: `field_clock_tests.cpp` "a battle stands the characters but the map's sprites, mist and weather move on";
comparación en `_work/tmp/w112/sheets/battle-weather.png`.

## Líneas de los menús

`renderHorizontalLine` (`script_common.c:2386`) dibuja tres filas de un píxel: oscura (0x020202), gris azulada
(0xa08769, el rojo al final: `#6987a0`) y oscura. Medido en el original: filas 100-102 y 139-141 de la caja de
cantidad de la tienda de cartas, y 57-59 del menú de trueque. Antes el trueque y el transporte pintaban una oscura y
una gris clara (`#b0b0b0`), y la tienda de cartas solo la azulada; ahora las tres (`card_shop`, `trade_menu`,
`bird_transport`) llevan las tres filas. Igual.

## Apertura de los menús

Abrir un menú paraba un fotograma (#221). Medido con la ruta de medida (tienda, máquina de guardado, menú del juego,
ficha del compañero, objetos, jugador, opciones) en la RTX 2060, 1280x720, tres pasadas de cada binario alternadas:
el coste de CPU del fotograma más pesado de cada apertura (ticks, actualización, interfaz y grabado del dibujo, sin
contar la presentación). El resto de fotogramas de los menús ya cabían de sobra (interfaz 1,3 a 1,9 ms de media).

| Apertura (mediana de 3) | Antes | Ahora | Causa |
|---|---|---|---|
| Ficha del compañero, primera vez | 70 ms | 14 ms | el retrato (modelo y texturas) se cargaba en el primer fotograma de la ficha; ahora sigue a la forma del compañero y se carga al empezar la partida o al evolucionar |
| Menú del juego, primera vez | 22 ms | 12 ms | la página del jugador llegaba ya con el menú visible y cada ajuste cambiado redibujaba su pestaña (la Ciudad cuatro veces); ahora se publica justo antes de mostrarlo (`PlaySession::preparePauseMenu`) y el menú la dibuja una vez al abrirse |
| Ficha del compañero, siguientes | 13 ms | 9 ms | los dos ajustes que fija al abrirse redibujaban entero el menú del juego que deja (`pause_menu`: ya no) |
| Tienda, primera visita | 17 ms | 5 ms | cada tienda y servicio leía el listado de MAPHEAD (un cuarto de MB) en su primera visita; ahora se lee al cargar la partida y una vez por contenido |

Además el HUD redibujaba el minimapa con cada ajuste que no conocía: los cientos que publica la ficha del compañero al
abrirse costaban 5 a 7 ms; ahora solo lo hace con los que lee (`minimap`, `minimap_size`, `battle.active`). La ruta
de medida y las trazas quedan fuera del repositorio (`_work/tmp/w38-ui/`).

## Primer fotograma de una partida cargada

Cargar una partida paraba los primeros fotogramas (#325): el retrato del estado y los personajes que el mapa trae
en el primer tick (`ActorAnimation::followNpcs`) doblaban sus texturas en el momento, mientras el fondo se doblaba en su
hilo. Ahora los dos usan `ModelRenderer::setUpscaleInBackground`: texturas suavizadas al momento y las dobladas en
cuanto están, como el fondo. Medido con una ruta que carga la partida del primer tramo de la cadena (`--load`,
puente) y abre la ficha, en la RTX 2060:

| Primer fotograma tras `--load` | Antes | Ahora |
|---|---|---|
| Carga del retrato, build normal (3 pasadas) | 60 a 70 ms | 8 a 12 ms |
| Fotograma más lento al empezar, build normal (3 pasadas) | 408 a 440 ms (ticks 342 a 374 ms) | 108 a 117 ms (ticks 40 a 47 ms) |
| Carga del retrato, build `ci` (ASan) | 2372 ms | 426 ms |
| Fotograma más lento al empezar, build `ci` (ASan) | 13871 ms (ticks 12612 ms) | 4989 ms (ticks 2281 ms) |

Las texturas dobladas llegan unos 40 a 150 ms después en el build normal (6 a 8 s con ASan); la ficha se ve igual.

## Escena final

`EndingScene` juega la última escena (`call_partner_routine 6`, que pide la rutina 53; en el original, el tick final del
jugador con `endi.c`). La lógica es `EndingEffects`, a 20 fotogramas por segundo: el jugador
se dibuja con mezcla aditiva (`FieldStage::playerAdditive`) y sus colores bajan a negro del fotograma 1 al 60
(`ENDI_fadeClut`) mientras sale una chispa por fotograma sobre un hueso (80 en total); del 60 al 78 encoge a 0x999 y
crece a 0x1800 en el 80. Ahí suena el sonido 1 del banco de la rutina 52, las chispas dejan los huesos y suben juntas a
450 unidades por fotograma, 20 menos cada uno, hasta el 103 (5290 en total). En el 104 se para el sonido y desaparecen;
al fotograma siguiente la historia sigue (`SOME_SCRIPT_SYNC_BIT`), la rutina 53 acaba la partida y suena EDR. Las
chispas se dibujan como las partículas del campo (`FieldEffects::setGlows`, `renderFXParticle`), con color y tamaño
al azar en cada fotograma.

- En el decomp: `ENDI_startParticles` y `ENDI_clearParticles` son `EndingEffects::start`; `ENDI_getParticleBase` y
  `ENDI_setParticleBase`, la subida (`rise_`); `ENDI_tickEndingParticles` está vacía en el original (no aplica).
- Suposición: el orden del primer fotograma (el arranque y el primer avance van en fotogramas distintos) y las cifras
  están sacadas del decomp; falta medirlas en el original (`_work/tmp/measure-queue.md`).
- Diferencia: el original quita la sombra del jugador al empezar (`PLAYER_SHADOW_ENABLED = 0`); dwe la sigue
  dibujando mientras el jugador no se ha apagado del todo (`FieldStage::playerFade` mayor que 0).

## Nueva partida+

Una partida terminada puede empezar de nuevo con su historial. Cuando hay un guardado manual escrito tras el final
(`SaveFlow::clearedSave`, el `cleared` de la sección del campo), el menú principal muestra **Nueva partida+** bajo
Continuar; justo después del final (`TitleMenu::offerNewGamePlus`) el menú empieza en esa entrada. Al elegirla se
abren las ranuras vacías, como en una partida nueva (Esc vuelve); la partida nueva juega con el ruleset y el modo de
ese guardado, así que se salta las preguntas de modo y reglas, y la apertura hace sus preguntas como siempre.

El juego carga el guardado terminado más reciente, guarda su historial y empieza una partida nueva encima
(`session::startNewGamePlus`, `captureCarry`/`applyCarry`): la tabla (las especies criadas), las medallas (leídas
con `hasMedal`, puestas de nuevo como sus triggers de la historia), la colección de cartas, las técnicas aprendidas
(sumadas a las del nuevo compañero) y el nivel de entrenador. Todo lo demás empieza como en una partida nueva. El
guardado terminado queda como estaba. Sin guardado terminado la entrada no aparece y el título es el del juego base.

Un ruleset elige qué se conserva con `plus_keeps` en su `new_game.yaml` (`NewGamePlusKeeps`, `keptCarry`); el resto
empieza como en una partida nueva. Sin la clave se conserva todo, como arriba.

```yaml
plus_keeps: [chart, medals, cards, techniques, tamer_level, look]   # cualquiera de ellos; [] no conserva nada
```

## Retroceder y el rito del regreso

Dos extras de la máquina de guardado que enciende un ruleset con su sección `partner_rewind` (ningún ruleset base la
tiene, así que la máquina es la del juego base). Encendidos, la máquina los pregunta antes de sus cuadros de siempre,
cada uno con una pregunta de sí o no que empieza en no (Esc responde no):

- **Retroceder** (`devolve: true`): el compañero vuelve a la forma que tenía antes, con la evolución de siempre, y
  hay que entrenarlo de nuevo. Recupera las estadísticas con las que llegó a esa forma, con HP y MP llenos; sus
  técnicas se quedan. La máquina recuerda las últimas cinco formas y sus estadísticas de llegada (`PartnerRewind`,
  guardadas en la sección `partner_rewind` como `line`, `line_stats` y `arrived`), un uso cada una; un renacimiento
  las olvida. Una forma recordada sin estadísticas (un guardado de antes de que se registraran) queda con las que da la
  evolución. Con `devolve_needs_new_game_plus` (por defecto) solo se ofrece en una partida empezada como
  [Nueva partida+](#nueva-partida).
- **Rito del regreso** (`rite_from_level`, 4 para Campeón): un compañero de ese nivel o más puede terminar su vida
  por elección. Muere de muerte natural al cerrarse la máquina (pasada la hora que lo protege al despertar, como
  cualquier muerte natural), así que la caja de huevos y las estadísticas heredadas siguen como siempre. Un compañero
  con felicidad de al menos `keepsake_happiness` deja un objeto `keepsake`, que va a la bolsa al nacer el huevo.
- Ninguno toca el linaje del compañero (`PartnerState::lineage`, ver el módulo del compañero): una forma retrocedida
  sigue en él, aunque ya no en vigor, y el renacimiento del rito abre una vida nueva que conserva las anteriores,
  también en la partida guardada.

La primera vez que la máquina de una partida ofrece un extra puede mostrar antes una presentación: el `intro` del
ruleset lista claves de texto, un cuadro cada una, cualquier botón para la siguiente (la vista `intro` de
`ui/save_machine`). Sin `intro` no se muestra nada. El pack del juego trae `save.machine_extras_intro`,
`save.machine_extras_intro_devolve` y `save.machine_extras_intro_rite` para eso, en todos los idiomas; un mod puede
nombrar sus propias claves. Se guarda si ya se mostró (`intro_seen`), y una partida nueva o una Nueva partida+ la
vuelve a mostrar.

## Muerte y renacer

`DeathScene` juega la vida perdida (`murd.c: MURD_tickScene`), la muerte (`dooa.c: DOOA_tickDissolve`) y el renacer
(`DOOA_tickRebirth`). El mapa donde despierta el tamer se elige al empezar la escena (`map.c: setDeathMap`) y se entra
en él a mitad (`changeToDeathMap`); la carga del mapa en segundo plano no existe aquí. Sin historia, o si la historia no tiene `story_scenes.death`, empieza con los eventos del compañero
y retiene el campo. En la vida perdida, a la vez que el compañero se queda solo en negro, sale sobre él la caja de vidas
(`MURD_createLivesBox`, documento `ui/lives_box`, modelo `screens::LivesBox`): crece desde el compañero, enseña un
corazón por vida con la que se empieza (`life.lives`), con la recién perdida llena, parpadeando y vacía, y se quita al
acabar el fundido a blanco (`MURD_removeLivesBox`). Si era la última, la caja vuelve a encogerse hacia el compañero
(`MURD_animateLivesBoxOut`) y la muerte sigue cuando ya no está. Con ella, la historia pide cada escena con `call_partner_routine` (9 y 7, vida perdida; 3, muerte;
4, renacer) y `StorySceneGlue` se la pasa: el campo sigue y lo retiene el guion. La muerte acaba con el compañero
ya ido, en negro. Entonces corre la sección del mapa de despertar: los textos, la caja de los huevos (`EggBoxScreen`,
documento `ui/egg_box`) y la rutina 4, que da al compañero su forma nueva y juega el renacer. Izquierda y derecha cambian
de huevo y confirmar elige uno; no se puede salir sin elegir. Lo que no está: la carga del overlay.

- Igual (2026-11-08, informe de un probador: «al morir el huevo se elige al azar»): la caja de huevos solo sale tras la
  muerte natural (sección 0x47 del script 212: pregunta qué huevo quiere y abre la rutina 29). Si el compañero perdió
  todas las vidas, la sección 0x49 no abre caja: dice que por el peligro el huevo no heredó todas las habilidades (esa
  línea solo sale en este caso), baja el nivel del jugador si puede, corre la rutina 47 (olvidar técnicas) y renace; y
  `DOOA_getSequenceState` sortea el huevo (`lives == 0`: `eggSlot = rand() % 4`). dwe hace lo mismo
  (`PartnerLineage::rebirth`: el huevo de la caja solo cuenta con vidas; sin ellas decide `life.rebirth.baby_choice`, al azar).
  No es un fallo. Mejora (opción, apagada por defecto): «Elegir el huevo al perder las vidas»
  (`choose_egg_after_lives_lost`, [Opciones de reglas](#opciones-de-reglas)) apaga
  `life.rebirth.random_egg_without_lives`; entonces la rutina 4 de la sección 0x49 abre antes la caja de los huevos
  (`rebirthOpensEggBox`, `StoryScenes::screenClosed` sigue con el renacer) y cuenta el huevo elegido. Los textos, la
  bajada de nivel y las técnicas olvidadas de esa sección siguen igual. Pruebas: `story_death_tests.cpp`,
  `life_tests.cpp` («without the random egg…»), `rule_options_tests.cpp`.
- Corregido (2026-11-08): tras una muerte natural, al acabar el renacer volvía a correr la sección 0x4DE con el
  compañero nuevo y salía la escena de vida perdida con «sobrevivió con lo poco que le quedaba de vida». El original
  llama a la sección una vez (`tickDeathCondition`); en dwe el evento `Died` llegaba un fotograma después de pedirla y
  la pedía otra vez. Ahora un evento de muerte no la pide si su sección ya corrió (`deathEventAsksForSection`, prueba
  `story_death_tests.cpp`).

- Igual: con el aspecto original la caja crece en 5 cuadros a 20 por segundo desde el cuadrado de 16 píxeles del centro
  de la pantalla (`DOO2_openEggBox`: `createAnimatedUIBox(3, …)` desde `MAIN_D_80134B98` {-8, -8, 16, 16}) y, al elegir,
  encoge en otros 5 de vuelta a él (`removeAnimatedUIBox(3, MAIN_D_80134BA4)`), con el contorno gris 0x808080 de
  `renderUIBoxAnim` (`ui/common/original_box.lua`). Mientras crece no se mueve ni se elige huevo (`DOO2_tickEggInput`
  espera a que `DOO2_tickEggBox` ponga `sparkleIndex` a 0); al abrir no suena el sonido de caja sino el suyo
  (`stopSound`, `playSound(8, 4)`). La historia sigue cuando la caja ya encogió (`egg_box_closed`; el original devuelve 1
  con `UI_BOX_DATA[3].state` 0). Con otro aspecto la caja abre y cierra al momento.
- Igual, medido en el original (2026-11-03, estado `death_egg_box_open`): con el aspecto original la caja es la de
  `UI_BOX_DATA[3]`, -84, -70, 168 x 80 desde el centro de la pantalla (`MAIN_D_80134B90`; x 76 a 244, y 50 a 130 de
  320 x 240), semitransparente (`features` 2, color 0: `.original-box`), sin título ni textos: la pregunta es del
  diálogo de debajo. Dentro, los 4 huevos de `ETCDAT/TAMA.TIM` en fila (`DOO2_renderEggIcons`): 32 x 32 centrados en
  x -54, -18, 18 y 54 e y -30, el dibujo `EGG_ICONS` {0, 2, 3, 1} (u = 96 + 32 × dibujo) con la paleta de la fila
  492 + huevo, y el cursor de 40 x 40 (u 96, v 32, fila 496) sobre el huevo elegido
  (`ui/skins/original/egg_box/style.rcss`). Solo izquierda y derecha mueven el huevo (botones 0x8000 y 0x2000). El
  documento es `own-sounds`: sus teclas no suenan a menú; solo suenan los sonidos de la caja que manda el juego
  (abrir 8/4, mover 0/2, elegir 0/3) y el cierre de la caja (0/1).
- Diferencia de 4 píxeles: en la captura del original el borde superior de la caja sale en la línea 46, no en la 50
  del rectángulo; dwe la pone en la 50.

Los efectos de las dos escenas van en `DeathEffects` (`death/death/DeathEffects.cpp`, sin estado del motor, con pruebas) y se
dibujan como primitivas sobre la escena (`ScenePrimDrawer`), con las piezas de la evolución (`addFlashPrims`,
`addWiredFaces`, `SortedPrim`):

- El iris (`MURD_renderIris`, `DOOA_renderIrisWindow`): el anillo de `SPOT256` y cuatro rectángulos de su texel
  blanco, restados (`ScenePrimBlend::Subtractive`), cierran de 200 a 0 en 0x23 cuadros (0x21 en la muerte) sobre la
  mitad del compañero. Cuando el anillo ya cabe en la caja del compañero (`MURD_isDigimonLargerThanIris`), el
  compañero se dibuja encima.
- La cámara de la muerte (`DOOA_updateCutsceneCamera`, `DOOA_getOrbitPosition`): de 0x23 a 0x55 gira hacia el
  compañero desde la vista del mapa viejo; en 0x56 el compañero pasa al origen del mapa de despertar mirando al jugador y
  la cámara queda a altura × 5 + 1200, 400 + 2 × altura por encima, a 0x638 de su giro, con distancia de proyección
  1000; de 0x149 a 0x17B vuelve por el mismo camino a la vista del mapa. En esa segunda parte el centro de la imagen
  parte del centro de la pantalla (0xA0, 0x78) y no del desplazamiento del mapa; en el mapa de la historia (0xCD)
  parte de 0xBC, 28 píxeles a la derecha (`DOOA_tickDissolve` fase 0, `wake_map.story_map_start_x`).
- De 0x69 a 0x8C el cuerpo pasa a alambre en olas (`DOOA_SHARD_WAVE_SCHEDULE`); cada ola suelta como trozos las caras
  de los huesos desde el 2 que le tocan en `WIREFRAME_RNG_TABLE` y que `rand() & 3` deja (`DOOA_spawnShardWave`,
  `DOOA_spawnBoneShards`); los trozos caen al suelo (`DOOA_updateShards`).
- De 0xC0 a 0xD0 el compañero se aplasta y estira con `DOOA_DISSOLVE_SCALE_CURVE` y, pasado 300, salta altura + 100.
- De 0xD2 a 0x135, un destello por cuadro baja desde encima de la cabeza hasta el suelo meciéndose 10 a cada lado
  (modo 0, 8 cuadros, gris 60 + `rand() % 100`); en 0x135 los trozos empiezan a parpadear. Igual, medido en el
  original (2026-10-31, estado `death_dooa_light_start`): 7 destellos vivos a la vez (progreso 1 a 7), profundidad
  2512 y distancia de proyección 993 en el primero, escala 84, 167, 240, 298, 336, 358 (mitad de 6 a 23 píxeles);
  en pantalla, halo de 40 píxeles y centro blanco de 20 en 320 × 240. dwe da las mismas escalas y, a 1280 × 720,
  122 y 64 píxeles (41 y 21 del original). Antes salía tres veces más pequeño: con el campo oculto el mapa nuevo
  de `changeToDeathMap` no se preparaba y su cámara se quedaba en 320 × 240, así que las primitivas de la escena se
  dibujaban a escala 1 (`MapRenderer::setMap` conserva ahora el tamaño de la ventana).
- De 0x185 al final (`DOOA_tickDissolve` fase 0x66: `ENTITY_TABLE[2]->isOnMap = 1`) el primer personaje del mapa de
  despertar (el anciano en su casa) vuelve a verse sobre negro, y sigue durante los textos, la caja de los huevos y
  el renacer hasta que todo vuelve en el cuadro 152 (`life.yaml`: `death.host_frame`). Medido en el original
  (2026-11-03): con la caja abierta solo el anciano (entidad 2) está en el mapa; el jugador y los demás, no.
- En el renacer los trozos suben en espiral en el cuadro 10 y se cierran sobre el huevo en el 100 (`DOOA_setShardState`
  1 y 3). El huevo de `TAMA.TMD` (el del bebé, 6 piezas) sale en alambre desde el cuadro 1 y se rellena de 101 a 131;
  en 132 se quitan los trozos y hasta 152 hay un destello por cuadro sobre el huevo y rayos (`DOO2_renderSparkStreak`).
  En 152 sale el bebé, oculto, y el mapa vuelve de negro hasta 202 (`FieldStage::sceneryDarkness`). Desde 203 el huevo
  se rompe en los cuadros 207, 217, 227, 237, 247 y 248 (`DOOA_SPARKLE_BONE_IDS`); cada pieza suena (ranura 8,
  efecto 7) y sus caras vuelan 41 cuadros (`DOO2_buildShardSet`, `DOO2_tickShardSet`).
- Los sonidos de la escena se paran donde el original llama a `stopSound` (0x8C, 0xBF, el final y el cuadro 10 del
  renacer).
- Igual, medido en el original (2026-11-04, estados `death_dooa_light_start` y `death_egg_box_open`): al pasar al
  mapa de despertar, `DOOA_setOtherEntitiesVisible(0)` y `DOOA_hideAllButPartner` dejan fuera del mapa a todos menos
  al compañero (la copia `DOOA_SAVED_ENTITY_VISIBILITY` guarda 1 en las entidades 0, 2, 3 y 4 de `room08`); en el
  cuadro 152 del renacer `DOOA_setOtherEntitiesVisible(1)`, la entidad 2 y `DOOA_showPlayerAndPartner` devuelven al
  jugador y a las entidades 2 a 4, y el compañero vuelve a ocultarse bajo el huevo. dwe pone `sceneryHidden` en el
  mismo paso y, en `swap_frame`, `stage_ = {}` con `partnerHidden` (`FieldStage::showsPlayer`, `showsNpcs`,
  `showsPartner`; pruebas de `FieldStageTests.cpp`).

Suposiciones:

- Mientras el compañero se dibuja sobre el iris, el resto de la escena ya no se dibuja (el original solo vuelve a
  dibujar al compañero encima): así nada más cercano que su espalda tapa el anillo.
- Si la historia juega la muerte, el bebé y su huevo se toman del compañero ya renacido al empezar el renacer.
- Los números al azar de los efectos usan una semilla propia, no la del juego.

## La máquina de guardado

`SaveMachine` (`save/machine/SaveMachine.cpp`) abre la máquina de la casa del anciano cuando el guion llama a la rutina 48
(`StorySceneGlue::takeSaveMachine`; el guion sigue al cerrarse) o con `save_machine("")`. `SaveMachineFlow`
(`save/machine/SaveMachineFlow.cpp`) lleva los menús de `main_menu.c: tickMainMenu` 0x3C a 0x46 sin interfaz: registrar al
compañero en una de las 39 ranuras (`session::BattleRegistry`), «¿Quieres guardar?», el aviso sin ranura (se cierra
solo a los 0x79 cuadros del original) y el de por debajo de Novato. Guarda con `GameSaves`, como al dormir, y deshace el
registro si el guardado no se escribe. Si se abre mientras una escena de cuidados retiene al jugador
(`SessionSaves::savesWait`), la apertura espera y la máquina sale al acabar la escena (regla de seguridad de dwe,
[session](session.md#paridad-con-el-original)). El documento `ui/save_machine` dibuja las cajas del original donde el original
las dibuja; el cursor se para en los extremos y solo suena al moverse. Detalle en
[save-and-load.md, 3.7](../../architecture/save-and-load.md#37-máquina-de-guardado-y-fin-del-juego).

## Apertura de la partida nueva

Una partida nueva empieza como el original (`main.c: main`, estado 0): las preguntas del anciano, la película y el
primer mapa. `NewGameInterview` porta `newGameScene` (`main.c`), `loadNewGameScene` y `tickNewGameJijimon`
(`new_game.c`) y `newGameStateMachine` (`shop/script_menu.c`), con la sección `new_game_scene` del ruleset: el anciano
entra andando sobre negro y, al girarse, pregunta si el jugador tiene Digivice, después día o noche (si dice que sí)
o si tiene amigos (si dice que no); la primera respuesta da `species_a` y la segunda `species_an`. Luego pide los dos nombres
en la caja de nombres (`NamingBox`, documento `ui/naming_box`), con su confirmación, y se funde a negro. El
resultado va en `PlayStart::choice` hasta `GameSession::startNewGame`. Las frases son las de la tabla 1238 de
MAPHEAD y se ven en el documento `ui/story_textbox`, arriba de la pantalla como en el original
(`setupNewGameDialogueBox`, ajuste `story_textbox.top`). En las elecciones (sí/no, día/noche) la primera fila es el
nombre recién dado, en azul, como en el original: vacía antes de nombrar a nadie, la del jugador tras su nombre y
la del compañero tras el suyo, aunque la línea 0x1C sirva a las dos (capturas cp05-name-right-yesno,
cp06-partner-name-yesno). Mientras corren la película, la
entrevista o una caja de nombres, `menu` no abre el menú de pausa (allí salta la película o lleva el cursor a
Aceptar), como el original, que no tiene pausa en esas pantallas. La película también se salta con `confirm` o
`cancel` (Intro o Espacio para confirmar, Ctrl o Retroceso para cancelar): mejora para PC, el original solo lee Start; la pulsación que la arranca (la última
respuesta de la entrevista) no cuenta. La misma caja de nombres sirve a la rutina 32 de
los guiones (renombrar al jugador o al compañero, `StoryNaming`). No corre en un autotest, como las películas, salvo
que la ruta diga `new_game_scene: true`.

Cada línea de la entrevista es `showNewGameDialogue` (la frase en la caja y, al cerrarla, el estado siguiente) y
cada pregunta `showNewGameSelection` (dos opciones con el cursor en la primera; el estado siguiente más la fila
elegida): `InterviewBox::say` y `ask`.

Tras el «sí» al nombre del jugador se pasa directo a «What's your Digimon's name?» (`newGameStateMachine`: estado
0x18, línea 0x1D); «Good Name.» (línea 0x1F) solo sale tras el nombre del compañero (estado 0x1C).

Antes de la entrevista, la ranura vacía pregunta «Record new adventure?» con el cursor en «Sí», como el original
(`SaveDialog::startOnYes`, ajuste `dialog.start_on_yes`); las demás preguntas de las ranuras empiezan en «No».

Con la historia y `story_scenes.new_game.chain: original`, el campo empieza en `twna01` salida 9: la cabecera del
mapa carga el guion 164 y la casilla de esa salida corre la apertura, que lleva a `topn01`, el despertar en casa del
anciano, y de ahí a File City (todo dentro de la etapa 1 del candado de historia). `seeded` sigue disponible: el
estado de `data/new_game_story` y el inicio de `field/warps`, sin la apertura. `--new-game-chain original|seeded`
elige la cadena de esta ejecución en vez de la del ruleset (`StoryScenes::setNewGameChain`). Un autotest, como deja
fuera las preguntas y las películas, empieza en `seeded` (el campo libre de File City) salvo que la ruta diga
`new_game: original` (hoy solo `route-stage1`); `--new-game-chain` manda sobre los dos.

La caja de nombres es la americana: dos mitades de 9 filas y 5 columnas (mayúsculas; minúsculas y dígitos), con
«Name», Atrás y OK a su izquierda y el nombre en una caja aparte debajo, con el subrayado amarillo en la letra
siguiente (la piel original las coloca como el original: `ui/skins/original/naming_box`; el original solo dice
«Name», no de quién es el nombre, y esa línea se oculta), y el cursor se mueve como en `namingSelectionUp`, `namingSelectionDown`, `namingSelectionLeft` y `namingSelectionRight` (arriba y abajo dan
la vuelta en cada mitad; a la derecha de la última columna se pasa a la otra mitad o a Atrás; desde un botón se entra
por la fila de la Z). Las direcciones repiten al mantenerlas (a los 6 fotogramas y luego cada 2). Confirmar escribe
la letra (un espacio no puede ser la primera); con el nombre lleno reescribe la última y el cursor va a Aceptar;
cancelar borra la última, y con el nombre lleno borra dos, como la versión americana; menú lleva a Aceptar, `alt`
(el círculo del original, que aquí es el botón norte del mando) a Atrás, y `extra` (su cuadrado, el oeste del mando)
borra todo el nombre. En el teclado `alt` y `extra` son letras del racimo `WASD` (`E` y `Q`) que al nombrar
**escriben** en lugar de disparar la acción (`takeTyping` corre antes que `pressButtons`, `flow/options/NamingBox.cpp: NamingBox::press`), así
que esos dos atajos solo valen en el mando; en teclado se llega a «Atrás» con las flechas del grid. A la vez se
puede teclear: las letras de la rejilla y el espacio se escriben (otra tecla suena rechazada) e Intro acepta el
nombre si se ha tecleado algo desde el último movimiento del cursor. Por eso, con teclado, los avisos de la caja
solo muestran Borrar y Aceptar: Espacio («Escribir») escribe un espacio y `Q` («Borrar todo») una «q», y el aviso
de tecleo de la caja del nombre ya dice cómo escribir. La caja la coloca su propio documento (`naming_box`, centrada
arriba en cualquier ventana), no la piel: el panel del aspecto moderno se centra con un `#scrim` que este documento
no tiene. El nombre del jugador empieza vacío, como en la
versión americana. Con la opción [nombres largos](#nombres-largos) (encendida por defecto) admite 12 letras en vez de
6.

Los sonidos son los del original (`playSound`, banco 0, sección `sounds`): cursor 2, confirmar 3 (una página, una
elección, una letra, borrar), rechazo 0xB (cancelar una elección, porque la escena tiene puesto el disparador 49; un
nombre vacío; un espacio primero). La escena no tiene música. El texto aparece por páginas enteras, como en el
original, que dibuja la página oculta una fila por fotograma y la muestra de golpe: no hay texto letra a letra en
ningún cuadro del juego. Mientras se dibuja, la escena no atiende pulsaciones.

El nombre propio del compañero sale de `PartnerView::nickname` (los nombres de la partida): en los diálogos, en la
página de estado del menú del compañero (con la especie en su propia línea, `game_menu.c: drawDigimonStatsStrings`;
la piel original la pone en la fila de debajo del nombre, como el original, con los estados a su derecha)
y en las ranuras de partida (`nickname`, junto a la especie, `main_menu.c: drawMainMenuStrings`). El combate, el HUD
y las escenas de evolución y de muerte muestran la especie o ningún nombre, como el original.

Con el ratón (mejora para PC que no cambia reglas, sin opción; el original no tiene puntero): un clic fuera de una
elección pasa la página, como confirmar. En las elecciones del anciano, un clic en una opción la elige y el puntero que
pasa por encima lleva el cursor a ella sin sonido; un clic fuera de las opciones no elige nada. En la caja de nombres,
un clic en una letra la escribe, en Atrás o en OK los pulsa, y en «Name» o en una fila vacía solo lleva el cursor; el
puntero que se mueve por la rejilla lleva el cursor con él. Lo mismo vale para los diálogos de la historia
(`apps/docs/modules/game/story.md`, «El puntero en los diálogos»). Un clic que se queda la UI (un cuadro de texto, una
elección, la caja de nombres) nunca es una orden de andar: `PlaySession::walksByPointer` solo deja que el clic lleve al
jugador cuando el campo lo mueve, está libre, no cambia de mapa y no corre ningún script ni cuadro de texto, y al
quitarle el control (un diálogo, un menú, el gimnasio, el combate, una escena, un cambio de mapa) se suelta el destino
que llevaba (`HostPlayer::dropMoveTarget`): antes, un clic para pasar una página de `species_j` dejaba un destino que el jugador
seguía al cerrar el diálogo, y lo mismo al acabar un entrenamiento. Al revés, un clic en el suelo lejos del jugador
(a más de dos casillas, `MouseSteering::pressesInPlace`) solo lo lleva allí y no cuenta como confirmar en el campo:
si no, al salir de una casilla de confirmar (la máquina de guardado junto a la puerta del anciano) cada clic volvía a
hacer su pregunta. Cerca de él (sobre él, la máquina o quien tiene delante) el clic sigue siendo confirmar y habla o
usa lo que hay. Rutas: `route-mouse-opening.yaml` (la apertura
entera con el ratón) y `route-mouse-dialogue.yaml` (`species_j` en el gimnasio, con `--start trai00`).

Diferencias con el original: en el mando, `alt` está en el botón norte y no en el del círculo, que aquí es cancelar;
las letras son de media anchura y no las de ancho fijo de la fuente del original; los registros de combate y de la
arena, que en el original nombran al compañero, aún no existen.

Cierre durante las preguntas: al acabar un autotest el juego se apaga a mano y en orden (la sesión, la UI, los
retratos, el renderizador y por último el dispositivo) antes de dar el veredicto. La escena de las preguntas
(`NewGameInterview`, con los modelos del anciano) no estaba en esa lista, así que una ruta que fallaba o acababa
durante la entrevista (o la caja de nombres) destruía el dispositivo con su memoria aún reservada y abortaba con la
aserción de VMA «Some allocations were not freed» (código 134, sin línea FAIL). Ahora se suelta antes que la sesión.
Comprobado con rutas que fallan a propósito: en la entrevista (antes 134, ahora 1 con su FAIL), en el título, en el
combate y con el menú de objetos abierto (1 con su FAIL, sin aserción); al cerrar la ventana o con `quit` del canal
de control ya salía limpio en esos puntos, porque los locales se destruyen en orden inverso.

## Apertura del combate

Todo combate (salvaje, de la historia o de la consola) empieza en `BattleScreen::start` con la fase `intro`: la
apertura del original (`battle_setup.c: BTL_handleBattleIntro`) que lleva `screens::BattleIntro` a 20 frames por
segundo, y que se publica con `battle.intro.*` ([screens](screens.md#apertura-del-combate)). Primero, 20 frames de la
marca de enfado sobre cada enemigo (`btl.c: handleBattleStart`, `setFleeBubble`), donde `PlaySession` lo proyecta:
el NPC del mapa de esa especie en esa casilla, a su altura más lo que sube la marca (`renderFleeBubble`). Después
el rótulo «BATTLE» (sonido 0x10), que vuela, se junta y parpadea, y su estallido (sonido 0x11); cuando la última
pieza sale de la pantalla, la fase pasa a `fight`. Durante la apertura el documento no atiende órdenes, ni la bolsa,
ni la carga del remate. La semilla de las piezas es el número de combates de la sesión.

Diferencias con el original: el rótulo espera 60 frames donde el original espera a que el domador llegue andando a
su sitio (el campo está quieto en el combate) y no salen las marcas de huida de los demás Digimon de la pantalla; la
marca de enfado no se inclina hacia su enemigo ni cambia de tamaño con la distancia. Un enemigo sin NPC en el mapa
(el de la consola, si no hay ninguno de su especie) no lleva marca.

El aviso del menú del HUD («Tab Menu») va con el reloj y las barras del campo (`hud.shown`): no sale en combates,
escenas ni menús, como en el original.

## Aviso de premio

`AwardScreen` (`tournament/medals/AwardScreen.cpp`) es `tamer.c: checkPendingAwards` y `tamerTickAwardSomething`: mientras el jugador
anda libre (sin script, menú, cambio de mapa ni curso del gimnasio) comprueba las medallas (`MedalsAdapter::check`) y,
si hay una medalla o un nivel de domador pendiente, abre el cuadro de diálogo de la historia (`ui/award_notice`) con
las tres líneas de la medalla en el color 7 («Congratulations!», `main.tamer_messages.0005` a `0007`) o la del nivel
(subida en el color 7, bajada en el 3), suena `award_sound` (0, 7) y el campo y el reloj esperan hasta confirmar
(Intro / Espacio; cruz en el mando), que borra los dos avisos. Medido en el original: el cuadro sale con 999999 bits en
twna01, el HUD se oculta mientras está y vuelve al cerrarlo (igual en dwe). Las medallas son los disparadores 0x16c +
medalla que la página del jugador ya lee (`StoryPlayerRecord::hasMedal`).

Igual en el aspecto original: el cuadro del aviso y el del aviso de objetos (`ui/field_item_notice`). Los dos son la
caja de la historia (borde cian del original) en x 30 a 292, y 162 a 221 (`tamer.c`, los estados del jugador del
premio y de coger un objeto: -130, 42, 262 x 59 desde el centro), con el relleno `UI_BOX_COLORS` 0, negro a la mitad
(`createAnimatedUIBox` color 0, rasgo 2; medido: dentro del cuadro el campo queda a 0,46 de su luz), las filas de 12
píxeles desde y 165 (`renderAwardSomethingTextbox`, `renderItemPickupTextbox`: `renderString` en y 45 desde el centro)
y el botón de confirmar de `script_textbox.c: renderUIBox`: 16 x 12 en (239, 43) desde la esquina del cuadro, tres
dibujos de SYSTEM_W (u 0x4C + dibujo x 16, v 0xB7, paleta 12) que cambian cada 4 cuadros del campo
(`TEXTBOX_OPEN_TIMER / 4 % 3`; medido en DuckStation: el contador sube 10 en 30 vblanks, 20 por segundo, y la cruz
del botón cambia de altura cada 12 vblanks): una vuelta cada 0,6 s. El botón es el glifo del dispositivo en uso
(`set_prompt("confirm", true)`, [apps/docs/architecture/ui.md](../../architecture/ui.md), «Glifos de botones»): con un
mando de la familia de formas, el propio botón del original (la cruz de SYSTEM_W); con el teclado, la tecla de
confirmar (Espacio) dibujada al mismo estilo, 17 x 12, que crece a la izquierda desde el borde derecho del botón; con
otro mando, su botón con su letra o su posición; las tres con la misma animación. El de la caja de la historia mientras
espera (`renderScriptDialogueBox` lo dibuja con la misma función y en el mismo sitio) es el mismo. Estilo:
`ui/skins/original/story_textbox/style.rcss`. El aspecto moderno lo dibuja como una pequeña tecla o botón en la esquina
del cuadro que respira (opacidad de 1 a 0,55 en 0,9 s), con el nombre de la tecla o el dibujo del botón.

Igual: el aviso de enfermedad. Cuando el compañero cae enfermo (`partner_impl.c: tickSicknessMechanics`, que pone al
domador en el estado 0x14), el mismo cuadro sale con su nombre en el color 10 y «is Sick!» (`main.partner_impl_is_sick`)
en el color 1, suena `award_sound` y espera a confirmar (Intro / Espacio). `PlaySession` lo anota al ver `GotSick` en
los sucesos del compañero (`noteSickness`); si en el mismo cuadro hay una medalla o un nivel, sale ese, como en el
original, donde el texto de la medalla pisa al de la enfermedad. Medido en el original (DuckStation, la bandera 0x40
puesta a mano con 11 horas de herida): «AAis Sick!» en la primera línea del cuadro; en dwe «CODEX is Sick!». Diferencia
a propósito: el original pega el nombre a la frase sin espacio; dwe pone uno. Los sucesos del compañero (enfermar,
morir, evolucionar) esperan en la sesión hasta que el juego los recoge (`SessionCare::takePartnerEvents`): antes se
borraban al empezar cada tick y se perdían en los cuadros que corren más de un tick.

## Exploración libre

`dev/tools/FreeExploration.cpp` lleva la [exploración libre](../../architecture/script-warps.md#exploración-libre):
la enciende el ajuste `free_exploration` (menú de desarrollo, Ctrl+Shift+F9, guardado en los ajustes del usuario) o `--explore` (solo en
esa ejecución). Cuando el campo para en una casilla con varios sitios (o en una de pisar cerrada por la historia),
abre `ui/destination_choice` con los sitios (`exploration_place_name.N`, `exploration_place_map.N`,
`exploration_places`, `exploration_story`) y pasa al campo lo que se elige (`choose_destination`) o quedarse
(`stay_here`, también con cancelar). El selector es modal, así que `settings` (Escape, F10, Back del mando) no abre
las opciones debajo: `PlaySession::pressDestinationChoice` lo toma como quedarse.

## Ritmo del bucle

El original corre un tick de lógica por imagen y espera tres refrescos (`main.c: gameLoop`, `VSync(3)`): 20 ticks por
segundo. El reloj suma un fotograma por tick y un minuto cada 20 (`clock.c: tickGameClock`), y las animaciones avanzan
un fotograma por tick (`anim.c: tickAnimation`). El juego corre la lógica a 60 ticks fijos por segundo
(`core::FixedStep`, tope de 0,25 s por imagen) y cada sistema cuenta sus fotogramas de 1/20 s; lo que se dibuja entre
ticks (los clips de los personajes, los fundidos, los efectos) avanza con el tiempo que tomó el paso
(`FixedStep::takenSeconds`), con el mismo tope que los ticks, nunca con el tiempo real de la imagen.

Corren todos los ticks que tocan, por lentas que sean las imágenes: a 8 imágenes por segundo la lógica sigue
corriendo 60 ticks por segundo. El bucle solo descarta ticks cuando cuestan más que el tiempo que representan,
porque entonces ponerse al día en una imagen tarda más que la imagen y la siguiente aún más, y el juego se
aceleraba y frenaba a tirones (#467). Tras los ticks el bucle le dice al paso cuánto tardaron
(`FixedStep::logicTook`); el coste de un tick se suaviza (un cuarto de cada medida nueva), y cuando llega a un
tick entero una imagen corre solo los ticks que caben en la mitad de su tiempo y descarta el resto
(`FixedStep::droppedTicks`), así el juego se frena de forma pareja. Vuelve a correrlos todos cuando el coste
baja de tres cuartos de tick, para que un coste que oscila alrededor de un tick no lo encienda y apague.

| Medida (30 s) | Original (DuckStation) | dwe a 45 fps (vsync) | dwe a 100 fps | dwe a 280-300 fps (sin vsync) | Estado |
|---|---|---|---|---|---|
| Reloj | 20 fotogramas/s, 1,00 min/s | 19,9-20,0 fotogramas/s | 20,0 | 20,0 | Igual |
| Ticks de lógica | 20/s | 60/s (3 por fotograma original) | 60/s | 60/s | Igual |
| Animación | 1 fotograma cada 3 refrescos (20/s) | 1,00 s de clip por s (clips de 20 ticks/s) | 1,00 | 1,00 | Igual |
| Carrera del jugador | 50 unidades por tick, 1000/s | ~995/s | igual (tick fijo) | igual | Igual |
| Combate | 20 fotogramas/s | 200 fotogramas en 10 s | 200 en 10 s | 200 en 10 s | Igual |
| Tras un parón de 2 s (carga, tirón) | lógica y animación juntas | antes: clips +2 s, lógica +0,25 s; ahora los dos +0,25 s | | | Igual |

Las pruebas `apps/game/tests/frame_pace_tests.cpp` corren el bucle a 30, 60, 144 y 240 imágenes por segundo, con
imágenes irregulares (0,5 a 40 ms) y con un parón de 2 s, y comprueban los mismos ticks, el mismo reloj y el mismo
tiempo de clip. Hueco: el clip de un personaje se muestrea por imagen, así que lo que la lógica lee de él (un clip que
ya terminó, en las escenas de cuidado) puede llegar un tick antes o después según el ritmo de la pantalla.

## Movimiento suave

Mejora opcional, encendida por defecto: el ajuste `smooth_motion` (fila «Movimiento suave» de las opciones del menú
de pausa, guardado en los ajustes del usuario) llega a `FieldTiming::smoothMotion` desde `PlaySession`. Encendido, los
personajes y la cámara se dibujan deslizándose entre los fotogramas de 1/20 s del original (`FieldTiming::drawnPose`, ver
`apps/docs/modules/game/field.md`, «Interpolación»); apagado, cada uno se dibuja donde lo deja su tick, a saltos de
fotograma como el original. La lógica es la misma en los dos casos.

En combate el original mueve a los luchadores y redibuja los efectos de las técnicas una vez por fotograma (20 por
segundo, uno de cada tres ticks del juego): dibujados donde los deja cada fotograma, avanzan a saltos aunque el campo
se deslice. Con el movimiento suave encendido, `battle_glide.hpp` los desliza igual que al campo, un fotograma por
detrás: `PoseGlide` lleva a cada luchador (posición y giro por el camino corto) desde donde se dibujaba hasta el sitio
del fotograma nuevo en 1/20 s (`FieldFighters::holdFighter`, que avanza con `settleActors` en cada tick), y un salto de más
de 500 unidades en un fotograma se dibuja de golpe; `blendEffects` desliza los efectos entre los dos últimos
fotogramas (el punto de cada sprite, la traslación de cada objeto de modelo, los extremos de cada partícula),
emparejando cada dibujo con el del mismo orden entre los de su técnica y su clase; si una técnica cambió cuántos
dibuja de una clase, ese fotograma se dibuja tal cual. Las sombras, las auras, los anillos y los demás efectos de
estado que cuelgan de un luchador (`statusAnchor`, `nodePoint`) siguen su sitio deslizado; la lógica del combate
(`BattleEffectBodies`, las probetas de vuelo) lee el del fotograma.

Las animaciones de los luchadores avanzan por ticks enteros (60 por segundo, `FieldFighters::runFighters`): a 120 imágenes
por segundo o más el cuerpo salta de pose en pose. Con el movimiento suave, `ClipTween` dibuja el clip en el tiempo
que hay entre los dos últimos ticks según el alfa del bucle, un tick por detrás como el campo: solo se mezcla el tiempo
dentro del clip que suena ahora, así que un clip nuevo, o el mismo empezado otra vez, se dibuja desde su principio sin
arrastrar nada del anterior; un clip congelado se queda quieto. El reproductor del luchador guarda la pose y el tiempo
del tick, que es lo que lee la lógica (`fighterPose`, `fighterPlayedThrough`). Las chispas de los golpes (las
partículas de cada chispa: separación y color; las nubes de polvo: altura, tamaño y tono) y los efectos de estado (las
burbujas del veneno, los objetos que giran con la confusión, la señal del aturdimiento al encogerse y los anillos que
caen de ella, el disco y las estelas de las mejoras, los brillos de los objetos) cambian una vez por fotograma de
combate; `BattleVisuals::setStatusVisuals` guarda los del fotograma anterior y se dibujan entre los dos, un fotograma por
detrás. Cada cosa se empareja con la misma del fotograma anterior (misma ranura, mismo dueño, un fotograma más joven);
lo que acaba de aparecer, termina o salta se dibuja tal cual, sin estelas. Los dibujos que cambian de imagen (el
destello de la chispa, el cuadro de la burbuja, las cifras de la cuenta atrás) cambian en su fotograma. Quedan como el
original el aura del remate y los anillos de la cura (sus tablas cambian a saltos de objeto). Los luchadores de la
arena del versus se dibujan igual, con el ajuste del jugador (`VersusScreen::setSmoothMotion`). Apagado, todo se dibuja
como antes, igual que el original.

El original cambia de clip de golpe (`anim.c: startAnimation`), y el cuerpo salta de una pose a otra. Con el movimiento
suave, `ClipFade` (`actors/ClipFade.hpp`) dibuja el principio de un clip mezclado desde la pose que hay en pantalla: 2,5
fotogramas del original (0,125 s) en el campo y entre las posturas del combate, 2 al entrar en una técnica y ninguno al
recibir un golpe (clips 40 y 41), para que el impacto se vea seco. Vale para el jugador, el compañero, los NPC, los
luchadores y los cuerpos del cooperativo, de cualquier especie. Solo se funde el dibujo: el reproductor de cada actor cambia
de golpe como antes, y con él el tiempo del clip, su movimiento de raíz, sus sonidos y la pose que lee la lógica; lo que
cuelga de un hueso al dibujar (`nodePoint`) sigue la mezclada. Un clip que cambia a mitad de un fundido parte de la pose
mezclada. Nada se funde a través de un teletransporte, un corte de escena (otros personajes en pantalla, otra vista, o una
cámara de script puesta a más de 500 unidades), un fotograma en el que el personaje no se dibujó o un modelo nuevo (una
evolución). El campo ya tuvo una mezcla de 0,1 s, que se quitó porque estaba en el reproductor, para todos y sin forma de
volver al cambio del original; esta vive en el dibujo y va con el ajuste.

Para capturas entre dos ticks, el canal de control acepta `pause {"alpha": 0.5}`: con la lógica parada, cada imagen se
dibuja esa fracción de tick después del último (ver `apps/docs/guides/remote-control.md`).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Luchadores entre fotogramas | Se dibujan en el sitio de cada fotograma (20 por segundo) | `PoseGlide` desliza la posición y el giro durante el fotograma, un fotograma por detrás; saltos de más de 500 unidades de golpe | `BattleGlideTests.cpp` («a fighter glides over the battle's frame…», «a fighter's turn glides the short way…»); capturas | Mejora opcional (`smooth_motion`, encendida por defecto) |
| Efectos de las técnicas entre fotogramas | Se redibujan en cada fotograma | `blendEffects`: sprites, objetos de modelo y partículas emparejados por técnica, clase y orden | `BattleGlideTests.cpp` («the effects glide between two frames…», «an effect model glides its translation…») | Mejora opcional (`smooth_motion`) |
| Animaciones de los luchadores entre ticks | El cuerpo cambia de pose en cada fotograma | `ClipTween`: el clip en el tiempo entre los dos últimos ticks, un tick por detrás; un clip nuevo o reiniciado desde su principio (mezclado por `ClipFade`); un clip de escena puesto encima sin `follow` (la pose de victoria) se dibuja con el reproductor (`ClipTween::follows`) | `BattleGlideTests.cpp` («a held fighter's clip is drawn between its last two ticks…», «a fighter's new clip…», «a clip played over a held fighter…»); capturas | Mejora opcional (`smooth_motion`) |
| Un clip que empieza (campo y combate) | Cambia de golpe (`anim.c: startAnimation`) | `ClipFade` lo dibuja mezclado desde la pose en pantalla: 0,125 s en el campo y entre posturas, 0,1 s al entrar en una técnica, nada al recibir un golpe; no a través de un teletransporte, un corte o un modelo nuevo | `ClipFadeTests.cpp`; `BattleGlideTests.cpp` («smooth motion changes only the drawing…») | Mejora opcional (`smooth_motion`) |
| Chispas de los golpes y efectos de estado entre fotogramas | Se redibujan en cada fotograma | Los del fotograma anterior emparejados por ranura y dueño (`sparkBehind`, `cloudBehind`, `betweenFrames`) | `BattleGlideTests.cpp` («the status visuals' counts…», «a hit spark and a cloud…») | Mejora opcional (`smooth_motion`) |
| La lógica del combate con y sin movimiento suave | | Misma secuencia de ticks: el hash por tick del combate y de lo que lee del dibujo es igual encendido y apagado | `BattleGlideTests.cpp` («smooth motion changes only the drawing…») | Igual |
| Objeto lanzado en combate | Dibujado en el sitio de cada fotograma de su vuelo | `ItemSprites::setFlyingItem` lo desliza con su propio `PoseGlide`, un fotograma por detrás como los luchadores | `BattleGlideTests.cpp` («smooth motion: a thrown item glides along its flight…») | Mejora opcional (`smooth_motion`) |
| Números de daño (combate y campo) | Suben y bajan una vez por fotograma | Dibujados entre las alturas de los dos últimos fotogramas (`settingsOf(numbers, progress, …)`, `FieldNumbers::tick(seconds, smooth)`); `BattleScreen` los vuelve a publicar en cada tick entre fotogramas del combate | `damage_numbers_tests.cpp` («smooth motion: a number is drawn between…»), `field_numbers_tests.cpp` («smooth motion: a field number…») | Mejora opcional (`smooth_motion`) |
| Partículas del campo: nubes de polvo, chispas, curación | Redibujadas en cada fotograma | `FieldEffects::progress` da la parte del fotograma dibujada; una nube o chispa más vieja que su primer fotograma se dibuja un fotograma por detrás, una partícula de curación se funde desde el tono del contador anterior | `FieldEffectsTests.cpp` («smooth motion: the field's effects…», «…a healing particle fades…») | Mejora opcional (`smooth_motion`) |
| Mariposa sobre un compañero confundido | Salta entre los puntos del círculo | Dibujada entre sus dos últimos puntos, sobre el sitio deslizado del compañero; se queda quieta con el campo en pausa | `FieldEffectsTests.cpp` («smooth motion: the butterfly circles…») | Mejora opcional (`smooth_motion`) |

Horizon 0.0.11 (el mod dw1horizon) enumera lo que dibuja entre fotogramas a 60 imágenes por segundo. Frente a dwe:

| Elemento | dwe |
|---|---|
| Aguja del reloj | Ya suave con o sin la opción: la interfaz la desliza con una transición en tiempo real (`transition: left`, el estilo del HUD de cada aspecto); la aguja se mueve una vez por minuto de juego |
| Barras de cuidado | Ya suaves con o sin la opción: su relleno se desliza con una transición en tiempo real (`transition: right`) |
| Objetos lanzados | Interpolados (nuevo, arriba) |
| Puertas y tapas | Aún sin portar: `Field::turnMapObjectByScript` registra `TurnNotPorted`, así que no hay nada que deslizar |
| Nieve | Ya suave: el clima mueve los copos con el tiempo real de cada imagen (`updateWeather`) |
| Mariposas | Interpoladas (nuevo, arriba) |
| Números de daño | Interpolados, en combate y en el campo (nuevo, arriba) |
| Partículas | Chispas y efectos de estado del combate ya interpolados; las nubes, chispas y partículas de curación del campo ahora también (arriba) |
| Cajas de entrenamiento del gimnasio | Sin interpolar: cambian una vez por fotograma como en el original |

La lógica sigue a 20 fotogramas por segundo (60 ticks): las interpolaciones nuevas solo leen el estado de la lógica y el
alfa del bucle; el hash por tick del combate con la opción encendida y apagada sigue igual («smooth motion changes only
the drawing…»), y las publicaciones extra entre fotogramas del combate no cambian ningún valor del combate.

## Estilo chibi

Mejora opcional y prototipo (el original no la tiene): dibuja un modelo con la cabeza grande, el torso corto y los
miembros cortos (`chibi_style.hpp`, `animation::buildChibiRig`, ver `apps/docs/modules/engine/animation.md`, «Estilo
chibi»), para que los modelos que no son del juego original (los de un mod o un `.glb` importado) se parezcan a los
suyos. Los modelos del original ya son chibi: sus proporciones son la referencia (`models/chibi_profile.yaml`) y
un modelo externo que ya cae dentro de ellas se queda como está. El ajuste `chibi_style` tiene dos valores:

| Valor | Qué se dibuja chibi |
|---|---|
| `off` («No») | Nada |
| `external` («Externos», por defecto) | Los modelos de un paquete que no es del motor y que aún no son chibi |

Un ajuste guardado antiguo con `all` («Todos») se lee como `external`. Se cambia en la fila «Estilo chibi» de [más
opciones](#mas-opciones) del menú de desarrollo, se aplica en el acto y se guarda en los ajustes del usuario;
`--chibi` en la línea de órdenes pasa también los originales por el detector (para depurar; todos salen «chibi ya»).
El origen sale del paquete que gana al resolver el modelo en el sistema de archivos virtual (`isOriginalModel`): un
modelo es del original si ese paquete es del motor y está en la capa base o remaster; uno de la capa de mods o de
usuario es externo. `ActorPoses::setChibiMode` lo aplica al jugador, al compañero, a los PNJ del campo y a los
luchadores del combate, que son los mismos actores del campo.

Cada modelo externo deja en el registro (nivel info; los originales en debug) la decisión: forma, si ya es chibi o se
cambia y con qué factores, y cada proporción que se salía con su rango y cómo queda dibujada.

Solo cambia el dibujo: las animaciones son las mismas, el modelo mide lo mismo que antes (solo cambian sus
proporciones), los pies siguen en el suelo en cada fotograma y las colisiones, velocidades y tamaños que lee la lógica
son los del original. Los puntos de los efectos que salen de un hueso
(`nodePoint`, `bonePoint`) y las caras del compañero y de los PNJ siguen la silueta chibi (`drawnJoints`). Cada
modelo calcula su forma al cargarse; un cuerpo que la detección no reconoce se queda como está, y `models/chibi.yaml`
del paquete del juego corrige una especie (apagarla, su forma, la parte de un hueso o sus factores). Una especie
instalada cuyo `species.yaml` dice `chibi: false` ([carpetas de especies](../../modding/species.md)) nunca se dibuja
chibi (`optsOutOfChibi`, el tercer argumento de `drawsChibi`); el ajuste decide para el resto.

`--model-viewer <especie>/model --chibi [--viewer-yaw <grados>] [--viewer-frame <unidades>]` enseña una especie
quieta y andando, original y chibi una al lado de otra, de frente (0) o de lado (90); `--viewer-frame` fija la altura
encuadrada para comparar modelos a la misma escala. Quedan sin seguir la silueta chibi las sombras y los
retratos. Pruebas aisladas en `tests/ChibiStyleTests.cpp` (un humanoide alto de cajas en un paquete de mod no es chibi, se
dibuja dentro del perfil, igual de alto y con los pies en el suelo, uno del original no cambia, y una especie instalada
con `chibi: false` se dibuja como está).

## Aviso de guardado

Mejora opcional, encendida por defecto (el original no autoguarda y no dice nada cuando su máquina de guardado
escribe): mientras el juego guarda, un `species_an` pequeño, de cuerpo entero y de perfil, va de un lado a otro,
andando o corriendo, junto a «Guardando» («Saving» en inglés, clave `save.saving`) en la esquina inferior derecha. El
ajuste `save_notice` (fila «Aviso de guardado» de [más opciones](#mas-opciones) del menú de desarrollo, guardado en
los ajustes del usuario) llega a `SaveIndicator::setEnabled` desde `PlaySession`; apagado, no se ve nada.

- **Cuándo.** `SessionSaves::savesWritten` cuenta cada guardado que la sesión escribe: el autoguardado, la máquina de
  guardado, `save("slot_NN")`, el del menú de dormir y el de la ranura de una partida nueva. `SaveIndicator` lo mira al
  final de `PlaySession::update`, cuando ya se escribió todo lo del frame, y con un guardado nuevo arranca
  `SaveNotice`: entero 1,5 s desde la escritura y después se desvanece en 0,5 s; otro guardado en ese tiempo lo empieza
  de nuevo. Un guardado que espera a que acabe una escena de cuidados (`savesWait`) no lo enseña hasta que se escribe.
  El aviso nunca retrasa la escritura: solo mira el contador. Un autoguardado que se salta porque la partida no tiene
  ranura y todas tienen otra partida (`SessionAutosave::autosavesSkipped`, ver [Autoguardado](#autoguardado)) enseña el
  mismo aviso con otro texto y sin la figura: «Sin autoguardado: todas las ranuras tienen otra aventura. Guarda desde
  el menú.» (`save.autosave_no_slot`, ajuste `save_indicator.text`).
- **Dónde.** El documento `ui/save_indicator` está mostrado toda la partida, transparente entre guardados (así está
  siempre maquetado y no le quita el foco a un menú). Mientras se ve, `SaveIndicator` toma los rectángulos de lo que
  dibujan los demás documentos (`Ui::drawnRects`: textos, cajas e imágenes; no las capas que tapan media ventana o más,
  como el velo de la máquina de guardado) y lo sube desde su esquina hasta el sitio más bajo libre con 6dp de margen
  (`liftClearOf`, ajuste `save_indicator.lift`, en píxeles), por ejemplo encima de las barras de felicidad y
  disciplina del aspecto original. Si ningún sitio de su lado está libre, no se ve. Solo se vuelve a colocar cuando
  algo le cae encima, para no seguir a una ventana que se desliza.
- **La figura.** `SaveFigure` carga el modelo de `species_an` (la especie `gabu`) del contenido extraído del
  jugador y sus clips de andar (el 2) y correr (el 4), los del compañero; si falta uno usa el otro y, sin ninguno, el 0.
  Los usa sin el movimiento de raíz. Lo dibuja de perfil, entero y algo más alto que las mayúsculas del texto, en una
  textura propia de 288x96 (`runtime/save-figure`) que el documento pinta como una tira de 72x24dp, solo los frames en
  que el aviso se ve. `LaneRunner` lo lleva por un carril a lo ancho de la tira y en cada punta se da la vuelta en 0,2 s
  mirando a la cámara. Cada vuelta anda o corre a la velocidad del compañero para ese paso (452 y 870 por segundo): casi
  siempre alterna, y de vez en cuando repite (nunca dos veces seguidas). Lo decide un hash del número de vuelta, así que
  es siempre igual y no toca el azar del juego. Mientras gira tiene las piernas quietas; si la vuelta nueva cambia de
  clip, el giro funde la zancada en la que acabó con el principio del clip nuevo, sin saltos. Sin el modelo
  (contenido incompleto) el ajuste `save_indicator.figure` es falso y el aviso enseña solo el texto. En git no hay nada
  del modelo ni capturas.
- **Aspecto.** En el aspecto original es una de las ventanas del original (`.original-box`) con el texto en la fuente
  del aspecto original a 22dp (dos veces su celda de 11 píxeles); en el moderno, una píldora oscura.

La ruta `route-save-indicator.yaml` lo comprueba con el guardado de la consola, el autoguardado de un cambio de mapa, la
máquina de guardado y el menú de pausa abierto a 1280x720, y a 1920x1080 y 1024x768; cada captura pasa
`expect_clear: save_indicator` (no pisa nada de otro documento) y `text_fit`. Al final apaga la opción y comprueba que
un guardado no lo enseña. Tests: `the save notice holds ...`, `the figure trots its lane back and forth ...`, `the
lane's laps mostly alternate ...`, `the indicator goes just above the windows ...`, `the indicator shows for each save
written ...`, `a skipped autosave shows its own notice ...` y `the indicator moves up clear of a window ...`
(`apps/game/tests/save_indicator_tests.cpp`).

## Autoguardado

Mejora opcional, encendida por defecto (el original no autoguarda). Cuándo autoguarda lo dice el ruleset (sección
`save`); dónde, la partida: **la misma ranura que los guardados del jugador**, la que se cargó o a la que se guardó por
última vez, así que no hay ranuras de autoguardado aparte y «Continuar» carga siempre lo último. Las reglas (partida
nueva sin ranura → primera vacía; nunca sobre otra partida; sin vacías se salta y lo dice el aviso) están en
[save.md](../../architecture/save.md#ranuras-autoguardado-y-copias).

| Dónde se cambia | Teclado | Mando |
|---|---|---|
| En partida (aspecto moderno) | Tab, «Opciones», fila «Autoguardado» (Sí/No) | Botón norte, «Opciones», «Autoguardado» |
| En partida (aspecto original) | Tab, «Jugador», Tab, «Opciones», «Autoguardado» | Botón norte, «Jugador», botón norte, «Opciones», «Autoguardado» |
| En el título | «Opciones», «Autoguardado» | Igual |

La fila envía la orden `autosave` (verdadero o falso); `changeAutosave` (`save_indicator.hpp`) publica el ajuste
`autosave` y lo guarda en los ajustes del usuario (`autosave: false`), y `PlaySession` lo pasa a
`SessionAutosave::setAutosaveEnabled`. Apagado, la partida no autoguarda nunca (descarta una petición pendiente) y no sale
aviso; los guardados del jugador (dormir, máquina de guardado, `save("slot_NN")`) no cambian.

En las listas del título (las dos pieles) solo están las ranuras manuales; «Continuar» empieza con el cursor en la
partida guardada más reciente (`save.slots.newest`) y la carga sin más preguntas (ya no hay pregunta de «autoguardado
más reciente»). Los `autosave_NN.yaml` de versiones anteriores siguen en la lista mientras estén en el disco, como
«Autoguardado N» («CONTINUAR AUTO N» en el aspecto original, con «Autoguardado N» en el cuadro de
abajo): se cargan y se borran, nunca se escriben, y al cargarlos la partida sigue en la ranura manual que nombran.
El punto de recuperación de un teléfono se lista igual ([save](../../architecture/save.md#ranuras-autoguardado-y-copias)):
`PhoneSignals` (`apps/game/src/loop/`) lo escribe cuando `platform::BackgroundWatch` llama, y el comando de consola `app_background` manda el mismo
evento en un ordenador.
Tests: `the autosave option is published ...` (`save_indicator_tests.cpp`), `the pause menu's autosave row ...`
(`core/display/GraphicsOptionsTests.cpp`), `over the title the options page keeps its tabs and rows ...`
(`packages/engine/ui_rmlui/tests/OptionsNavigationTests.cpp`), `continue starts
on the newest save ...` (`save_flow_tests.cpp`) y los de la sesión ([session](session.md)).

## Hora en dígitos

Mejora opcional, encendida por defecto (el original solo tiene el reloj de esfera): bajo el reloj del HUD del campo, una
caja pequeña dice la hora del juego en cifras, de 24 horas, «08:54». Es la hora y el minuto del día del juego, los
mismos que mueven la aguja y el punto de la esfera (`hud.clock.hour` y `hud.clock.minute`). El ajuste `digital_time`
(fila «Hora en dígitos», «Digital time» en inglés, de las opciones del menú de pausa, guardado en los ajustes del
usuario) llega como ajuste de la UI desde `PlaySession`, y el script del HUD (`ui/hud/view.lua`) pone con él la
clase `digital` en `#field-clock`.

- **Cuándo cambia.** El texto solo se escribe cuando cambia el minuto (o el idioma): el HUD redibuja su estado con
  cada `hud.revision`, que el juego solo sube cuando algo cambia, y el script guarda la última hora escrita, así que un
  frame sin cambios no construye ningún texto.
- **Dónde.** Es parte del reloj (`#field-time` dentro de `#field-clock`), así que se ve y se esconde con él: el
  campo parado (menús, combates, escenas) lo quita a la vez que el reloj se desliza fuera, y se funde con el HUD en los
  cambios de mapa. En el aspecto original es una caja de 96dp de ancho con el marco de las ventanas del original
  (`.original-box`) y el fondo negro, para leerse sobre cualquier suelo, centrada bajo la esfera, con las cifras en
  blanco en la fuente del aspecto original a 22dp (el doble de su celda; la fuente de mapa de bits solo se dibuja a
  múltiplos enteros y el triple no cabe en la caja). Con escalas no enteras (1920x1080 es x1,5) las esquinas del marco
  no casan del todo con sus líneas, como en todas las cajas del aspecto original; en una caja tan baja se nota más. En
  el moderno, que no dibuja la esfera, es la hora grande de su panel, y apagada el panel solo dice el día.

La ruta `route-digital-time.yaml` hace capturas por la mañana a 1280x720, 1920x1080 y 1024x768, por la noche, con el
menú de pausa y con la opción apagada; cada captura con la caja pasa `expect_clear: hud#field-time` (no pisa nada del
HUD ni de otro documento, ver [UI](../engine/ui.md)) y `text_fit`. Tests: `the field clock tells the game time in
digits as HH:MM while the option is on` (`packages/engine/ui_rmlui/tests/FieldHudTests.cpp`), `one part of a document is checked against
the rest of it but the panel round it` (`packages/engine/ui_rmlui/tests/text_fit_tests.cpp`) y los ajustes del usuario
(`apps/game/tests/core/settings/UserSettingsTests.cpp`).

## Caminar con teclado o ratón

Opción de dwe (el original solo tiene el mando): «Caminar con» (`walk_control` en `settings.yaml`: `keys` o
`mouse`; `apps/game/src/walk_control.hpp`) dice qué mueve al jugador en el campo, y nunca son los dos a la vez. Por
defecto es `keys`, como el original: WASD, las flechas y el mando lo mueven, y un clic en el suelo no lo lleva a
ningún sitio ni lo arrastra al mantenerlo, así que un clic perdido nunca echa a andar al jugador. Con `mouse`, el clic
en el suelo lo lleva allí y mantenerlo lo arrastra, y las direcciones del teclado y del mando no lo mueven. Los menús y
los diálogos aceptan teclas y clics con las dos (un clic sigue siendo confirmar, y cerca del jugador habla o usa lo que
tiene delante). Está en las opciones del menú de pausa (fila `walk-control`). Cambiarla suelta el destino que llevara
el jugador (`WalkControlChanger`, `HostPlayer::dropMoveTarget`), así que no sigue andando hacia un clic de antes. Un
autotest no lee `settings.yaml`: usa `mouse` en las rutas de ratón y `keys` en las demás, o lo que diga
`walk_control` en la ruta. Tests: `apps/game/tests/walk_control_tests.cpp` (los dos modos y el cambio, que suelta el
destino); ruta `route-walk-control.yaml`.

## Minimapa bajo las ventanas

Regla de dwe (el original no tiene minimapa): el minimapa del HUD nunca se dibuja encima de una ventana, con cualquier
aspecto, tamaño de ventana y tamaño de minimapa. Cada frame, antes de maquetar la UI, `MinimapCover`
(`apps/game/src/minimap_setting.hpp`) mira la última maqueta: si algo que dibuja otro documento mostrado
(`Ui::drawnRects`: el menú de pausa, la página del compañero, la ventana de un comerciante o de la tienda de cartas, un
cuadro de resumen) pisa la caja de `#minimap`, publica `hud.minimap_covered` y el script del HUD pone la clase
`covered`, que lo deja en su sitio sin dibujarlo (`visibility: hidden` en `ui/hud/structure.rcss`, común a todos los
aspectos). Vuelve cuando nada lo ha pisado durante 0,25 s (`MinimapCover::HoldSeconds`), para que una caja que se
cierra con una transformación, que `drawnRects` no cuenta, no lo destape mientras encoge. Las ventanas no se mueven:
donde no llegan a su esquina (el menú de pausa moderno a 1280x720 o 1920x1080 con el minimapa grande) el minimapa se
sigue viendo.

La ruta `route-minimap-clear.yaml` pone el minimapa siempre visible y grande y comprueba con `expect_clear` el menú de
pausa, la página del compañero y el minimapa con el menú cerrado a 1280x720, 1920x1080 y 1024x768 (a 1024x768 el menú
moderno lo tapa y el minimapa se esconde); `route-bulk-cards.yaml` y `route-bulk-trade.yaml` (esta con el minimapa
grande a 4:3) comprueban igual la tienda de cartas y el trueque. Tests: `the minimap hides while a window lies over it
and shows a moment after it leaves` y `the HUD draws no minimap under a window, whatever the window`
(`apps/game/tests/minimap_setting_tests.cpp`).

## Cambios en lote

Mejora opcional, encendida por defecto: el ajuste `bulk_trades` (fila «Cambios en lote» de [más
opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario) llega desde
`PlaySession::setBulkTrades` a `TradeScreen::setBulk` y a `CardPacks::setBulkPacks` y `MeritShopScreen::setBulk`.
Encendido, el trueque de objetos, los sobres de la tienda de cartas y el canje de méritos (cartas que da y objetos que
toma) preguntan cuántos de una vez, y la granja de carne vende en un puesto en cualquier cantidad (mejora de historia
3, `StoryImprovement::BulkTrades`; [puestos](../../modding/story.md#puestos)); apagado, van de uno en uno como el
original. Las reglas y la prueba de igualdad están en [screens.md](screens.md#cambios-en-lote).

## Requisitos de evolución

Mejora opcional, encendida por defecto (el gráfico de evolución del original solo dibuja las líneas): en la pestaña
«Árbol» («Chart») de la página del jugador, al abrir una forma (Intro) el cursor pasa por sus evoluciones (flechas
arriba y abajo; izquierda vuelve a la vista original con las formas de origen, derecha vuelve al cursor). Un panel a la
izquierda dice lo que pide la evolución bajo el cursor: el rango de errores de cuidado, el de peso, cada stat mínimo
(HP y MP en sus unidades, el original los compara divididos entre 10) o, para un destino de novato, que el stat más
alto del partner sea uno de los preferidos, y las condiciones extra (forma previa, disciplina, felicidad, batallas,
técnicas). Una evolución especial (sin errores ni peso) sale como «Evolución especial»; la de un bebé, «Siempre».

En el árbol del propio compañero cada línea lleva al lado su valor actual, verde si cumple y rojo si no, y una marca
(✓ o ✗) por grupo; abajo, «3 de 4 listos» y la hora de la revisión («Revisión 17/72 h»: el contador y las horas de su
nivel; el fallback del novato con las suyas). La regla es la del original (`evolution.c: calculateRequirementScore`):
un punto por grupo (errores de cuidado como mínimo, o como máximo con la marca 0x10; peso dentro de ±5; stats; un extra
cualquiera) y pasa con 3 de 4; entre las que pasan, la elección de la revisión (la puntuación más alta en bebé grande,
la media más alta de los stats pedidos en novato y campeón, con la preferencia por formas no criadas), y un novato sin
candidata pasa a `species_ar` desde las 96 horas. La línea de la forma que elegiría la revisión brilla en verde y dice «La
elige al revisar»; las demás se atenúan. Si la revisión elegiría otra forma, lo dice («Al revisar: …»).

Una forma que el jugador aún no ha descubierto (la casilla gris, sin imagen: no está entre las criadas,
`player.chart.raised`, la misma marca que usa el gráfico) sale como «???» y sin nada de su requisito, ni puntos ni
brillo, en el árbol del compañero y en los de las demás especies; descubierta, lo enseña todo. Si la revisión elegiría
una forma no descubierta, solo dice «Al revisar: ???» («Next check: ???»). `ChartRequirements` no publica los valores
del partner de esas formas y da su número como -2 en `evoreq.partner` (`encodeOutlook`, `shownTargets`).

Todo sale de `Evolution::outlook` y `Evolution::report` ([evolution.md](../game/evolution.md)), las mismas reglas que
deciden la evolución: `ChartRequirements` (`chart_requirements.cpp`), mientras el menú de pausa se ve, publica una vez
los requisitos de cada forma (`evoreq.req.<especie>`, «clave:rango|…») y las horas por nivel (`evoreq.hours`), y en
cada fotograma en que algo cambia los valores del partner (`evoreq.partner`, `evoreq.partner.<especie>`) y sube
`evoreq.version`; la lógica del menú (`pause_menu/`) dibuja el panel y el cursor. El ajuste
`evolution_requirements` (fila «Requisitos de evolución» de las opciones del menú de pausa, guardado en los ajustes del
usuario) apagado deja el gráfico original. El gráfico solo existe en el aspecto original; la fila de la opción está en
los dos.

La ruta `route-evolution-requirements.yaml` abre el gráfico del compañero con el teclado (en una partida nueva todo
destino es «???»), mueve el cursor, pasa por la vista original, descubre `species_i` y `species_bb` (disparadores 0x200 + su
número), le da bayas grandes para mover el peso (con una `species_bb` queda con 3 de 4; con tres la revisión elige
`species_ai`, sin descubrir: «Al revisar: ???») y lo abre de nuevo a 1280x720, 1920x1080 y 1024x768 con `text_fit` y `expect_clear: pause_menu`; al final apaga y enciende la
opción. Tests: `apps/game/tests/chart_requirements_tests.cpp` (rangos, filas y formas no descubiertas), `packages/game/evolution/tests/report_tests.cpp`
(los puntos del informe son los de la puntuación en cada mezcla de grupos; la forma que da `outlook` es la que elige
`checkNatural`) y `the chart's outlook names the form the next check evolves the partner into`
(`packages/session/tests/EvolutionSaveStoryTests.cpp`).

## Carteles traducidos

Mejora opcional, encendida por defecto (la versión americana dejó muchos carteles de los mapas en japonés): los
carteles pintados en los fondos se escriben otra vez en el idioma del jugador (módulo [signs](../engine/signs.md)). El
ajuste `translated_signs` (fila «Carteles traducidos», «Translated signs» en inglés, de las opciones del menú de pausa,
guardado en los ajustes del usuario) llega a `FieldSigns::setTranslatedSigns` desde `PlaySession`; apagado, el mapa
muestra las texturas originales.

- **Al entrar en un mapa.** `FieldMistLayer::enterMap` guarda las imágenes del mapa tal como se leyeron y pinta los
  carteles del idioma antes de `MapRenderer::setMap`.
- **Al cambiar el idioma o la opción.** `finishTick` compara la clave de lo pintado (idioma, revisión del catálogo y
  opción) y, si cambió, sube otra vez el fondo y las texturas de los sprites (`MapRenderer::updateImages`) sin
  recargar el mapa.
- **`--dump-signs`** (`sign_dump.cpp`) escribe las imágenes de un mapa con rejilla para escribir overlays
  ([guía](../../guides/signs.md)).

## Extras de la ficha

Mejora opcional, encendida por defecto: el ajuste `status_extras` (fila «Extras de la ficha», «Status extras» en
inglés, de las opciones del menú de pausa, guardado en los ajustes del usuario) llega como ajuste de la UI desde
`PlaySession` (`StatusExtrasSetting`). Encendido, la ficha del compañero enseña lo que el original sabe y esconde:
cansancio, felicidad, disciplina y virus con número, errores de cuidado, combates, horas despierto, vida restante y
contador de evolución; apagado, la ficha es la del original. `PartnerMenu` añade a la vista las horas desde las que
mira la evolución el nivel del compañero (`EvolutionAdapter`, `Evolution::checkHoursFor`). Dónde va cada uno en cada
piel y de dónde sale cada valor: [screens.md](screens.md#extras-de-la-ficha).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Ficha del compañero con más datos | La vista de estado (`game_menu.c`) dibuja nombre, edad, peso, vidas, HP, MP, stats, especialidades, tipo, patrón de actividad, felicidad, disciplina y virus (sin número); el cansancio, los errores, los combates, el horario de sueño, la vida restante y el contador de evolución existen en `PartnerPara` pero no salen | Con la opción: cansancio y número de las barras de cuidado, errores y combates, horas despierto de hoy, vida restante y contador de evolución con las horas de la comprobación de su nivel, en las dos pieles y los dos idiomas; todo leído del estado del compañero y de las reglas de evolución. Apagada, la ficha del original | `partner_status_view_tests.cpp` («…tiredness and the care mistakes…», «…battles, the lifetime, the evolution counter and the waking hours»); `SessionPlayTests.cpp` («the partner view carries the lifetime, the counters and the sleep schedule it lives by»); `report_tests.cpp` («a form's check hours are its level's…»); `UserSettingsTests`; ruta `route-status-extras.yaml`; capturas antes/después en las dos pieles | Mejora (opción) |

## Nombres largos

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `long_names` (fila «Nombres largos» de
[más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario) llega como ajuste de la UI
desde `PlaySession` (`LongNamesSetting`). Encendido, la caja de nombres (la de la entrevista y la de la rutina 32)
admite hasta 12 letras (`LongNameLength`, `flow/options/NamingTypes.hpp`); apagado, las 6 del original
(`naming.length` de `rules/original/new_game_scene.yaml`, `initializeNamingBuffer`). Doce es lo que cabe en la caja
del nombre del original (149 píxeles, una letra cada 12), así que la caja de nombres no cambia de tamaño en ninguna
piel. El cambio vale desde la siguiente caja que se abra; un nombre ya dado se queda como está.

Dónde se dibuja un nombre y qué hace uno largo:

| Lugar | Qué hace |
|---|---|
| Caja de nombres (`ui/naming_box`) | 12 casillas; caben en la caja del nombre de las dos pieles |
| Cuadros de diálogo (`ui/story_textbox`, también la charla del torneo) | Una fila que el nombre hace más ancha que la caja se estrecha desde su borde izquierdo (`ui/common/fit_text.lua`); las filas que caben no se tocan, así que con nombres de 6 letras todo queda como el original |
| Página del jugador (aspecto original) | Con más de 6 letras la caja del nombre crece 12 píxeles por letra (clase `long-player-name`) |
| Ficha del compañero | Su caja ya cabe 12 letras (crece para un nombre de especie más largo) |
| Lista de partidas (`ui/save_slots`) | La línea «nombre (especie)» se estrecha si no cabe |

Medido: ruta de prueba con el jugador «WWWWWWWWWWWW» y el compañero «Bartholomews» (la clave de ruta `names`), y la
caja de nombres en la entrevista (la clave `new_game_scene: true`); capturas antes/después
en las dos pieles.

## Nombre del compañero opcional

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `optional_partner_name` (fila «Nombre del
compañero opcional» de [más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario).
Encendida, el cuadro de nombres (el de la apertura y el de la rutina 32) acepta OK sin nombre cuando pide el del
compañero: el compañero queda sin nombre propio y se le llama por su especie, así que su nombre lo sigue al
evolucionar o renacer (los sitios que dibujan el nombre ya caen en la especie: `partnerNameOf`,
`StoryPageText::partnerName`). En la apertura, la pregunta de confirmación muestra el nombre de la especie. El nombre
del jugador sigue pidiendo al menos una letra, y con la opción apagada OK sin nombre se rechaza como en el original
(`tickNamingBox`).

| Dónde | Qué |
|---|---|
| `flow/options/NamingEditor.cpp` (`accept`) | OK sin nombre pasa solo para el compañero y solo con la opción |
| `flow/new_game/InterviewBox.hpp` (`InterviewNames::shownPartner`) | El nombre de la especie en las líneas de la apertura mientras el compañero no tiene nombre |
| Prueba | `naming_box_tests.cpp` ("OK with no name keeps the partner unnamed only with the optional partner name") |

## Nombres en todos los idiomas

Un añadido del motor para los idiomas con otros alfabetos (no cambia ninguna regla). La rejilla del ruleset
(`naming.rows`) es la página latina; `naming.pages` de `rules/original/new_game_scene.yaml` añade páginas antes de ella
por idioma, con las mismas filas cada una: el ruso tiene una página cirílica (mayúsculas a la izquierda, minúsculas a
la derecha), el japonés páginas de hiragana y katakana (con los kana sonoros y pequeños y `ー`), el coreano una página
de letras hangul (consonantes a la izquierda, vocales a la derecha). Las teclas de página (`tab_previous`, `tab_next`:
Q y E, o los gatillos superiores) y un clic en las flechas junto al nombre de la página las pasan; el nombre puede
mezclar las letras de todas las páginas del idioma. El alemán, el español, el francés y el portugués añaden una página
de sus letras con tilde después de la latina (`after_rows: true`): «ÄÖÜ» (con ß), «ÁÉÍ» (con Ñ), «ÀÂÇ» (con Œ y Æ) y
«ÁÂÃ», mayúsculas a la izquierda y minúsculas a la derecha, para poder escribir y teclear un nombre como «Jürgen» o
«Íñigo». El chino, y los otros idiomas sin alfabeto propio, siguen con la página latina.

- **El coreano** junta sus letras en sílabas al escribirlas, como un teclado coreano (`hangul_input.hpp`): ㅎ ㅏ ㄴ da
  한, una vocal tras una sílaba cerrada se lleva su última consonante (한 + ㅏ = 하나), y borrar quita una letra cada vez
  (한 → 하 → ㅎ). Una sílaba solo se forma si las fuentes la dibujan; el largo del nombre cuenta sílabas.
- **Texto tecleado**: el chino, el japonés y el coreano escritos con el método de entrada del sistema pueden traer
  también cualquiera de sus caracteres fuera de las páginas (`naming.typed_beyond_pages`), si las fuentes de la UI los
  dibujan (`Ui::fontsDraw`), así un nombre nunca muestra una caja. En los demás se rechaza un carácter fuera de las
  páginas, como antes.
- **Las partidas** guardan el nombre tal como se escribió (UTF-8), sea cual sea la escritura; una partida guardada en
  un idioma carga el mismo nombre en cualquier otro.

La caja publica `naming_box.pages`, `naming_box.page` y `naming_box.page_name`, y `naming.state()` los devuelve como
`page` (index, count, name_key). Los nombres de las páginas (`naming.page.*`) son sus primeras letras, iguales en todos
los idiomas. Probado: `apps/game/tests/naming_box_tests.cpp`, `hangul_input_tests.cpp` y la ida y vuelta de la partida
en `packages/session/tests/SessionSaveTests.cpp`.

## Espacio tras los nombres

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `name_spacing` (fila «Espacio tras los
nombres» de [más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario), que llega como
ajuste de la UI desde `PlaySession` (`NameSpacingSetting`, `story_text_rows.hpp`).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Nombre insertado pegado a la palabra siguiente | `script_textbox.c: showTextbox` copia el nombre tal cual (códigos 5, 6, 7, 8, 9, 0x11 y 0x12; `getSpeakerName`, `DIGIMON_NAME`, `MOVE_NAMES`, `ITEM_NAME`, `BGM_TRACK_NAMES`, `TOURNAMENT_NAMES`) y `drawString2` no añade nada; diez textos del original no llevan espacio tras el nombre (MAPHEAD 0x5cbe, el nombre de una técnica y la palabra siguiente; 0x5b94, 0x4ac4 tras `{partner}`; cinco de las cartas y dos del guion 132 tras el nombre de una especie). Medido: los bytes del guion en la RAM (`MAPHEAD_SCRIPT_PTR` + 0x5cbe) son `08 F3` y luego la primera letra de la palabra, sin espacio; con `SCRIPT_POINTER` llevado a ese texto en un cuadro abierto (estado `save_machine_intro`) el juego dibuja el nombre y la palabra juntos | Cada nombre que rellena una etiqueta (`StoryPageText::pageText`, `TournamentScheduleScreen`) acaba en la marca `NameEnd`; `appendPageRows` la quita y, con la opción, pone un espacio si lo siguiente (tras las etiquetas de color) es una letra o una cifra; ante un signo, un espacio, un salto de línea o el final de la página no pone nada. Sin la opción, el texto pegado como en el original | «a name the text runs into the next word gets a space with name spacing» (`story_text_rows_tests.cpp`) | Mejora (opción) |

## Descripción en las tiendas

Como el original: en la lista de una tienda, Pausa (P, o Start en el mando) sobre un objeto abre su descripción en una
caja de una línea bajo la lista, con el aspecto de la caja del dinero (`ui/shop_menu`, fase `description` de
`ShopScreen`); aceptar, cancelar o Pausa la cierran y vuelven a la lista con el mismo objeto. Mientras la tienda está en
la lista o en la descripción, Pausa no abre el menú de pausa (`ShopScreen::holdsPause`); la UI entrega Pausa y el botón
de menú (Tab, el botón superior del mando) al documento como la misma acción `menu`, así que `ShopScreen::press` los
distingue: el botón de menú sigue volviendo atrás como antes.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Descripción del objeto en la tienda | `tickItemMenu`: Start sobre una fila llama a `createItemMenuDescriptionBox` (caja de 264 × 22 junto a la fila); `tickItemMenuDescriptionBox` la cierra con aceptar, cancelar o Start | `ShopScreen` pasa a la fase `description` con la fila del cursor (`shop_cursor`) y publica `shop.described` y la descripción de cada fila; el documento muestra la caja en el sitio de la de la bolsa | Ruta `route-shop-description.yaml` (en las dos pieles: Pausa abre y aceptar cierra la caja, que no tapa la lista) | Igual que el original |

## Recordar el sitio de la tabla

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `remember_chart_place` (fila «Recordar el
sitio de la tabla» de [más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario; el
menú de pausa lo lee solo). Encendida, una vez mostrada la tabla de evolución en una partida, la página del jugador
vuelve a abrirse en la pestaña donde se dejó, la tabla en su página y su cursor en vez de la casilla del compañero, y
la tarjeta de requisitos se abre otra vez si estaba abierta al cerrar el menú; al reabrir la tarjeta de la misma
forma, su cursor vuelve al destino donde estaba. Apagada, lo del original: la página empieza en su primera pestaña y
la tabla en el compañero.

| Dónde | Qué |
|---|---|
| `ui/pause_menu/chart/page.lua` (`remembers`, `go_back`, `show`) | La página y el cursor de la tabla entre visitas |
| `ui/pause_menu/player.lua` (`enter`, `show_tab`) | La última pestaña y la tarjeta abierta otra vez |
| `ui/pause_menu/chart/detail.lua` (`show`) | El cursor de la tarjeta otra vez en el mismo destino |

## Iconos animados

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `animated_icons` (fila «Iconos animados»
de [más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario; el menú de pausa lo lee
solo). Cada icono de especie de la tabla y de la Ciudad son dos fotogramas de 16 × 16 lado a lado (las casillas de la
hoja de la tabla y el `icon.png` de 32 × 16 de una especie de la comunidad,
[formats/evolution-tree.md](../../formats/evolution-tree.md)); el original muestra el segundo solo bajo el cursor de
la tabla, como destello. Encendida, cada icono criado de la tabla y cada residente de la Ciudad alterna sus dos
fotogramas, medio segundo cada uno (20 pasos por segundo, diez en cada fotograma), cada icono tres pasos después del
anterior para que no se muevan a la vez; el icono bajo el cursor conserva el destello del original. Un residente que
falta (su silueta gris) se queda quieto. Apagada, los iconos quedan quietos como en el original.

| Dónde | Qué |
|---|---|
| `ui/pause_menu/chart/page.lua` (`idle_frame`, `tick_icons`) | Los fotogramas de la tabla y el destello del cursor |
| `ui/pause_menu/city.lua` (`tick_icons`) | Los residentes de la Ciudad |
| `ui/pause_menu/player.lua` (`tick_icons`) | La pestaña mostrada mueve sus iconos |

## Extras de la tienda

Mejora opcional, encendida por defecto: el ajuste `shop_extras` (fila «Extras de la tienda» de [más
opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario). Lo leen los documentos como
ajuste de la UI; `Game` lo cambia en el título y en la partida (`UiToggleOptions`, `flow/title/TitleOptions.hpp`).
Encendido, la tienda enseña bajo la lista la descripción de la fila con foco, cuántos tiene ya el jugador de cada
objeto en venta (`ShopTrade::owned`, la suma de las casillas de la bolsa), y en la caja de cantidad cuántos tiene y el
dinero que le quedará tras la compra o la venta (`shop.amount.owned`, `shop.amount.money_after`). El dinero ya estaba
siempre a la vista. Apagado, la tienda del original. Cubre las tiendas de objetos y el reciclaje; las tiendas de
cartas y de méritos no. Lo comprueban la ruta `route-shop-description.yaml` (compra uno y la fila pasa a `x1`) y
`bag_tests.cpp` («the total of an item counts every stack…», `Inventory::totalOf`).

El banco de objetos (el que abre la historia) también la lee: encendida, cada fila de sus dos
listas muestra el icono del objeto antes del nombre, como la lista del canje de méritos (`itemKeeperSettings` publica
`item_keeper.<lista>.<fila>.icon` e `icon_rect` desde `screens::itemIconOf`; `ui/item_keeper/logic.lua` los dibuja con
`game_menu.draw_icon`). Los títulos de la ventana y las etiquetas de columna quedan en una línea en todos los idiomas y
pieles, con o sin la opción.

## Reducir destellos

Una opción de accesibilidad, `reduce_flashes` (fila «Reducir destellos», «Reduce flashes» en inglés, pestaña Interfaz,
**desactivada por defecto**, guardada en los ajustes del usuario, se aplica al momento): el rayo de la tormenta ya no
parpadea sobre todo el mapa sino que crece una sola vez, lento y tenue (`lightningGlow`: como mucho una quinta parte
del destello, en 1,2 s), y el destello de pantalla completa de una técnica (un velo aditivo, o uno opaco y claro,
`reducedFlash`) solo suma una cuarta parte de su color. Los velos oscuros y los fundidos, las chispas y los quads con
textura quedan igual. Solo cambia el dibujo: el combate, el trueno y el tiempo no cambian. Pruebas:
`WeatherParticlesTests` («with reduce flashes the lightning swells softly…»), `ReducedFlashTests`,
`ReduceFlashesSettingsTests`.

## Comida favorita

Cada especie tiene una comida favorita (`favoriteFood` en la tabla de especies). El original la usa al comer y al
rechazar objetos, pero no la enseña en ningún sitio: hay que adivinarla. dwe porta su efecto y, con la Mejora
opcional `favorite_food` (fila «Mostrar la comida favorita», «Show favourite food» en inglés, pestaña Interfaz,
**encendida por defecto**, guardada en los ajustes del usuario), la enseña:

- En la ficha del compañero (las dos pieles), una fila «Comida favorita» con el nombre de la tabla de
  objetos (`partner.favorite_food`). Las especies recién nacidas tienen como favorita el objeto 0, que no es una
  comida: la fila dice «Ninguna». `ItemCatalog::favoriteFood` solo da la favorita si es una comida
  (`item_use.meals`). En la piel original va en el final libre de la fila del rótulo «Perfil» (las filas del perfil
  ya están llenas); en la moderna, bajo el peso, con las filas del perfil a 24dp para que las condiciones sigan
  acabando antes de las tarjetas.
- En toda lista donde se da o se usa un objeto (la bolsa del campo, la bolsa de combate y la lista de la tienda), la
  favorita sale en dorado y con una marca que no depende del color: en la piel original el corazón de la ficha junto
  al icono, en la moderna un punto dorado; en la tienda, un borde dorado a la izquierda de la fila
  (`bag.slot.<i>.favorite`, `shop.row.<n>.favorite`).
- Sigue al compañero actual: el menú del compañero publica sus ajustes en cada fotograma, así que tras una
  evolución la ficha y la bolsa ya marcan la favorita de la nueva especie.

Apagada, la ficha y las listas se ven como en el original.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Comer la favorita: energía ×14/10, felicidad +2 | `item.c: handleFood` | `applyFood` | `hunger_tests` | Igual |
| Con hambre, comer bastante o la favorita hace celebrar al compañero (clip 0xb) | `partner_impl.c: partnerHandleFoodFeed` (`startAnimation` 0xb) | `answerHunger` emite `EventKind::Cheered`; `FeedScene::cheer` toca el clip `partner_cheer` de `field_items.yaml` una vez (`PartnerSceneClip::playPartnerClipOnce`); en combate no | `hunger_tests`: «a hungry partner cheers when it eats enough or its favourite food» | Igual |
| Sin hambre, rechaza la favorita un 20 % de las veces; la marca dura un solo ofrecimiento | `partner_impl.c: partnerWillRefuseItem` (borra `refusedFavFood` al empezar) | `OriginalItemRefusal::refuses` | `hunger_tests`: «a partner that is not hungry refuses its favourite food 20 % of the times» | Igual |
| Un objeto con chequeo de disciplina que pasa la tirada sigue al chequeo de la favorita | `partner_impl.c: partnerWillRefuseItem` | `OriginalItemRefusal::refuses` | `hunger_tests`: «an item past the discipline roll is still refused as an unwanted favourite» | Igual |
| Fila de la comida favorita en la ficha | No existe | `screens::setFavoriteFood`, `#status-food-line` | `partner_status_view_tests`, `ui_tests`: «the status page names the partner's favourite food…»; ruta `route-favorite-food.yaml` (en las dos pieles: la fila, el texto cabe, sigue la evolución y se oculta con la opción apagada) | Mejora (opción) |
| Favorita marcada en la bolsa y la tienda | No existe | `BagSlotView::favorite`, `ShopScreen::settings`, `bag_slot.lua`, `shop_menu/logic.lua` | `bag_view_tests`, `ui_tests`: «the bag marks the partner's favourite food…»; ruta `route-favorite-food.yaml` | Mejora (opción) |

## Rótulo de la felicidad

Un fallo del original que dwe corrige siempre: la ficha de la piel original saca el rótulo de la felicidad de una zona
equivocada de su textura, así que sale cortado. dwe lo dibuja desde donde está la palabra.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Rótulo de la felicidad en la ficha del compañero (piel original) | La vista de estado dibuja el rótulo con columnas que no son las de la palabra (sale cortado, igual en el original) | La clase `fixed` de `#status-happiness-name` usa el sprite `status-happiness-name-fixed` (columnas 214–254, filas 60–67, medido en la textura) y acaba donde empieza la barra | Ruta `route-happiness-label.yaml` (con `--lang en --ui-skin original`, donde la ficha usa el rótulo de la textura) | Corregido |

## Herramientas de desarrollo

El menú de desarrollo (`ui/dev_menu`, `DevMenuScreen`) está oculto: solo Ctrl+Shift+F9 pulsadas juntas lo abren
(`DeveloperMenuChord`; Ctrl+Shift+F10 abriría también las opciones, porque F10 es `settings`), sobre una
partida o sobre el menú principal de la portada (`TitleMenu::onTop`: no sobre su lista de ranuras, sus preguntas, sus
opciones ni las pantallas en línea, ni en «Pulsa Start»). Cancelar (Ctrl) lo cierra, así que la combinación sobre el menú abierto lo cierra y F9 no
lo vuelve a abrir hasta soltar Ctrl. Ningún menú del jugador lo nombra, enlaza ni sugiere, y no depende de las herramientas de
desarrollo. Su primera entrada, «Ajustes de desarrollo», guarda los interruptores de desarrollo, que salieron de todos
los menús del jugador (pausa, opciones, opciones de la portada, partida nueva y configuración del aleatorizador):

- `dev_tools` («Herramientas de desarrollo»): la consola (F1 o `) y la capa del mapa (F3). Apagado, esas teclas no
  hacen nada y una consola abierta se cierra. Su valor por defecto depende de la compilación (`dev_tools.hpp`): apagado
  en los paquetes (`DWE_PACKAGE`) y encendido en las compilaciones de desarrollo; `--tuning` las enciende siempre.
- `free_exploration` («Atajos de exploración (dev)», [exploración libre](../../architecture/script-warps.md#exploración-libre));
  `--explore` la enciende para una sesión.

Un archivo de ajustes que tenía alguno encendido desde la antigua página de opciones lo apaga una vez
(`migrateDevOptions`, la clave `dev_options_moved`); encendido otra vez desde este menú, se queda. Sobre la portada el
menú solo ofrece esa página y las opciones a las que lleva (`dev_menu.game` falso). Sobre una partida es un menú modal que además escribe líneas de
consola: dar objetos (de 1, 10 o 99), fijar el dinero, la velocidad del reloj, las estadísticas, los cuidados
(felicidad, disciplina, cansancio, errores, dormir, baño), hacer evolucionar, aprender todas las técnicas, viajar a un
mapa ya visitado y guardar (con el `quick_save` del menú de pausa). Las listas (objetos, especies, mapas) salen de las tablas del jugador con sus claves de nombre
(`dev_menu.<lista>.count`, `.N.id`, `.N.name`, `.N.form`, `.N.number`). La de evolucionar es la de todas las especies con modelo
(`EvolutionCatalog::cheatTargets`, `StatReferences::cheatTargets`), en el orden de la tabla: las formas de compañero,
las especiales (virus, de objeto o evento, las Mega que añada un conjunto de reglas) y también los enemigos, los jefes y
los personajes, aunque ninguna evolución del juego los alcance. Con los datos del original son 178 (todas salvo las dos
sin modelo). Muchas comparten nombre: la forma de compañero muestra el nombre solo, y cada otra copia dice qué es, "(NPC)" la copia de un personaje del mapa, cuyo modelo camina, o "(escena)" la copia de una escena de la historia, cuyo contrato no tiene `anim_02` (`devMenuSpecies`); las copias de un mismo tipo van numeradas, como las dos copias de mapa de MetalGreymon ("NPC 1", "NPC 2"). Una especie sin modelo queda fuera aunque tenga fila de evolución propia, y `evolve` la rechaza:
WereGarurumon, una forma recortada del disco, conserva su fila pero no tiene huesos, ni modelo, y su lista de ataques es
de relleno (16 veces Torre de fuego: ni final ni nada que aprender); evolucionar a ella dejaba el estado diciendo
WereGarurumon mientras el campo seguía dibujando la forma anterior (ninguna evolución llega ya a una forma así, y una ya
guardada se dibuja como la forma de la que viene: [especies sin modelo](../game/extra-evolutions.md#especies-sin-modelo)). El menú y `evolve` usan `evolveByCheat`, que solo se alcanza desde las herramientas de desarrollo; las
evoluciones de la partida no cambian. Lo que le falta a una especie sin fila se toma de un sustituto
(`assets::standInRow`): la primera especie con fila del mismo nombre (la copia de enemigo de una forma de compañero),
luego del mismo nivel y tipo, luego del mismo nivel y si no la de un Novato. Así salen:

- Las estadísticas de referencia de la evolución (`StatReferences::cheatReference`): las del sustituto, cargando la
  especie pedida.
- Los ataques: los de su fila de la tabla de especies. Las copias de enemigo no tienen ninguno en la tabla (pelean con
  los de su mapa): esas aprenden, equipan y pelean con la lista del sustituto (`assets::listsMoves`,
  `BattleSpeciesRows::rowOf`), sin cambiar la tabla que leen los enemigos. Una forma cuya primera especialidad no
  enseña ninguno de sus ataques (la evolución no le daría ninguna técnica) aprende y equipa el primero de su lista
  (`Evolution::evolveByCheat`).
- Los cuidados (`game/partner`, `SpeciesTable::addBorrowed`: hambre, sueño, baño, peso, comida favorita) y la colocación
  del retrato del estado (`PlaySession::raiseTable`): los de la fila de cuidados del sustituto.
- Las animaciones: el modelo del compañero ya no se rechaza si le faltan clips (`MissingClips::StandIn`,
  `partner_clip_fallbacks.hpp`). Un clip de `models/partner.yaml` que el modelo no tiene se sustituye por el de andar
  (los de moverse) o por el de reposo (los demás), y un clip de escena que falta (comer, dormir, la evolución) toca el
  de reposo y cuenta como terminado. En combate, un clip que falta deja el que estaba sonando. Antes de eso, una
  especie con receta en `animations/partner_clips.yaml` (los modelos de personaje) recibe todos sus clips de compañero
  y de combate ([clips de compañero](../engine/animation.md#clips-de-compañero)), así que no le falta ninguno.

`Game` solo ejecuta una línea `dev_menu_run` mientras el menú está abierto sobre una partida y la orden es de las que ofrece el menú (`devMenuLineAllowed`). Para ello la consola ganó:

- `warp("<mapa> [salida]")`: cambia de mapa como un guion (`startScriptedMapChange`), con la salida 0 si no se da.
- `partner_set("happiness <n>")` y `partner_set("tiredness <n>")`, de 0 a 100.
- `partner_set("lives <n>")` y `partner_set("lifetime <horas>")`, para llegar a las escenas de muerte: la última
  vida perdida en una batalla y la muerte de vejez.
- `learn_all("")` (la entrada Técnicas del menú, que luego dice que está hecho): el compañero aprende todas las técnicas
  que puede aprender su especie actual (`BattleMoveBook::learnAllMoves`, `session::learnableMoves`): los ataques de la
  lista de su especie que el catálogo marca como aprendibles (por debajo de 0x3A, como los enseñan `battleMoveLearning`
  y `TRN_tryLearnMove`), así que nunca su final ni una técnica que anima otra especie. Cada una se aprende como la
  enseña `learnMove` (`dynamite_kick` trae su pareja), en la misma lista de aprendidas, así que salen en la lista de
  técnicas, se pueden equipar, se guardan y siguen tras las evoluciones como cualquier aprendida. Repetirlo no enseña
  nada nuevo; no hay forma de deshacerlo. Con los datos del original Agumon acaba con 7 aprendidas y Gabumon con 8.

Pruebas: `dev_tools_tests.cpp` (qué líneas acepta el menú y cómo publica sus listas), `tables_tests.cpp` y
`EvolutionWaysTests.cpp` (la lista de evolucionar tiene todas las especies con modelo y cada una evoluciona),
`game_table_tests.cpp` (el orden de los sustitutos), `species_tests.cpp` (los cuidados prestados),
`PartnerClipFallbacksTests.cpp` (los clips sustitutos), `BattleAdapterPartnerTests.cpp` (los ataques prestados),
`BattleAdapterSaveTests.cpp` (`learn_all`: el conjunto aprendible, una vez, equipado y guardado),
`BattleAdapterDiscTests.cpp` (los dos compañeros iniciales con el contenido extraído), `dev_menu_tests.cpp` (la entrada Técnicas en todos los aspectos e idiomas), `partner_set_command_tests.cpp`
y la ruta `route-dev-menu.yaml` (F2 y F9 solas no abren nada, la combinación sí; dinero, un objeto, las herramientas
apagadas desde la página de ajustes, y la combinación sigue abriendo el menú). `route-dev-menu-title.yaml` y
`TitleMenuTests.cpp` cubren la portada. `dev_tools_tests.cpp` comprueba además
que solo las tres teclas juntas lo abren, y `UserSettingsTests.cpp` la migración de una sola vez.

### Más opciones

La página de opciones enseña lo que un jugador puede querer elegir. Estas 26 opciones están puestas para todos (el
estilo chibi, en «Externos»), así que la página no las enseña y se cambian desde este menú: Mapa de la isla, Menú de
cuidados, Burbujas de cuidado, Esprintar, Filtro de la bolsa en combate, PV y PM en el menú, Burbuja de la granja,
Cambios en lote, Nombres largos, Nombre del compañero opcional, Mantener cancelar para no evolucionar, Hablar desde
más lejos, Angemon en la planta baja, Whamon en el agua, Personajes en 3D, Imágenes a pantalla ancha, Estilo chibi,
Música continua, Reverberación, Aviso de guardado, Varias necesidades, Barra de reclutamiento, Espacio tras los
nombres, Extras de la tienda, Recordar el sitio de la tabla, Iconos animados.

Son los descriptores con `developer = true` de `ui/api/option_list/`; `options.list()` no las da y
`options.list("developer")` sí, así que cualquier interfaz enseña las mismas. «Más opciones», en la página de ajustes
de desarrollo, las muestra de ocho en ocho con su valor: confirmar cambia una, izquierda y derecha pasan la página, y
la última fila, «Restablecer valores», las devuelve todas. No cambia cómo se guardan: la misma clave en los ajustes
del usuario, lo que se eligió antes de moverlas sigue valiendo, y «Restablecer valores» de la página de opciones
también restablece las que eran de la pestaña que se ve.

## Barras de reclutamiento

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no enseña cuánto le falta al jugador):
mientras un trabajo o una partida decide si alguien se une a la ciudad, una barra enseña cuánto falta. Una sola opción
las enciende o apaga todas: el ajuste `shop_job_bar` (conserva la clave con la que entró; fila «Barra de
reclutamiento» de [más opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario), que
llega como ajuste de la UI desde `PlaySession` (`RecruitBarSetting`, `recruit_bar.hpp`).

- **La tienda del cañón**: mientras dura el trabajo (gcan11, guion 49 y los clientes de los guiones 199 a 202), una barra
  arriba en el centro enseña lo ganado frente a la cuenta con la que `species_ai` se une a la ciudad, con una marca donde
  empieza la paga mejor, y los clientes atendidos («Clientes 7/20»).
- **El juego de las piedras**: durante la partida contra el primer rival (frzl17), dos líneas abajo, bajo la caja de
  diálogo y sin tapar el HUD del original: los puntos de cada uno («Tú 3 - 1 `species_l`»), las tiradas que les quedan,
  cómo va («Vas ganando: `species_l` se une a la ciudad», «Vas perdiendo por N», «Empate») y «Puntuación perfecta:
  medalla» mientras se pueda alcanzar.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Barra del trabajo en la tienda | No existe: el final (sección 0x52) paga por la variable 243, el byte alto de la cuenta que deja la rutina 56: hasta 6, 500 bits; de 7 a 11, 1500; desde 12, se une (2000 bits y el disparador 247) | `ShopJobBar` (`packages/features/shop_job/src/ShopJobBar.hpp`) lee la regla `story_scenes.shop_job` (mapa, variable 123 de clientes, 20 clientes, `better_pay_from: 7`, `joins_from: 12`) y la cuenta (`StoryAdapter::shopTally`); la barra va de 0 a 3072 (12 × 256, `ShopJobRules::tallyFrom`) con la marca en 1792 (7 × 256). Sale desde el primer cliente (la variable 123 sube en el mapa de la tienda) hasta que el jugador sale del mapa (el salto del final); una cuenta de un trabajo anterior no la enseña hasta el primer cliente del siguiente. Publica `shop_job.*` y sube `shop_job.revision`; el HUD (`ui/hud/view.lua`, `#shop-job`) dibuja el relleno, la marca y los textos (los clientes, que no pasan de 20 aunque algún cliente cuente dos al irse, y la próxima marca a la derecha), con las clases `better` y `joins` al pasar cada marca, en las dos pieles | `ShopJobBarTests.cpp` («the shop job's bar shows from the first customer…», «a count left over…», «…hidden with the option off…»); `the game pack's shop job joins from a tally of 3072…` (`StoryRoutinePropsTests.cpp`); captura a media partida en las dos pieles | Mejora (opción) |
| Trabajo en la tienda mejorado: mostrador, reglas y barra | El original elige el precio en menús («Subir» tira el recargo al azar) y la barra no existe | `ShopHaggleScreen` (`shop/shops/ShopHaggleScreen.hpp`) toma la pantalla `ShopHaggle` de la rutina 259: publica `shop_haggle.*` (`shopHaggleSettings`: cliente, objeto, las 9 filas con lo que suman, la probabilidad y la cara probable, las ofertas y la cuenta), enseña `ui/shop_haggle` y con `shop_haggle_offer`, `shop_haggle_talk` o `shop_haggle_dismiss` juega el turno (`ShopJobCounter::play`), quita la pantalla y la historia sigue. `ShopJobRulesPanel` (`packages/features/shop_job/src/ShopJobRulesPanel.hpp`) enseña `ui/shop_job_rules` con `shop_job_rules` (el **?** de la barra o el botón de menú del mostrador) y solo en el primer cliente de cada trabajo; `shop_job_rules_close` lo cierra. Con el modo mejorado la barra va de 0 a la puntuación perfecta de la fila (`shop_job.top`) con la marca del premio y su icono (`shop_job.bonus`), y `shop_job.tier` da la clase del relleno (`tier-lowest`…`tier-bonus`); en el original va de 0 a la meta. Opción `shop_job_mode` (pestaña Juego) | `ShopJobBarTests.cpp` («the improved job's bar runs to the line's perfect score…», «the original job's bar keeps its goal…»), `ShopHaggleScreenTests.cpp`, `FieldHudTests.cpp` («the improved shop job's bar runs to the perfect score with the bonus mark») | Mejora (opción) |
| Barra de la partida de las piedras | No existe: el guion 206 (sección 0x0a, al volver a frzl15) lee el resultado que deja `KAR_finishMatch` en la variable 121: 0 pierde o empata (sin unión), 1 gana, 2 gana con 10 puntos o más (además la medalla, disparador 372); con 1 o 2 `species_l` se une a la ciudad (disparador 257, prosperidad +1). Solo el primer rival se une | `curlingRecruitOf` (`curling_recruit_bar.hpp`) lee la partida (`Match::teams`: puntos y tiradas hechas); la puntuación perfecta sigue al alcance mientras las piedras del jugador que siguen en juego (en el soporte, en la mano o en el hielo) puedan sumar los 10 en el anillo que más vale (2), es decir, mientras ninguna haya salido. `CurlingScreen::showRecruitBar` publica `curling_recruit.*` y sube `curling_recruit.revision`; el documento `curling_hud` (`#recruit`) la dibuja en y 222 a 240 del original, en las dos pieles (la original con su caja). Sale solo en la partida del primer rival y se quita al acabar | `curling_recruit_bar_tests.cpp` («…shows only during a match, and not with the option off», «…follows the score and the throws left», «the perfect score shows while…»); capturas a media partida en las dos pieles | Mejora (opción) |

## Burbuja con varias necesidades

Mejora opcional, encendida por defecto (no cambia ninguna regla): el ajuste `need_bubble_stack` (fila «Varias
necesidades» de [más opciones](#mas-opciones) del menú de desarrollo; guardado en los ajustes del usuario) llega como
ajuste de la UI desde `PlaySession` (`NeedBubbleStackSetting`) y el HUD junta hasta cinco necesidades en un globo, la
que antes hace daño primero (`hud.need.<i>.urgency`, de `game::partner::needDeadlinesOf`;
[ui.md](../../architecture/ui.md#estado-del-campo)).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Burbuja con dos o más necesidades | `partner_impl.c: handleConditionBubble`: una cada vez, por prioridad (sueño, cansancio, hambre, baño, herida, enfermedad); a los 50 frames cambia a la más alta de las demás, así que se turnan las dos más urgentes y una tercera no sale | Hasta cinco en una fila de un globo ensanchado con las piezas del original (54, 76, 98 o 120 píxeles, 6 entre necesidades) con su pico sobre el compañero (el aspecto pixel dibuja su píldora con un pico propio), ordenadas por el tiempo que falta para que cada una haga un daño duradero (baño, hambre, sueño, herida, enfermedad; el cansancio, sin plazo, detrás; empates por la prioridad del original), la más urgente a la izquierda, y metido en la ventana cerca de un borde; con una sola, la del original; apagada, la del original entera | `need_deadlines_tests.cpp`; `field_hud_view_tests.cpp`; `ui_tests`: «the need bubble shows several needs side by side ...»; `hud_fit_tests`; `UserSettingsTests`; `OptionsTabsTests`; capturas con 1, 3 y 5 necesidades al 100 % y al 130 % | Mejora (opción) |
| Estilo del globo | Un solo globo dibujado con el arte de cada aspecto | Opción `need_bubble_style` (pestaña Interfaz, `NeedBubbleStyleSetting`, guardada en los ajustes del usuario): `classic` deja el globo de arriba; `tidy_pill`, `balloon_chips` (por defecto) y `thought_cloud` dibujan un mismo aspecto compartido en todos los aspectos (`ui/hud/need_bubble.rcss`, `#field-need-bubble`), con la necesidad más urgente primero y más grande; cada necesidad se mueve como en el globo clásico, con sus dibujos en los fotogramas del original (`bubble.c: renderConditionBubble`), y un aviso de un solo dibujo se balancea (hasta el informe de un probador del 2026-12-23 eran dibujos quietos); el modo clásico fija `classic` ([ui.md](../../architecture/ui.md#estado-del-campo)) | `NeedBubbleOptionsTests.cpp`; `NeedBubbleTests.cpp` («every need keeps moving in the shared bubble styles, in every skin»); `UserSettingsTests`; `mode_options_tests`; `OptionsTabsTests`; capturas de cada estilo en los cuatro aspectos con 1, 2 y 4 necesidades | Mejora (opción) |
| Frames de la burbuja: crece en 10, cada necesidad anima por el contador de la burbuja (las tres «Z» del sueño, la gota que cae del cansancio, los cuadros de la comida, el baño, la herida y la enfermedad), estalla en el 51 y no se ve hasta el 60 | `bubble.c: tickConditionBubble`, `renderConditionBubble` (`CONDITION_ICON_SLEEPY`, `CONDITION_TIRED_FRAME_U`/`_MY`, `CONDITION_HUNGRY_FRAMES`); `partner_impl.c: handleConditionBubble` (`CONDITION_BUBBLE_TIMER`). Medido en DuckStation: 180 vblanks por burbuja, 150 al cambiar de necesidad; «Z» en los frames 12, 17, 23 y 28 | `ui/hud/presenter.lua` cuenta los frames y `view.lua` publica `frame-<n>`; el aspecto original lo dibuja (`style.rcss`, `skin.yaml`). Antes solo salía el primer cuadro de cada necesidad y la «Z» baja | `ui_tests`: «the need bubble plays the original's frames ...» | Igual (sin el vaivén de 12 unidades) |

## Medidores de necesidades

Una mejora opcional, activa por defecto (no cambia ninguna regla): el ajuste `need_meters` (fila "Medidores de
necesidades" de la pestaña Interfaz de las opciones, en el título y en partida; se guarda en los ajustes del usuario)
muestra el hambre, el baño y el cansancio como tres barras en el campo junto a las de felicidad y disciplina, todo el
tiempo mientras el campo corre. Se ocultan con el resto del estado del campo en una batalla, un menú, una escena o una
charla (`hud.shown`). Apagado, el campo muestra solo las dos barras del original.

Cada barra se llena a medida que se acerca su necesidad, así que una barra llena dice que el compañero está por pedirla
(o ya la pide, y entonces se pone roja: `hud.need.<i>.active`). Los valores son los del propio estado de cuidados
(`packages/game/partner`: `needGaugesOf`, `need_gauges.hpp`), publicados como `hud.gauge.<i>.{value,max,fill}`
([ui.md](../../architecture/ui.md#estado-del-campo)):

| Barra | Valor | Rango |
|---|---|---|
| Hambre | Minutos de juego desde la última hora de comer: el intervalo menos `HungerState::foodLevel` (minutos hasta la siguiente comida) | El hueco entre la hora de comer anterior y la siguiente de la especie (`hunger_times`), o los intervalos fijos del bebé y del de entrenamiento (`care.hunger`) |
| Baño | Pasos andados desde la última vez: el intervalo menos `ToiletState::poopLevel` (pasos que faltan) | El `poop_interval` de la especie, doblado tras ir al baño en una especie con la peculiaridad del original (`toiletDoublesPoopInterval`) |
| Cansancio | `MoodState::tiredness` | De 0 a 100 (`tirednessMax`); el compañero se cansa en 80 |

| Qué | Original | dwe | Test | Estado |
|---|---|---|---|---|
| Medidores de necesidades en el campo | No existe: una necesidad solo se ve como la burbuja sobre el compañero cuando ya toca (`partner_impl.c: handleConditionBubble`) | Barras de hambre, baño y cansancio con iconos pixel propios (comida, baño, gotas), doradas mientras la necesidad crece y rojas cuando ya toca; en el aspecto pixel, a la izquierda de las barras de felicidad y disciplina, entrando y saliendo con ellas. Los otros aspectos no las dibujan | `need_gauges_tests.cpp`; `field_hud_view_tests.cpp`; `hud_fit_tests.cpp`; `title_options_tests.cpp`; `OptionsToggleRowsTests.cpp` | Mejora (opción) |

## Minimapa redondo

Mejora opcional, encendida por defecto con los dos aspectos (no cambia ninguna regla; el original no tiene
minimapa): el ajuste `minimap` (`on` u `off`; el `auto` de ajustes antiguos se lee como `on`) se cambia en la fila
«Mostrar minimapa» («Show minimap» en inglés) de las opciones en partida, en la página «Minimapa» del menú de pausa y
en las opciones desde el título; se aplica al momento, sin recargar el mapa, y se guarda en los ajustes del usuario
(`MinimapChanger`, `apps/game/src/minimap_setting.hpp`). Cómo se dibuja: [ui.md](../../architecture/ui.md#minimapa).

`PlaySession` publica `hud.minimap_allowed` (`minimapAllowed`): el minimapa solo sale mientras corre el tiempo del
campo (sin menú, escena, charla, fundido ni cambio de mapa, como el reloj y las barras del original:
`clock.c: renderGameClock`) y nunca en un combate, un entrenamiento, la pesca, las piedras, las pantallas del torneo,
una evolución, una muerte o el final. Va arriba a la derecha, lejos del reloj, las barras del compañero y la pista
del menú, y se esconde bajo cualquier ventana (más arriba, «Minimapa bajo las ventanas»).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Minimapa redondo en el HUD | No existe | Disco del mapa alrededor del jugador, con el norte (−Z) arriba, el nombre del mapa encima y el día y la hora debajo; el jugador en el centro con su orientación, el compañero donde está (en el borde si queda fuera); con los dos aspectos y la misma disposición: el moderno con aro brillante y pastillas; el original con el nombre y la hora en sus ventanas (borde cian con esquinas, fondo negro y su letra), el aro de cuatro franjas de sus bordes y la N y el jugador en su amarillo; un nombre largo se parte en líneas centradas. Se ve con `on` y fuera de combates, escenas y minijuegos | `minimap_setting_tests.cpp` («the minimap shows only while the field runs…», «the options page's minimap row hides the HUD's minimap at once and saves the choice», modos y guardado); `OptionsToggleRowsTests.cpp` («the options page shows and hides the minimap with either look»); `HudMinimapTests.cpp` («the HUD shows the minimap unless it is off…», «…round the player, north-up»); `minimap_tests.cpp` y `minimap_disc_tests.cpp` (cálculo del disco y del aro); ruta `route-minimap-clear.yaml` | Mejora (opción) |

## Enemigos en el minimapa

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no tiene minimapa): el ajuste
`minimap_enemies` (`true` o `false`) se cambia en la fila «Enemigos en el minimapa» («Enemies on minimap» en inglés)
de las opciones en partida, justo debajo de «Mostrar minimapa»; se aplica al momento y se guarda en los ajustes del
usuario (clave `minimap_enemies`). Apagado, el minimapa queda como antes: solo el jugador y el compañero.

Qué es un enemigo: el original no marca a ningún personaje del mapa como salvaje. Un personaje pelea porque su
sección del guion del mapa (la que tiene su id de guion y corre al tocarlo o hablarle) llega a la orden de empezar un
combate, que pelea con quien se habló. `fightingSections` (`apps/game/src/minimap_enemies.hpp`) recorre el listado
del guion activo (`script/dg/<n>`, el que da `StoryRunner::map().script()`) desde el principio de cada sección siguiendo
saltos, condiciones, elecciones, `switch` y llamadas, y la sección pelea si llega a `start_battle`. El modo de
seguimiento no sirve: muchos salvajes solo se giran hacia el jugador y algunos que persiguen solo hablan (en todos los
mapas: modo 2, 102 que pelean y 73 que no; modo 12, 352 y 89). `MinimapEnemyFinder` lee el listado una vez por guion.
`PlaySession::minimapEnemyMarkers` pone un punto por cada personaje del mapa que está en el campo
(`NpcSet::positionOf`) y cuya sección pelea, una vez por id de guion; en cada frame lee dónde está, así que el punto
sigue al personaje y desaparece cuando se descarga, se va del mapa o cae en combate (el combate lo quita del campo).

Decisiones: un jefe de la historia o un reclutable cuya sección puede empezar un combate también lleva punto (el
punto dice que tocarlo o hablarle puede acabar en pelea); los amigos, el compañero y los personajes que solo hablan,
no. Un enemigo fuera de la vista del disco no se pinta (no se clava en el borde como el compañero). Sin guion del mapa
(la historia no corre) no se marca nada. Un salto a otro guion (`jump_to_file`) no se sigue. Cómo se dibuja:
[ui.md](../../architecture/ui.md#minimapa).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Enemigos en el minimapa | No existe | Un punto rojo anaranjado con borde oscuro por cada personaje del mapa que puede pelear, donde está, bajo la flecha del jugador; con los dos aspectos. Medido en dwe: en el segundo mapa de la niebla salen los tres salvajes y se mueven con ellos, uno sale de la vista; en el túnel (dos que persiguen pero solo hablan) y en el pueblo, ninguno. Apagado, ninguno | `minimap_enemies_tests.cpp` (secciones que pelean, amigos fuera, posiciones vivas, apagado, lector del listado); `HudMinimapTests.cpp` («the minimap marks the enemies in view round the player, under the player's arrow»); `minimap_tests.cpp` (el punto); `OptionsToggleRowsTests.cpp` («the options page turns the enemies on the minimap on and off…»); `UserSettingsTests`; ruta `route-minimap-enemies.yaml` | Mejora (opción) |

## Aviso de peligro

Una mejora opcional, activa por defecto (no cambia ninguna regla): el ajuste `danger_alert` (fila "Aviso de peligro"
de la pestaña Interfaz de las opciones, en el título y en partida; se guarda en los ajustes del usuario) hace flotar un
pequeño diablo morado sobre cada monstruo salvaje del campo que aplastaría al compañero. Apagado, no se ve ninguno.

La regla (`crushes`, `apps/game/src/danger_alert.hpp`): los PV del salvaje × (ataque + defensa) son al menos 2,5 veces
los del compañero. Cada lado cuenta lo que usaría su batalla: el salvaje, su registro del mapa (`map/<id>/data.yaml`:
`hp`, `current_hp` cuando el registro guarda algo, `off`, `def`), como lo lee `game::battle::enemyFromMap`; el
compañero, sus PV actuales y su ataque y defensa, como los manda a la batalla `session::BattleFighters::visitorOf`. Las
marcas se calculan en cada frame, así que siguen los stats y los PV del compañero cuando cambian.

Qué es un monstruo salvaje: uno cuya sección del script del mapa puede llegar a `start_battle` sin las marcas de pelea
fija de la historia (el `story_scenes.yaml` del ruleset: `battle.fixed_fight_trigger`, puesto con `set_trigger`, y
`battle.predefined_variable`, nombrado con `set_pstat`) por el camino (`wildFightingSections`,
`apps/game/src/minimap_enemies.hpp`). La gente del pueblo que solo habla, los amigos reclutables y los jefes de la
historia no llevan marca. `PlaySession::publishDangerMarks` pone cada marca un poco por encima de la cabeza del monstruo
(la altura de su especie) y publica `hud.danger.<n>.{visible,x,y}` por hueco de NPC solo mientras el campo corre
([ui.md](../../architecture/ui.md#estado-del-campo)).

| Qué | Original | dwe | Test | Estado |
|---|---|---|---|---|
| Marca de peligro sobre salvajes fuertes | No existe | Un pequeño diablo morado, dibujo pixel propio, que flota suavemente sobre cada monstruo salvaje en pantalla que aplastaría al compañero; desaparece en batallas, menús y escenas | `danger_alert_tests.cpp` (exactamente 2,5 veces, compañero sin PV ni stats, PV de batalla, solo salvajes en pantalla, peleas de la historia fuera); `hud_fit_tests.cpp`; `title_options_tests.cpp`; `OptionsToggleRowsTests.cpp` | Mejora (opción) |

## Calidad de vida

Mejoras opcionales, activas por defecto, descritas en [la guía de calidad de vida](../../guides/quality-of-life.md).

| Qué | Original | dwe | Test | Estado |
|---|---|---|---|---|
| Menú de cuidados (`care_menu`) | No existe | C o la cruceta arriba listan lo que necesita el compañero ahora, lo más urgente primero; una fila abre la bolsa con los objetos que lo atienden, regaña o explica; un aviso se ve mientras algo es urgente | `CareMenuViewTests.cpp`; `CareMenuUiTests.cpp`; `title_options_tests.cpp`; `action_map_tests.cpp` | Mejora (opción) |
| Burbujas de cuidado (`care_bubbles`) | Solo las seis necesidades | PV y PM bajos (menos del 30%) con el icono de un objeto que cura, y un "!" mientras una regañina cuenta más, tras las necesidades | `CareMenuViewTests.cpp` (las alertas del HUD) | Mejora (opción) |
| Esprintar (`sprint`) | No existe | Alt izquierdo o el gatillo derecho mantenidos al correr: 1,4 veces la velocidad de carrera | `PlayerMotionTests.cpp`; `player_commands_tests.cpp` | Mejora (opción) |
| Filtro de la bolsa en combate (`battle_bag_filter`) | Toda la bolsa, lo inútil atenuado | Solo los objetos que el combate puede usar, juntos | `CareMenuUiTests.cpp` (combate, opción apagada) | Mejora (opción) |
| Burbuja de la granja (`farm_bubble`) | Solo hablando se sabe si la granja de carne tiene cosecha | Una burbuja quieta con carne sobre el granjero mientras espera una cosecha (un día desde la última carne, o antes de la primera charla); oculta mientras corre un script | `FarmBubbleTests.cpp`; `CareMenuUiTests.cpp` (HUD); `title_options_tests.cpp` | Mejora (opción) |
| PV y PM en el menú (`menu_vitals`) | El menú del campo no tiene PV ni PM | Los PV y PM del compañero (icono, actual/máximo, barra) en una caja bajo la del menú del campo | `CareMenuUiTests.cpp` (menú del campo); `title_options_tests.cpp` | Mejora (opción) |

## Objetos en el minimapa

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no tiene minimapa): el ajuste
`minimap_items` (`true` o `false`) se cambia en la fila «Objetos en el minimapa» («Items on minimap» en inglés) de la
pestaña Juego de las opciones en partida; se aplica al momento y se
guarda en los ajustes del usuario (clave `minimap_items`). Apagado, el minimapa queda sin ellos.

Qué es un objeto: uno de los que están tirados en el suelo del mapa y se recogen al pasar por encima (`item.c:
spawnItem`, que ponen los guiones del mapa, y `spawnDroppedItems`, lo que suelta un enemigo vencido o lo que tira el
jugador), la lista `FieldItems::ground()` del mapa en el que está. `PlaySession::minimapItemMarkers` pone una marca
por cada uno que el campo dibuja (`minimapItems`, `apps/game/src/minimap_items.hpp`: los que tienen icono del original,
como `FieldItemsScreen::show`), donde está; en cada frame se vuelve a leer, así que la marca se va al recogerlo y las
de un mapa nuevo salen cuando su guion los pone. Los cofres no llevan marca: son parte del decorado del mapa y se
ven en él. La marca es un rombo verde claro con borde oscuro (`generated:minimap_item`, `buildMinimapDiamond`), de otra
forma y otro color que el punto de los enemigos para que no se confundan, en una capa bajo la de los enemigos; uno
fuera de la vista del disco no se pinta. Cómo se dibuja: [ui.md](../../architecture/ui.md#minimapa).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Objetos en el minimapa | No existe | Un rombo verde claro con borde oscuro por cada objeto tirado en el suelo, donde está, bajo los puntos de los enemigos y la flecha del jugador; con los dos aspectos. Se va al recogerlo. Apagado, ninguno | `minimap_items_tests.cpp` (los dibujados, huecos vacíos fuera, apagado); `HudMinimapTests.cpp` («the minimap marks the items on the ground in view, under the enemies' dots»); `minimap_tests.cpp` (el rombo); `OptionsToggleRowsTests.cpp` («the options page turns the items on the minimap on and off…»); `UserSettingsTests` | Mejora (opción) |

## Mapa del mundo

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no tiene mapa): la tecla M (L1 en el
mando, la acción `world_map`) abre un mapa ilustrado a pantalla completa donde el jugador anda libre (sin menú, guion,
fundido ni ventana abierta, como el menú de pausa). M lo cierra; Esc o Ctrl (cancelar) dan un paso atrás cada vez y al
final lo cierran. Mientras está abierto el juego se para (`PlaySession::paused`). El ajuste `world_map` (fila «Mapa de
la isla» de [más opciones](#mas-opciones) del menú de desarrollo; guardado en los ajustes del usuario) apaga la tecla;
apagado, M sigue cerrando un mapa abierto. Enseña a dónde ir y por dónde; no mueve a nadie, salvo el «Ir con» que ya
tenía la partida cooperativa.

Lo que sabe el mapa, sus archivos y sus reglas están en [world_chart](../game/world_chart.md). La pantalla tiene dos
capas:

- **La escena** (`WorldMapScene`, `apps/game/src/world_map/`, la dibuja el motor debajo de la interfaz): el mar, el
  dibujo de la isla en niveles de losetas, de las que solo se cargan las visibles, la bruma sobre las zonas que nadie ha
  pisado, que esconde los caminos que entran en ella, los caminos con un trazo por tipo (sendero, túnel, ascensor o
  puerta, barco, ave), la ruta y los anillos del lugar elegido y de sus salidas directas.
- **El documento** (`world_map`, en el paquete de la interfaz): los nombres, las insignias de lo que tiene cada lugar, el
  marcador con el retrato del compañero, los de los amigos, la bandera del destino y los paneles. Cada piel le da su
  aspecto y dice a la escena sus colores y lo que miden sus nombres (`world_map.look`, `world_map.names`), así que los
  nombres no tapan un punto ni se pisan con ninguna fuente ni idioma.

Lo que ofrece:

- **Niveles**: mundo (solo con una expansión que añada otra tierra), isla y zona. La rueda, + y − o un pellizco acercan
  hacia el puntero; al soltar un arrastre el mapa conserva algo de velocidad.
- **Teclas**: las flechas pasan de lugar en lugar en esa dirección, F o Espacio elige, H vuelve al jugador, G marca el
  destino, V filtra, B busca, L enseña la leyenda y Tab pasa por los amigos
  ([controles](../../architecture/controls.md)).
- **Dónde está el jugador**: un marcador con el compañero; su placa «Estás aquí» se encoge a una etiqueta a los pocos
  segundos. La placa va al lado del marcador que tapa menos puntos, nunca debajo de un panel, y los nombres le dejan sitio.
- **Sin visitar**: bruma y «???»; un lugar al que lleva una salida de otro visitado enseña su punto sin su nombre.
- **Ficha**: de una zona (cuántos lugares van visitados, qué tienen) o de un lugar (qué tiene, a dónde lleva cada salida
  y por qué medio).
- **Destino**: la ruta por caminos visitados, paso a paso; sigue ahí al cerrar el mapa, hasta llegar o quitarlo. Si no
  hay camino conocido, el mapa lo dice.
- **Filtros y búsqueda**: por lo que tiene un lugar (baño, tienda, guardar...), solo lo visitado, y por nombre; lo que
  no se ha visitado no sale en ninguno.
- **Cooperativo**: cada amigo en el mapa donde está, con el retrato de su compañero.
- **Teléfono**: botones del tamaño de un dedo, uno arriba a la derecha para cerrar el mapa, y sin los controles
  táctiles encima ([controles](../../architecture/controls.md)). En vertical, el mapa se abre en la isla alrededor del
  jugador, y la ficha, los filtros y la leyenda se turnan abajo. El botón atrás de Android vuelve un paso cada vez, como
  Esc.

**Visitado** sale de la sección de partida `map_visits` (`session::MapVisits`), los mapas que ha pisado el jugador. Una
partida anterior sin la sección carga sin visitas: solo se conoce donde está.

La isla pintada de antes (`ui::paintWorldMap` desde `ui/world_map/layout.yaml`) se sigue publicando con sus zonas, su
marcador y sus salidas (`world_map.image`, `region.<n>`, `exit.<n>`), para las interfaces que la dibujan. Se pinta
en un hilo propio (`WorldMapPainting`), así que la imagen llega unos fotogramas después de abrir.

**Ningún fotograma espera al mapa.** Desde el primer fotograma de la partida, con el mapa cerrado,
`WorldMapStage::update` lo prepara: los mapas de los packs se leen y el pipeline se construye en hilos propios, y
`WorldMapArt` lee y descodifica en otro las imágenes con las que se abre y sube una a la tarjeta gráfica por fotograma.
Se quedan en memoria; los detalles que se ven de cerca se piden igual y se sueltan cuando dejan de dibujarse o se cierra
el mapa. La niebla se calcula en un hilo al abrirlo; hasta que está lista, uno o dos fotogramas, solo se dibuja el mar,
para que no se vea ningún lugar oculto.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Mapa del mundo (M) | No existe | `WorldMapStage` lleva un mapa abierto: `WorldMapTour` (herramientas, ficha, filtros, búsqueda), `WorldMapPointer` (ratón y táctil), `WorldMapShow` (publica `world_map.*` y dibuja la escena). `WorldMapScreen` (`world_map_screen.hpp`) lo abre y lo cierra y publica la isla pintada | `apps/game/tests/world_map/` (herramientas, ficha, marcas, de abrir a cerrar), `world_map_tests.cpp` (teclas, isla pintada), las pruebas de `world_chart`, `navigation_tests.cpp` (las teclas del mapa), `map_visits_tests.cpp` (partida nueva y antigua), `OptionsTabsTests` | Mejora (opción) |

## Escenarios en alta definición

Mejora opcional, encendida por defecto (no cambia ninguna regla): el motor dibuja el fondo prerenderizado del campo y
sus capas de profundidad con un filtro propio que sigue los bordes, a la resolución de la ventana, en vez de ampliar
cada píxel del original. El ajuste `hd_scenery` (fila «Escenarios en alta definición», «HD scenery» en inglés, de las
opciones, en partida o desde el título; guardado en los ajustes del
usuario) se aplica al momento; apagado, se ven los píxeles del original exactos. El porqué y cómo funciona están en
[Alta definición en el motor](../../architecture/high-definition.md#alta-definición-en-el-motor).

- **Dónde**: `hd_scenery_setting.hpp` (`startHdScenery`, `HdSceneryChanger`) lee y guarda el ajuste; `PlaySession` lo
  pasa a la escena al empezar y `Game` al cambiarlo (`FieldGraphics::setHdScenery` → `render::MapHdScenery::setEnabled`).
  La consola y las rutas lo cambian con `hd_scenery("on")` / `hd_scenery("off")`. Cada frame, `Game` pone el pase del
  fondo de la escena (`FieldDrawers::hdSceneryScene`, nada con el escenario oculto) en `FrameDesc::textureScenes`.
- **Colisiones**: la opción solo cambia cómo se muestrea el mapa en la GPU; el campo (`packages/game/field`) no la ve.
- **Opciones**: es una entrada de `ui/common/game_options.lua` en la pestaña «Gráficos» (`tab = "graphics"`) de las
  [opciones en partida](#opciones-en-partida).
- **Nitidez**: tres ajustes más, también en lo mejor por defecto, deciden cuánta definición tiene la imagen
  (`core/display/GraphicsOptions.hpp`; el porqué en [Nitidez](../../architecture/high-definition.md#nitidez)):
  `scenery_quality` (`upscaled`, el fondo ampliado una vez por mapa con el escalador del motor y guardado en la caché
  de `<datos del usuario>/cache/upscale`; `smooth`, el filtro de siempre), `antialiasing` (`true`: la escena con 4
  muestras por píxel, contornos de los modelos sin dientes) y `texture_filter` (`upscaled`, las texturas de los
  modelos ampliadas al cargar y filtradas con mipmaps; `smooth`, solo filtradas; `nearest`, los texels del original).
  Se guardan en los ajustes del usuario, `--graphics scenery=smooth|upscaled,aa=on|off,textures=nearest|smooth|upscaled`
  los cambia para una partida y la consola y las rutas con `scenery_quality("smooth")`, `antialiasing("off")`,
  `texture_filter("nearest")`, `render_scale("75")` y `graphics_preset("quality")`. La pestaña «Gráficos» tiene sus filas, tras «Escenarios en alta definición»:
  «Calidad de escenarios» (Ampliada / Suave, siempre «Mejora»), «Suavizado de bordes» (Sí / No) y «Texturas de
  modelos» (Ampliadas / Suaves / Píxeles, «Como el original» en Píxeles). `texture_filter` vale para todos los modelos:
  el campo y el combate (los luchadores y los modelos de las técnicas son del `ModelRenderer` del campo) y las figuras
  en 3D de los menús (el compañero y el jugador de la ficha, la figura del guardado, la medalla y la entrevista de la
  partida nueva), que comparten además la caché del escalador, y también las películas (con «Ampliadas», el
  escalado de películas de abajo).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Escenarios en alta definición | No existe: el fondo y las capas se ven a su resolución, ampliados píxel a píxel | `map.slang` (`sampleSmooth`, modos `SamplingSmooth` y `SamplingCutout`) filtra los colores con la paleta de la hora; `MapResolvedColors::resolve` pasa el fondo a colores cuando cambia la paleta; `render::MapCutouts` encuentra las capas que son recortes del fondo para que tomen su color del fondo filtrado, sin costuras | `hd_scenery_tests.cpp` («HD scenery is on unless the player turned it off…», «HD scenery changes no collision, trigger, map change or camera of a walk»); `map_cutouts_tests.cpp` de `packages/engine/render`; capturas antes y después a 1280 × 720 y 1920 × 1080 en `twna01`, `trop01`, `leom01` y `frzl01`, de día y de noche | Mejora (opción) |
| Escenarios ampliados (`scenery_quality`) | No existe | `render::upscaleScenery` dobla el fondo en cada variante de paleta (interpolación dirigida por bordes propia, tramado fundido, enfoque adaptativo suave) en un hilo, con caché en disco (`render::UpscaleCache`); `map.slang` (`SamplingUpscaledPrefilter`) lo remuestrea a la ventana con Catmull-Rom sujeto, mezcla las variantes con los pesos del fundido y toma la clase de cada píxel del texel original más cercano | `scenery_upscale_tests.cpp` de `packages/engine/render` (bordes, diagonales sin escalones, degradados, fundidos, clases, tramado, caché); `GraphicsOptionsTests.cpp` («the sharpness options start on their best…»); capturas del mismo frame original / HD de antes / nuevo en siete mapas | Mejora (opción) |
| Suavizado de bordes (`antialiasing`) | No existe | `Renderer::setMultisampling`: el pase de escena con 4 muestras (`GraphicsPipeline` con variante multimuestreada), resuelto en la ventana o en la textura del paso de luz | `pipeline_test.cpp` de `packages/engine/rhi`; capturas | Mejora (opción) |
| Texturas de modelos (`texture_filter`) | Texels cuadrados | `ModelRenderer::setTextureFilter`: filtrado con mipmaps y anisotropía (`FlagSmooth` en `skinned_model.slang`), sobre las texturas dobladas por `upscaleRgba` (alfa interpolado, sin borde oscuro) | `scenery_upscale_tests.cpp` («a model texture's cut-out edge takes no dark fringe…»); `pipeline_test.cpp` (niveles de mip); capturas | Mejora (opción) |
| Películas restauradas | El MDEC decodifica con su IDCT entera de 8 bits y repite el croma de cada cuadro de 2 × 2: bloques en los degradados, halos en los bordes, bandas en lo oscuro | `dwx` decodifica con la IDCT exacta en dieciseisavos de nivel (`decodePreciseFrame`), quita bloques y halos con los filtros de MPEG-4 según la escala del frame (`deblock`, `dering`) y escribe 10 bits; `dwx cook` cocina AV1 de 10 bits; `video::toRgba` interpola el croma y usa la BT.601 exacta ([vídeo](../../formats/video.md#restauración)) | `mdec_tests.cpp` y `restore_tests.cpp` de `packages/formats`; `MovieCookTests.cpp` de `apps/dwx` («a 10-bit movie cooks…», «pictures convert to RGB with full-range BT.601…»); capturas `video-before-*` / `video-after-*` de OP1 | Mejora |
| Películas ampliadas (`texture_filter`) | La imagen de 320 × 176 ampliada | Con «Ampliadas», `MovieDrawer` amplía la imagen a los píxeles de la ventana con un escalado adaptativo a los bordes (`movie_upscale.slang`) y la enfoca en el pase posterior con un enfoque adaptativo al contraste (`movie_sharpen.slang`); con «Suaves» o «Píxeles», estirada con filtro lineal como siempre ([películas](../../architecture/movies.md#escalado)) | capturas `video-compare-*` (recortes 1:1 del mismo frame antes y después) | Mejora (opción) |

## Personajes en 3D

Mejora opcional, encendida por defecto (no cambia ninguna regla): algunos mapas dibujan personajes como dibujos
prerenderizados de sus capas de profundidad, no como modelos. Con el ajuste `model_characters` (fila «Personajes en
3D» de [más opciones](#mas-opciones) del menú de desarrollo; guardado en los ajustes del usuario) el campo deja fuera
esos dibujos y pone en su sitio el modelo de la especie con su animación de reposo; apagado, se ven los dibujos del
original. La consola y las rutas lo cambian para la partida con `model_characters("on")` / `model_characters("off")`.

- **Qué hace el original**: son objetos del mapa (`overworld.c`: `loadMapObjects`, `calcMapObjectOrder`,
  `renderMapOverlays`, `buildMapOverlayPrim`), no parte del fondo. Una animación larga va en dos objetos que se turnan
  con cuadros en blanco y la sombra es otro objeto aparte. Los guiones los muestran y ocultan con
  `set_obj_visibility` (`setMapObjectsFlag`).
- **Dónde salen** (todos son objetos, ninguno está pintado en el fondo de los mapas revisados): la apertura delante
  de la casa del anciano (`topn01`, seis bebés), el final en el mismo sitio (`tend01`, `tend02`, nueve), los dos de
  las jardineras de la granja (`twna01` a `twna13`, según los disparadores 246 y 225), los dos de la casa del anciano
  (`room08`) y el del puesto del mercado (`twnb02` a `twnb09`). La tabla es `field/sprite_characters.yaml` del pack
  del juego (esquema `field_sprite_characters.schema.json`).
- **Dónde**: `sprite_characters.hpp` lee la tabla y calcula el sitio: los pies son el centro de la sombra, el pie
  del primer dibujo o un píxel dado (`feet`); `MapCamera::pickGround` los lleva al suelo, a la altura `height` (una
  jardinera, una cama), y el modelo mira a la cámara salvo que la tabla dé `facing` (el tendero del puesto, 3584) o
  `look_at`, un punto del suelo en unidades del original hacia el que gira (`yawOfDirection`). `FieldFeature` carga el
  modelo de cada especie al entrar al mapa (`standInSpriteCharacters`) y lo dibuja cada frame con su reposo
  (`drawSpriteCharacters`) mientras el primer dibujo no esté oculto.
- **Postura**: un dibujo que no muestra al personaje de pie lleva `animation` (el número de animación del original) y
  `frame` (el tick que enseña el dibujo); el modelo toma esa animación y se queda quieto en ese tick en vez del reposo.
  Si el modelo no tiene esa animación avisa en el log y usa el reposo. El tendero del puesto del mercado (`twnb02` a
  `twnb09`, la misma instancia en el píxel 279, 86 en todas las variantes, de día y de noche) es un dibujo de 48×48 en
  tres cuadros de 12 ticks tumbado boca abajo sobre la alfombra, la cabeza hacia la cámara y a la derecha; su reposo
  flota de pie (cuerpo de 190 a 373 unidades sobre el suelo), y antes se veía flotando delante de la alfombra. Ahora
  lleva `feet: [305, 118]`, `facing: 3584`, `animation: 41`, `frame: 7` (el tick tumbado de su caída de golpe).
  `MapDepthLayers::setStoodIn` saca los dibujos del pintado sin tocar la marca de oculto que ponen los guiones; las
  sombras se siguen dibujando.
- **Semitransparencia**: `additive` dibuja el modelo sumado a lo de detrás con sus colores por ese factor
  (`ModelInstance::additive` y el tinte), como los sprites con la semitransparencia aditiva: `species_bc` en el final
  (modos 1 y 3), con 0.35. Los demás sprites de esos mapas son opacos (modo 4) o tienen el modo 0 sin texeles
  semitransparentes a la vista (`species_j`), y su modelo se dibuja opaco; el `species_bc` de la casa del anciano usa el modelo
  tal cual, que ya es transparente por debajo.
- **Reglas**: no hay entidad nueva; las colisiones, las charlas, los guiones y el minimapa no cambian. Si falta el
  modelo de una especie se queda su dibujo.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Personajes en 3D | Dibujos prerenderizados, objetos del mapa (`renderMapOverlays`, `buildMapOverlayPrim`), mostrados y ocultados por los guiones (`setMapObjectsFlag`) | `field/sprite_characters.yaml`; `sprite_characters.hpp` (`placeOf`, `standInFor`); `ActorPoses::drawSpriteCharacters` dibuja el modelo de la especie con su reposo donde estaba el dibujo; `MapDepthLayers::setStoodIn` | `SpriteCharactersTests.cpp` (tabla con `additive`, postura, pies, sitio en el suelo, cuándo se ve, ajuste); `map_layers_tests.cpp` («an instance stood in for is not drawn…»); `OptionsTabsTests.cpp`; capturas antes y después en `topn01`, `tend01`, `tend02`, `twna02`, `room08` y `twnb02` a `twnb09` | Mejora (opción) |
| Hacia dónde miran los bebés de la apertura | Sus dibujos (`topn01`, objetos 0 a 17) están girados hacia el jugador que despierta en medio, tumbado en (266, −2330) al empezar la escena (medido con el original: savestate `00_intro_arrival`; el de la izquierda se ve de lado mirando a la derecha, el de la derecha mirando a la izquierda, los de abajo de espaldas). El guion (193, sección 0x36) no gira a ninguno de ellos: no son entidades; solo gira a la entidad 10 con `entity_look_at_entity` | Los seis llevan `look_at: [266, -2330]` en `field/sprite_characters.yaml` y sus modelos giran hacia ese punto, como sus dibujos. Antes miraban todos a la cámara | `SpriteCharactersTests.cpp` («a character with a point to look at faces it, not the camera», la tabla del pack); capturas antes/después y del original | Igual (con la opción) |
| La postura del tendero del puesto | Un dibujo prerenderizado (objeto del mapa, instancia en el píxel 279, 86 de `twnb02` a `twnb09`, cuadros de 48×48, 12 ticks cada uno, igual de día y de noche): tumbado boca abajo sobre la alfombra, la cabeza hacia la cámara y a la derecha, junto a la caja registradora | `animation: 41`, `frame: 7`, `facing: 3584`, `feet: [305, 118]` en las ocho entradas de `field/sprite_characters.yaml`; el modelo se queda quieto en ese tick. Antes flotaba de pie con su reposo delante de la alfombra | `SpriteCharactersTests.cpp` («a sprite character holds the pose its drawing shows…», la tabla del pack); capturas del original, antes y después | Igual (con la opción) |
| El sonido de la celebración de la apertura | Tras la primera frase del anciano las dos entidades que saltan (10 y 12, clip 11) suenan `playSound(3, 49)` desde su animación (`tickAnimation`, instrucción 0x4000), una vez por salto; los seis bebés dibujados no suenan (son objetos del mapa) y el guion no pide ningún sonido (medido con el original: savestate `00_intro_arrival`, parada en `playSound`) | Las mismas dos llamadas, desde los sonidos del clip (`FieldCamera::playClipSounds`, log `[port:anim] … playSound(3, 49)`); los modelos de los bebés no suenan, como sus dibujos | Ruta de la apertura con el log de depuración | Igual |

## Imágenes a pantalla ancha

Mejora opcional, encendida por defecto (solo cambia el aspecto): el ajuste `widescreen_pictures` (fila «Imágenes a
pantalla ancha» de [más opciones](#mas-opciones) del menú de desarrollo; guardado en los ajustes del usuario). dwe no
tiene otra opción de proporción: el campo y los combates ya llenan la ventana, así que esta opción es la que decide
cómo se ven las imágenes a pantalla completa del original, hechas para una pantalla 4:3. Apagada, se ven como en él:
en su marco 4:3, en medio, sobre negro.

Las imágenes a pantalla completa que enseña el juego (el aspecto moderno no dibuja ninguna: su título es un fondo
liso):

| Imagen | Tamaño | Reescalado | Antes | Con la opción |
|---|---|---|---|---|
| Pantalla de antes del menú («Press Start», TITLE256; `main.c: runLandingScreen`) | 320 × 256, se dibujan las filas 0–205 | Suavizada (`upscale: smooth`) con el filtro de texturas «reescalado» | A 3 dp por píxel arriba en medio (960 × 618 dp); a los lados y debajo, negro | Cubre la ventana desde arriba: a 16:9, 4 dp por píxel (1280 dp de ancho) y se ven las filas 0–179; la línea «Press Start» sube a la fila 162 de la imagen (la 168 del original quedaría pegada al borde), debajo del logotipo |
| Portada del menú principal (TITLE2; `main_menu.c: renderInitialMenu`), también detrás del idioma, del modo de combate, de las ranuras de guardado, de las reglas de la partida nueva y de las opciones sobre el título | 320 × 240 | Suavizada (`upscale: smooth`) | Ajustada al alto (`contain`), negro a los lados | Cubre la ventana con el borde de abajo fijo: a 16:9, 4 dp por píxel y se ven las filas 60–239 (arriba solo hay rejilla); las cajas se apartan del logotipo |
| Películas (OP1 al arrancar y tras 600 frames en el título, OP2 en la partida nueva, ED2 al cargar tras el final, EDR en el final; `mov.c`) | Vídeo de 320 × 176 | Filtrado lineal (es vídeo, no pasa por el reescalador) | En la pantalla 4:3 del original ajustada a la ventana: a 1920 × 1080, 1440 × 792 con barras en los cuatro lados | La imagen sola ajustada a la ventana con su proporción (`movieFrame`): a 1920 × 1080, 1920 × 1056 |

Cómo se llena cada una, y por qué:

- **Portada y pantalla de antes del menú: la imagen ampliada hasta cubrir la ventana.** Se escala entera, igual en
  los dos ejes, hasta llenar el ancho, y sobran filas: la portada las pierde por arriba, donde solo hay rejilla (su
  logotipo está abajo a la derecha, filas 165–227, y queda entero con 12 filas de margen); la pantalla de antes del
  menú las pierde por abajo, donde es negra (su logotipo está en las filas 37–149). Nunca se recorta más que en una
  ventana 16:9 (se ven al menos 180 de sus 240 filas): en una más ancha (21:9) la imagen se queda a esa escala y cada
  lado sigue como un espejo de sus columnas del borde (`mirror_sides` en `skin.yaml`), que se oscurece hacia el borde
  de la ventana. Los espejos no llegan al logotipo: la portada refleja a la derecha solo las 26 columnas que deja
  libres el logotipo y a la izquierda hasta 100, así el logotipo se va un poco a la derecha; la otra refleja 52 y 56.
  En una ventana 4:3 se ve como el original; en una más estrecha se recortan los lados sin tocar el logotipo.
- **Las cajas, en su sitio a lo ancho de la imagen y fuera del logotipo.** El menú, el idioma, el modo de combate,
  las ranuras y las reglas de la partida nueva van a la columna de la imagen del original (el menú en la 72, las
  ranuras en la 60), a su altura de siempre en la ventana. Si una tapara el logotipo, se aparta a la izquierda y, las
  que pueden (las ranuras con su resumen, las reglas), hacia arriba, sin salirse de la ventana. Las opciones sobre el
  título son las del menú de pausa, con su propio sitio.
- **Nitidez.** El reescalador dobla la imagen hasta 2560 píxeles de ancho (tres veces; antes, dos hasta 1280), así a
  1920 × 1080 y a 2560 × 1440 cada píxel de la pantalla sale de al menos un texel suavizado, sin estirar texels
  filtrados.
- **Películas: la imagen entera, sin recortar.** El vídeo ya es casi 16:9 (320 × 176); el original lo enseña con
  barras arriba y abajo dentro de su pantalla 4:3. Con la opción se ajusta a la ventana: llena el ancho de una 16:9
  con 12 píxeles de barra arriba y abajo, y en una ventana 4:3 queda igual que en el original.

Los documentos del título (`main_menu`, `save_slots`, `new_game_rules`) tienen, primero en `#scrim`, los elementos
`#picture`, `#picture-fade-left` y `#picture-fade-right`, y cargan `ui/common/title_picture.lua`. Con la opción y el
aspecto original pone la clase `wide` en `#scrim`, calcula cada tick con el tamaño de la ventana la escala y el sitio
de la imagen (`title_picture.layout`), coloca esos elementos y mueve las cajas que cada documento le pasa; apagada,
las cajas vuelven al sitio de su hoja de estilo. El aspecto dibuja `#picture` con las hojas `title-wide` y
`boot-wide` (las mismas imágenes con los lados en espejo, [ui](../../architecture/ui.md#aspectos)) y los degradados
de los lados. Las películas leen el ajuste al empezar cada una (`MoviePicture::setFillWindow`).

Pruebas: `title_picture_tests.cpp` («the title's picture covers the window, its logo whole and the menu off it», «a
window wider than 16:9 sees the picture's mirrored sides…», «a 4:3 window draws the title as the original…», «the
slot list and its summary move off the logo…», «the modern look's title draws no picture…»), «an image reference may
ask for mirrored sides…» y «mirrored sides carry the edge columns on…» (`image_reference_tests.cpp`), «mirrored
sides count the game's pixels…» (`image_replacement_tests.cpp`), «a sprite sheet may mirror its picture's sides…»
(`skin_tests.cpp`), «a movie sits on the original's 4:3 screen, or fills a wide window with the option»
(`movie_frame_tests.cpp`), «the widescreen pictures are the UI's option…» (`title_options_tests.cpp`); capturas a
1920 × 1080, 2560 × 1440 y 2560 × 1080.

## Opciones en partida

Las opciones se cambian sin volver al título: la página «Opciones» del menú de pausa abre con las tres acciones del
juego — **«Guardar»** (guardado rápido, `quick_save`), **«Volver a la portada»** (`to_title`) y **«Salir del juego»**
(`quit`), en los dos aspectos; en el moderno están también en la página principal, y en el original es el sitio visible
donde la rejilla de iconos se mantiene fiel — y sigue con las de pantalla (modo de
ventana, escala, sincronía vertical), la piel, el idioma y el texto con aspecto original (`language`, `text_font`; la misma página se abre desde el
título, ver [Desde el título](#desde-el-título)) y, debajo, las opciones propias del motor.

| Cómo se abre | Teclado | Mando |
|---|---|---|
| Directamente, también desde la pausa de Start (la cierra) | Esc (o F10) | Select (Back) |
| Desde el menú (aspecto moderno) | Tab, «Opciones» | Botón norte, «Opciones» |
| Desde el menú (aspecto original) | Tab, «Jugador», Tab, «Opciones» | Botón norte, «Jugador», botón norte, «Opciones» |

La pestaña Juego empieza con el grupo de estilo: **Estilo** y las filas que pone en el lado Clásico o en el Retail, con
una imagen de los dos junto a la lista ([Clásico o Retail](../../architecture/game-variants.md#clasico-o-retail)). En
una ventana de 1200x700 o más todas las pestañas tienen la lista a la izquierda y el texto de la fila a la derecha; en
una más pequeña el texto va bajo la lista. Las filas viven en `ui/api/option_list/game_style.lua`, lo guardado de los
mapas y los iconos en `core/settings/StyleOptions.hpp`, y lo que está instalado en
`core/settings/OptionContents.cpp`.

`settings` (`defaultActionMap`) abre el menú de pausa en su página de opciones (`pause_menu.start_page`, que lee su
`on_show`); Atrás desde ahí vuelve al juego, y con el menú abierto lo cierra. En teclado es `Esc` (o `F10`) — la tecla
clásica de pausa del PC, liberada de `cancel`, que pasó al `Ctrl` — y en el mando Select/Back. Donde no hay menú de
pausa (título, películas, entrevista, caja de nombres, gimnasio) o con otro menú abierto no hace nada. Bajo el
recuadro de pausa se leen las teclas del dispositivo en uso («P Continuar  Esc Opciones» en teclado, «Start Continuar
Back Opciones» en mando) (`pause_box/logic.lua`). Donde las opciones están cerradas bajo la pausa (un combate, un guion,
otro menú) el recuadro nombra solo la tecla que sigue (su argumento `options`), y `settings` termina la pausa y nada más.

### Pestañas

La página se divide en cuatro pestañas; cada fila sale en una sola:

| Pestaña | Filas |
|---|---|
| Juego | Estilo, Mapas de la isla, Iconos de objetos, Sonidos de la isla, Efectos del clima, Sobres de cartas, Técnicas potenciadas, Recoger cacas, Trabajo en la tienda, Bits de combate, Raros errantes, Caminar con, Autoguardado, Objetos en el minimapa, Requisitos de evolución, Etapas canónicas, Extras de la ficha, Objetos raros, Combates rápidos, Velocidad del juego, Pausa automática, Vida de los rivales, Sesiones de gimnasio, Combates sin espera, Dificultad, Sistema de batalla, Postura inicial, Saltar evoluciones, Recuentos rápidos, Encuadrar compañeros grandes, Caminar como Rookie, Efectos de stream, Evolución al azar entre las válidas, Info del tiempo de evolución, Elegir el huevo al perder las vidas, Baños extra, Evolución salvaje, Dificultad cooperativa, Abierto a nuevos jugadores, Exploración en cooperativo |
| Gráficos | Pantalla, Sincronización vertical, Ajuste gráfico, Calidad automática, Escala de renderizado, Límite de fotogramas ([modo software](../../architecture/software-mode.md)), Movimiento suave, Escenarios en alta definición, Mapas con vida, Profundidad al mover la cámara, Calidad de escenarios, Suavizado de bordes, Texturas de modelos, Luz mejorada, Colores vivos, Sombras, Clima, Estaciones |
| Sonido | Volumen de música, Volumen de efectos, Volumen de naturaleza |
| Interfaz | Aspecto de la interfaz, Escala de la interfaz, Idioma, ??text-font, Carteles traducidos, Mostrar minimapa, Enemigos en el minimapa, Hora en dígitos, Estilo del globo de necesidades, Medidores de necesidades, Aviso de peligro, Flechas de daño, Mostrar la comida favorita, Reducir destellos |

Las opciones que todos tienen puestas no están aquí: salen en el menú de desarrollo ([más opciones](#mas-opciones)).

| Qué | Teclado y ratón | Mando |
|---|---|---|
| Pestaña anterior / siguiente (dan la vuelta) | Q / E, o clic en la pestaña o en la tecla de al lado | L1 / R1 (LB / RB) |
| Moverse por las filas | ↑ / ↓; la rueda desplaza la lista si no cabe | Cruceta o stick |
| Cambiar el valor | ← / → (los números se paran en 0 y en 10), o clic en las flechas ‹ › de la fila | Izquierda / derecha |
| Sí/No, o siguiente valor (da la vuelta) | Espacio, Enter o clic en la fila | Sur |
| Guardar, Volver a la portada, Salir del juego | ↑ desde la primera fila; ← / → entre las tres; Espacio o Enter; o clic | ↑, izquierda / derecha, Sur |
| Volver | Ctrl, Retroceso o clic derecho (Esc cierra el menú si se abrió con Esc) | Este |

Las acciones `tab_previous` y `tab_next` (`defaultActionMap`: Q y L1, E y R1) llegan al documento como
`NavCommand::TabPrevious`/`TabNext` (`ui/navigation.hpp`); una página sin pestañas no las usa y el menú sigue abierto.
Con el menú abierto el campo está parado, así que L1 no abre el mapa ni R1 hace andar. Al pie se leen las teclas del
dispositivo en uso (Q E Pestaña, ← → Cambiar, Espacio Aceptar, Ctrl Volver; en mando, sus botones).

Las tres acciones del juego van en una barra sobre las pestañas (en el moderno, a la derecha del título; en el
original, en la primera línea del recuadro), con su descripción en el recuadro de abajo. ↓ recorre las filas, luego
«Restablecer valores» y «Volver» al pie, luego «Guardar» y de nuevo la primera fila; ↑ desde la primera fila llega a
«Guardar» y desde ahí da la vuelta a «Volver».

Cómo se ve cada valor: un sí/no es una píldora («Sí» encendida, «No» apagada); una lista va entre flechas
(‹ Teclado/mando ›) y los dos volúmenes son una barra de 0 a 10 con su número. Las píldoras de sí/no y las listas
comparten una columna de valores en cada pestaña, skin e idioma: cada valor va centrado en una celda tan ancha como el
valor más ancho de la pestaña, y una píldora guarda el sitio de las flechas que no muestra. Debajo de la lista, un recuadro describe
la fila con foco en una o dos líneas (`pause_menu.help.<fila>`, en es y en) con una etiqueta: «Como el original»
mientras el valor es el del original y «Mejora» si no (los volúmenes y las opciones que el original no tiene son
siempre «Mejora»); pantalla, sincronía, escala e idioma no llevan etiqueta.

«Restablecer valores», al pie, devuelve las filas de la pestaña que se ve a su valor por defecto, después de preguntar
(«¿Restablecer los valores de «Juego»?», con Restablecer y Cancelar; cancelar —Ctrl o Retroceso— dice que no). Solo envía las filas que tienen
valor por defecto y no lo tienen ya; pantalla, aspecto, idioma y letra no cambian.

Los dos aspectos tienen las pestañas: el original las dibuja con las carpetas de su menú del jugador
(los mismos sprites de pestaña), sus flechas azules, sus marcos y su letra; el moderno, con una barra de pestañas subrayada en ámbar,
píldoras, barras finas y el recuadro de descripción, y solo anima color y opacidad (0,12 s), sin movimiento. A
1280 × 720 todas las filas de cada pestaña caben sin desplazar; si no cupieran (otra escala, las filas de un mod), la
lista desplaza con una barra visible.

### Desde el título

«Opciones» del menú del título abre esta misma página, con las mismas pestañas, filas, descripciones y teclas, sobre
la imagen del título: el menú manda `title_options`, `TitleScreen` oculta su recuadro y muestra el menú de pausa con
`pause_menu.at_title` y `pause_menu.start_page` = `options` (`apps/game/src/flow/title/TitleOptions.hpp`). Sin partida no hay
nada que guardar ni portada a la que volver, así que la barra de acciones solo tiene «Salir del juego», que cierra el
juego al momento («Cierra el juego.», `pause_menu.help.quit_title`). Volver (Ctrl, Retroceso, clic derecho, Este o la
fila «Volver») cierra la página, manda `title_options_back` y el título vuelve a su menú con el foco en «Opciones».

Todas las filas sirven en el título. Las que solo aplica una partida en curso (las sí/no de `game_options.lua` que
atiende `PlaySettingRoutes`: extras de la ficha, movimiento suave, carteles traducidos, objetos en el minimapa…) las guarda el juego en los ajustes del usuario y las vuelve a publicar (`TitleToggleOptions`,
`publishGameToggles`, en el router de opciones solo mientras no corre una partida); la siguiente partida empieza con
ellas. Las demás (pantalla, escala, piel, idioma, letra, volúmenes, gráficos, minimapa)
tienen el mismo manejador que en partida.

En memoria los ajustes van agrupados (`UserSettings` en `core/settings/UserSettings.hpp`: `ui`, `hud`, `graphics`,
`sound`, `rules`, `tweaks`, `online`, `app`); el archivo sigue plano, una clave por ajuste, y `UserSettingsFields.cpp`
lleva cada clave al campo de su grupo (`SettingMember`, leído y escrito con `settingIn`).

Las filas de la pantalla se guardan en `settings.yaml` como las demás (`DisplayChanger`,
`apps/game/src/display_settings.hpp`): «Pantalla» (`fullscreen`), «Sincronización vertical» (`vsync`), «Escala de la
interfaz» (`ui_scale`, el factor; al leerlo se ajusta al rango de la interfaz, de 0,5 a 3) y el tamaño del minimapa de
la página «Minimapa» (`minimap_size`: `small`, `medium` o `large`; otro valor cuenta como `medium`). El juego las lee
antes de abrir la ventana, así que la primera imagen ya sale con el modo, la sincronía y la escala guardados;
`--fullscreen` y `--no-vsync` mandan solo en esa partida. La sincronía cambia al momento: el dispositivo rehace la
swapchain con el nuevo modo de presentación antes de la siguiente imagen (`rhi::Device::setVsync`). Una ruta
automática o el canal de control no leen ni escriben esos ajustes. Tests: `display_settings_tests.cpp`.

La página cabe en todas las ventanas: el diseño es de 720dp de alto y al menos 960dp de ancho, así que una ventana
4:3 deja 960dp. El recuadro moderno mide 900dp; el original, 980dp con las teclas de pestaña por fuera, se estrecha a
880dp con las teclas sobre sus esquinas cuando la página tiene menos de 1060dp de ancho (`@media` en
`skins/original/pause_menu/style.rcss`). `OptionsLayoutTests.cpp` lo comprueba de 640 × 480 a 2560 × 1080 en los
dos aspectos y los dos idiomas.

| Cambio | Original | dwe | Prueba | Tipo |
|---|---|---|---|---|
| Opciones desde el título | No existe: el menú del título solo tiene sus cuatro entradas | «Opciones» abre la página de opciones por pestañas; «Salir del juego» en su barra | `OptionsNavigationTests.cpp` y `OptionsLayoutTests.cpp` («over the title…», «…fits the window…»); `title_options_tests.cpp`; `MenuInputTests.cpp` (menú del título con teclado y con ratón); rutas `route-language.yaml` y `route-skins.yaml` | Mejora |

### Datos

Las opciones propias del motor salen de una lista, `ui/common/game_options.lua` (`game_options`): id de la fila,
ajuste de la UI que publica el juego y que la fila envía como orden, texto, valor por defecto y, para las que no son
sí/no, sus valores (`values`) y el prefijo de sus textos (`texts`), o, para las numéricas, su rango (`range`, el
número entero que se ve tal cual). Cada entrada dice además su pestaña (`tab`: `game`, `graphics`, `sound` o
`interface`; sin ella, Juego), el texto de su descripción (`help`) y el valor que se ve en el original (`original`;
sin él, la opción es siempre una mejora). `default` es también lo que envía «Restablecer valores». Las filas de
pantalla, aspecto, escala, idioma y letra están en `pause_menu/options.lua` (`pause_options.display_entries`), con los mismos campos.

El documento tiene 16 filas (`row-1`…`row-16`) que la página reparte al mostrar cada pestaña: les da el id de la
opción (`<id>`, `<id>-label`, `<id>-value`, `<id>-less`, `<id>-more`, `<id>-bar`) y oculta las que sobran. Una opción
nueva solo necesita su entrada en esa lista y que el juego atienda su ajuste; ningún documento necesita una fila
propia. Las rutas y las pruebas eligen pestaña con `show_tab(document, "<pestaña>")` y cambian una opción por su id con
`adjust(document, "<id>", paso)`, también sin mostrarla. `menu_select` de los autotests recorre las pestañas solo
(abajo, arriba y `tab_next`; con ratón, clic en la tecla E) hasta dar con la fila.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Opciones por pestañas | No existe: el original no tiene opciones | Pestañas Juego, Gráficos, Sonido e Interfaz; Q/E y L1/R1; ←/→ en los dos sentidos; descripción con etiqueta; «Restablecer valores» con pregunta | `Options*Tests.cpp` (pestañas, valores en los dos sentidos, clics, descripción, restablecer en los dos aspectos, que todo quepa en es y en); `navigation_tests.cpp` («Q and E, and the pad's shoulders…»); `glyph_art_tests.cpp` (flechas modernas); ruta `route-options-tabs.yaml` en los dos aspectos | Mejora |

## Volumen

Mejora opcional (no cambia ninguna regla): el original **no tiene ninguna opción de sonido**. Su menú del título solo
tiene «NEW GAME», «CONTINUE GAME», «DELETE GAME» y «BATTLE MODE» (`main_menu.c`: `TITLE_MENU_ITEMS`), y el volumen
general se fija una vez al máximo al cargar el sonido (`sound.c`: `initializeMusic`, `SsSetMVol(127, 127)`); el juego no llama nunca a
las funciones de estéreo/mono de la biblioteca de sonido. dwe añade tres filas a la pestaña «Sonido» de las opciones
en partida (`ui/common/game_options.lua`), «Volumen de música» y «Volumen de efectos» («Music volume», «Effects
volume»), de 0 (silencio) a 10 (el nivel del original, por defecto), y «Volumen de naturaleza» («Nature volume»), los mismos
pasos para el [ambiente de los mapas](../game/ambience.md), 7 por defecto; a 0 no se toca ni se carga nada de él.

| Dónde se cambia | Teclado | Mando |
|---|---|---|
| En partida (aspecto moderno) | Tab, «Opciones», E hasta «Sonido», filas «Volumen de música» / «Volumen de efectos» / «Volumen de naturaleza»; ←/→ bajan o suben un paso | Botón norte, «Opciones», R1 hasta «Sonido», las mismas filas; izquierda/derecha |
| En partida (aspecto original) | Tab, «Jugador», Tab, «Opciones», E hasta «Sonido», las mismas filas | Botón norte, «Jugador», botón norte, «Opciones», R1 hasta «Sonido», las mismas filas |

← se para en 0 y → en 10 (las flechas ‹ › de la fila hacen lo mismo con el ratón); confirmar (Espacio, Enter o el clic
en la fila) sube un paso y desde 10 vuelve a 0. La fila envía la orden `music_volume` / `effects_volume` / `nature_volume` (un número);
`VolumeChanger` (`core/settings/VolumeSetting.hpp`) la redondea y la limita a 0–10, la aplica al momento a los controles `Music`,
`Effects` y `Nature` de `audio::Audio` (`setVolume`; el mezclador hace una rampa corta, sin saltos), publica el paso y lo guarda en
los ajustes del usuario (`music_volume: 7`). Al arrancar, `Game` aplica los pasos guardados antes de que suene nada.
La ganancia de un paso es su fracción al cuadrado (`volumeGain`: 10 → 1, 5 → 0,25, unos −12 dB; 1 → 0,01), para que
los pasos suenen repartidos en vez de apiñarse arriba. El control `Master` se queda en 1.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Volumen de música | No existe: la música suena siempre al máximo (`sound.c`: `initializeMusic`, `SsSetMVol(127, 127)`) | Fila «Volumen de música», 0–10 (10 por defecto = el original); bus `Music`, que también lleva el sonido de las películas (`MovieScreen`) | `VolumeSettingTests.cpp` («the options page's volume rows change the audio at once and save the steps», «the saved volumes reach the audio at start…»); `OptionsToggleRowsTests.cpp` («the options page steps the music's and the effects' volumes from 0 to 10», pieles original y moderna); `UserSettingsTests.cpp` | Mejora (opción) |
| Volumen de efectos | No existe: igual que la música | Fila «Volumen de efectos», 0–10; bus `Effects`: los efectos del juego y los sonidos de los menús | Los mismos | Mejora (opción) |
| Estéreo/mono | No hay opción: el juego no cambia nunca el modo de la biblioteca de sonido | Siempre estéreo; no se añade fila de mono | — | Hueco (sin valor claro) |
| Reverberación | La del chip, encendida al arrancar y para siempre (`sound.c`: `initializeMusic`, `STUDIO_B` a 0x7000) en los tonos con el bit de reverberación | Igual por defecto ([audio, §7.4](../../architecture/audio.md#74-reverberacion)); fila «Reverberación» de [más opciones](#mas-opciones) del menú de desarrollo para apagarla: la orden `reverb` (booleano) va a `VolumeChanger`, que llama a `Audio::setReverb` y la guarda (`reverb: false`) | `VolumeSettingTests.cpp` («the reverb starts on, as the original, and its row turns it off and saves it»); `reverb_tests.cpp`; `UserSettingsTests.cpp` | Igual (opción para quitarla) |

## Mapas con vida

Dos opciones para los [mapas dibujados por capas](../../formats/map-layers.md), las dos encendidas por defecto y guardadas
en `settings.yaml` (`living_maps`, `camera_depth`; `MapLayersOptions`): lo que se mueve en ellos, y cómo se separan sus
planos al mover la cámara. Se aplican al momento y solo cambian el aspecto: por dónde se camina, las salidas y la
profundidad de los personajes son las mismas con cualquiera apagada.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Mapas con vida | Solo se mueven la paleta y las capas animadas | Fila «Mapas con vida»: piezas, lámparas y agua de un mapa por capas | `MapLayersOptionsTests.cpp`; `MapLayeredMotionTests.cpp` | Mejora (opción) |
| La luz a lo largo del día | La paleta cambia en un segundo cuando empiezan el atardecer, la noche y el día | Con «Mapas con vida», un mapa por capas que se reilumina sigue al reloj poco a poco: amanecer, atardecer, lámparas una a una, la luna y su reflejo, sombras de nubes (`MapDayLight`, `TimeOfDayLight::followDaylight`); la hora del día de las reglas cambia cuando siempre | `MapDayLightTests.cpp` | Mejora (opción) |
| La luz sobre los personajes | Las tres luces del mapa oscurecen los modelos igual en cualquier sitio | En un mapa renovado un modelo toma la luz del suelo que pisa, con sus lámparas, algo más clara en un combate, y nunca sobre los dibujos del original (`MapGroundLight`, `groundTint`) | `MapGroundLightTests.cpp` | Mejora |
| Profundidad al mover la cámara | No existe | Fila «Profundidad al mover la cámara» | `MapLayersOptionsTests.cpp`; `MapLayeredMotionTests.cpp` | Mejora (opción) |

## Sombras, luz y colores vivos

Mejoras opcionales que no cambian ninguna regla, ni la colisión, ni la geometría, ni los números aleatorios; las tres
encendidas por defecto, como las demás mejoras que no tocan reglas. Se cambian en las opciones del menú de pausa
(filas «Sombras», «Luz mejorada», «Colores vivos») y en las del título con el aspecto original, se aplican al momento
y se guardan en `settings.yaml` (`shadows`, `enhanced_lighting`, `vivid_colors`; `GraphicsChanger`,
`packages/field_scene/src/GraphicsOptions.hpp`). `--graphics shadows=off|round|sun,lighting=on|off,colors=on|off` (y las de
[nitidez](#escenarios-en-alta-definición): `scenery=`, `aa=`, `textures=`) las cambia solo para esa ejecución (capturas y rutas, que no leen los ajustes). `FieldFeature` las aplica en
`field/light/FieldGraphics.cpp`; cómo se dibujan: [render.md](../../architecture/render.md#paso-de-luz-y-color).

- Sombras: `round` es la sombra redonda del original bajo cada personaje (jugador, compañero y NPC del mapa;
  `drop_shadow.c: renderDropShadow`, que `model.c` llama para cada personaje que dibuja), del tamaño de su especie y nunca
  en las celdas de valor 0x80 o 0xFF (`getTileTrigger` da -1). Los objetos del suelo ya traían la suya. `sun` (por
  defecto) añade una sombra suave que proyecta el sol: corta a mediodía, larga y girando al amanecer y al atardecer,
  más débil con la paleta del atardecer y ninguna de noche ni en mapas sin hora (cuevas, casas). `off` no dibuja
  ninguna.
- Luz mejorada: un tinte según el reloj del juego (dorado por la mañana, neutro a mediodía, naranja al atardecer,
  azul de noche) solo en los mapas con hora, y las luces de cada mapa (`field/lights` del paquete del juego,
  `packages/content/schemas/field_lights.schema.json`): lámparas, fuegos y cristales pintados en el fondo que iluminan lo que
  tienen cerca. Por ahora: twna01 (puertas de noche), leom01 (lámparas, botella y cristales), tunn01 y frzl01 (la
  estufa, con parpadeo).
- Colores vivos: más saturación en los colores apagados que en los vivos, un poco de contraste y un brillo suave
  alrededor de lo más claro. Solo en la escena del campo: el HUD, los menús y los fundidos no cambian.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Sombra redonda de los personajes | `renderDropShadow`: cuadrado de 2 × radio de la especie en el suelo, SPOT256 (uv 0x40, 0x80, 63 × 63), resta con color 0x30, detrás de todo (OT 0xFFD); no en celdas con `getTileTrigger` -1 | Igual, con la opción en `round` o `sun`; se dibuja justo después del fondo y antes de los modelos (`MapRenderer::groundDrawer`) | `scene_light_tests.cpp` («the round shadow is the original's…»); `GraphicsOptionsTests.cpp` | Portado |
| Sombra del sol | No existe | Mancha alargada desde los pies en la dirección contraria al sol, con la hora del reloj | `scene_light_tests.cpp` («the sun's shadow turns through the day…», «the sun's shadow stretches from the feet…») | Mejora (opción) |
| Luz por hora y luces del mapa | El original solo funde las paletas y sus tres luces de modelo con la hora (`map.c: updateTimeOfDay`) | Tinte suave sobre la escena y luces puntuales en píxeles del fondo, sin tocar la paleta ni el muestreo del mapa | `scene_light_tests.cpp` (tabla de luces, tintes, intensidades); `GraphicsOptionsTests.cpp` («the game pack's light table…») | Mejora (opción) |
| Colores vivos | No existe | Vibrance, contraste suave y brillo en la escena del campo, nunca en la UI | `OptionsToggleRowsTests.cpp` («…cycles the shadows and switches the light and the colours») | Mejora (opción) |

## Clima

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no tiene clima): el ajuste `weather`
(sí/no) se cambia en la fila «Clima» («Weather» en inglés) de las opciones en partida y desde el título;
se aplica al momento y se guarda en los ajustes del usuario. Las zonas, sus pesos y los mapas sin clima, la semilla,
el dibujo y el sonido están en [packages/game/weather](../game/weather.md). `--weather <clima>` fuerza uno para capturas.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Clima del campo | No existe | Despejado (sol de día), nublado (velo gris y sombras de nubes que pasan), lluvia ligera y fuerte (gotas inclinadas y salpicaduras, bucle de lluvia), nieve ligera y fuerte (copos con deriva, ráfagas de viento); por zona, cada 3 horas de juego, con fundido de 8 s; nunca en interiores, cuevas, salas de la ciudad ni mapas de hora fija; semilla propia guardada en la partida | `weather_tests.cpp`, `weather_seed_tests.cpp`, `WeatherParticlesTests.cpp` | Mejora (opción) |

## Estaciones

Mejora opcional, encendida por defecto (no cambia ninguna regla; el original no tiene estaciones): el ajuste
`seasons` (sí/no) se cambia en la fila «Estaciones» («Seasons» en inglés) de las opciones en partida y en las del
título, justo debajo de «Clima»; se aplica al momento y se guarda en los ajustes del usuario. Apagada, el campo se ve
y el clima sale exactamente como sin estaciones. Las reglas están en [packages/game/weather](../game/weather.md#estaciones).
`--season <estación>` fuerza una para capturas (su aspecto y su nombre; el clima sigue el calendario).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Estación del calendario | No existe | Primavera, verano, otoño e invierno, 3 días de juego cada una desde el año 0, día 0 (un partner nuevo ve las cuatro); fundido de 8 s al cambiar | `weather_tests.cpp` | Mejora (opción) |
| Color del escenario | No existe | Solo en los mapas con clima: fondo y capas del mapa (nunca los personajes); primavera verdes frescos, verano luminoso y cálido, otoño follaje naranja y marrón, invierno frío y pálido; las zonas de clima propio (nieve, desierto, jungla) solo se empujan un poco | `weather_tests.cpp` | Mejora (opción) |
| Pétalos y hojas | No existe | Pocos pétalos en primavera y hojas que caen en otoño, girando y con vaivén; menos con lluvia o nieve, más tenues de noche | `WeatherParticlesTests.cpp` | Mejora (opción) |
| Clima por estación | No existe | Más sol en verano, más lluvia en primavera y otoño, nieve en invierno (parte de la lluvia cae como nieve donde la zona lo permite) | `weather_tests.cpp` | Mejora (opción) |
| Nombre de la estación | No existe | En el menú de pausa (piel moderna), tras el día; nada con la opción apagada; la piel original no lo muestra | — | Mejora (opción) |

## Contenido oculto

Mejora opcional, apagada por defecto: al empezar una partida nueva desde el menú principal (Jugar → ranura → «Sí»),
la pantalla «Reglas de la partida» (`ui/new_game_rules`, «Game rules» en inglés) deja elegir las reglas antes de que
la partida empiece. El cursor empieza en «Empezar». «Todas las especies como compañero: Sí/No» (encendida por
defecto, `new_game_rules.all`; [extra-evolutions.md](../game/extra-evolutions.md)) suma la sección `all_species`;
«Contenido oculto: No/Sí» cambia entre el ruleset `original` y `oculto` (`species_k`, `species_m` y `species_o` también
por evolución: [evolution.md](../game/evolution.md#contenido-oculto)). Las dos juntas eligen el ruleset:

| Todas las especies | Contenido oculto | Paso Mega | Ruleset |
|---|---|---|---|
| No | No | — | `original` |
| No | Sí | No / Sí | `oculto` / `oculto_mega` |
| Sí | No | — | `todas` |
| Sí | Sí | No / Sí | `todas_oculto` / `todas_oculto_mega` |

La fila «Todas las especies» solo sale si los paquetes traen el ruleset `todas` (`TitleScreen` publica
`new_game_rules.all`), y cancelar vuelve a la lista de ranuras. La fila «Paso Ultra → Mega» solo sale con el contenido oculto encendido y
cuando los paquetes traen el ruleset `oculto_mega` (`TitleScreen` publica `new_game_rules.mega`).

No es un ajuste del usuario sino de la partida: `TitleScreen` guarda el id elegido en `PlayStart::rulesetId`, la
sesión arranca con él y la cabecera de la partida guardada lo apunta (`rulesetId`). Al cargar, `rulesetFor`
(`session_start.cpp`) lee esa cabecera antes de crear la sesión, para que las tablas que se montan una vez (especies
del compañero, tablas de evolución, `digimon` del combate) salgan ya con los parches del ruleset; una partida sin el
campo usa el de la línea de órdenes (`--ruleset`, `original` por defecto).

Con el ruleset, el árbol de evolución de la página del jugador (`player_chart.cpp`: `publishRulesetChart`) lee los
caminos de las tablas del ruleset y añade las casillas nuevas (`player.chart.count`: 61 en el original, 65 con el
contenido oculto y 66 con el paso Mega; con todas las especies, 110, 113 y 113, porque `vand` y `muge` ya los
pone el contenido oculto o el paso Mega) y la lista de Megas del paso Mega (`player.chart.mega`, ids separados por
comas; vacía sin él). Una casilla que no cabe en la rejilla de su caja (las de la tercera columna de Ultra del
contenido oculto) pasa a una página siguiente del árbol ([etapas canónicas](#etapas-canónicas)).
Una forma nueva usa el icono de otra especie con otra paleta hasta que haya iconos propios.

**Modo de juego.** Antes de las reglas, `TitleScreen` pregunta el modo (`ui/new_game_mode`, `NewGameModes` en
`new_game_mode.hpp`) solo si los paquetes traen más de uno ([modes](../game/modes.md)); el juego trae las dos
[variantes de juego](../../architecture/game-variants.md), Clásico Mejorado y Modo Folder, así que siempre sale. Publica `new_game_mode.count` y `new_game_mode.<n>.id`, `name` y `description`
y recibe `new_game_mode` con el id o `new_game_mode_back`. El modo elegido va a `PlayStart::modeId` y a la sesión
(`SessionDesc::modeId`, sección `mode` del guardado). Las reglas salen después solo para un modo que admite
`original` y `oculto`; otro modo empieza con su `ruleset`.

**Requisito de diseño:** esta lista no es una pregunta extra antes del antiguo interruptor de contenido oculto: lo
reemplaza. El modo se elige al crear la partida nueva y define el tipo de guardado; el contenido oculto forma parte de
los rulesets del Modo Folder. Las filas de `ui/new_game_rules` que todavía lo piden son de la pantalla heredada y se
están integrando en la elección de modo ([tarea 10](../../architecture/game-variants.md#plan-de-tareas)).

Las rutas de prueba solo ven esta pantalla si lo piden (`new_game_rules: true`); las demás empiezan con las reglas
del original, como antes. Las que la piden apagan antes «Todas las especies» (`menu_select: rules-all`).
`route-hidden-content.yaml` elige el contenido oculto y hace evolucionar al compañero a
cada forma nueva; `route-hidden-content-off.yaml` deja el original y comprueba que todo sigue igual
([prueba vertical](../../guides/vertical-slice.md)).

## Etapas canónicas

Mejora opcional, apagada por defecto: el ajuste `canonical_stages` (fila «Etapas canónicas», «Canonical stages» en
inglés, de las opciones del menú de pausa, guardado en los ajustes del usuario) llega como ajuste de la UI desde
`PlaySession` (`CanonicalStagesSetting`). Solo cambia lo que el árbol de la página del jugador enseña; las reglas
siguen contando a esas especies como nivel 5.

| Etapa | Español | Inglés |
|---|---|---|
| huevo | Digihuevo | Digi-Egg |
| nivel 1 | Bebé I | Fresh |
| nivel 2 | Bebé II | In-Training |
| nivel 3 | Infantil | Rookie |
| nivel 4 | Maduro | Champion |
| nivel 5 | Perfecto | Ultimate |
| Mega | Supremo | Mega |
| Ultra | Súper Supremo | Ultra |

Huevo y Ultra quedan definidos (`pause_menu.chart_stage.*`) pero sin especies. Encendido, el detalle de una casilla
dice su etapa canónica («Supremo» para una Mega).

La caja Mega (`.stage-5`, en el color Mega de la skin) se dibuja siempre, vacía mientras el árbol no tiene especies Mega
(petición del usuario, 2026-12-12; antes solo salía con alguna). Sus especies: con la opción encendida, las que la
serie llama Mega (`mega_order` en `ui/pause_menu/chart/layout.lua`: `species_v`, `species_bd`, y `species_o` y
`species_t` cuando el ruleset los trae), y con el paso Mega, aunque la opción esté apagada, las Megas del ruleset
(`player.chart.mega`). Va en la misma página, a la derecha de la de Ultra y de su misma altura: las seis cajas (Bebé I,
Bebé II, Infantil, Maduro, Perfecto/Ultra y Supremo) en un panel de 960dp. Para que quepan dentro del marco, con 30dp
de margen a cada lado como a la izquierda del original, las columnas de Maduro y Ultra quedan a 66dp en vez de 72 y
los lados de esas cajas a 21dp en vez de 24; la caja Mega mide 93dp con su columna centrada. Para saber qué especie
es cada casilla, `publishPlayerChart` publica `player.chart.<n>.id`.

Cada caja tiene una rejilla y una página guarda como mucho lo que cabe en ella:

| Caja | Columnas | Filas | Casillas por página |
|---|---|---|---|
| Bebé I | 1 | 4 (separadas 38 px) | 4 |
| Bebé II | 1 | 4 (separadas 38 px) | 4 |
| Infantil | 1 | 9 | 9 |
| Maduro | 4 | 8 | 32 |
| Ultra/Perfecto | 2 | 8 | 16 |
| Supremo | 1 | 8 | 8 |

Regla de reparto (`chart_places`): la caja de una casilla es la de su columna en el original (la de más a la derecha
que empieza en su x o antes; las Megas, la caja Mega). Una casilla en un hueco libre de la rejilla de su caja se queda
en él en la página 1, así que las del original quedan donde las pone el original. Las demás (una Mega, una del ruleset
fuera de la rejilla o en un hueco ya ocupado) toman en orden los huecos libres de su caja, columna a columna de arriba
abajo, primero en la página 1 y luego en la 2, la 3...; las Megas en el orden de `mega_order` y luego por casilla. Así,
con la opción encendida `species_v` y `species_bd` dejan sus huecos de Ultra y `species_q` del contenido oculto
ocupa uno. Con el contenido oculto y todo apagado la caja de Ultra (15 del original y `species_m`) está llena y
`species_o` y `species_q` pasan a la página 2; con el paso Mega y la opción apagada `species_o` y `species_t` van a la
caja Mega y `species_q` a la página 2.

Todas las páginas tienen las mismas cajas en el mismo sitio; en las siguientes solo hay casillas donde hay especies.
Con más de una página, bajo las cajas de Bebé I y Bebé II y en el mismo sitio en todas, van la flecha hacia arriba
(`#chart-less`, la de los sprites de combate, `battle-up-arrow`) si hay página anterior, el número de página
(`#chart-page`, «1/2») y la flecha volteada hacia abajo (`#chart-more`, como en la lista de partidas) si hay página
siguiente. Para pasar de página:

| Cómo | A la siguiente | A la anterior |
|---|---|---|
| Cursor en el árbol | Abajo (flecha ↓, mando abajo) en la última casilla de una columna | Arriba en la primera casilla de una columna |
| Sin cursor (en la pestaña) | Abajo | Arriba |
| Ratón | Rueda hacia abajo sobre el árbol, o clic en ▼ | Rueda hacia arriba, o clic en ▲ |

El cursor sigue en su columna: va a la casilla de arriba de esa columna al bajar y a la de abajo al subir, a la columna
más cercana con casillas si en la otra página no tiene, y vuelve a la casilla que dejó si pasa de página otra vez sin
moverse. El cambio es un deslizamiento de 0,2 s (`#chart-pages` sube 564dp por página dentro de `#chart-clip`, que
recorta al interior del marco; las cajas de la página que se deja son `#chart-stage-other-<n>`): a 20 pasos por
segundo como las cajas del original, o continuo con «Movimiento suave». Mientras dura no se aceptan teclas, y al acabar
las casillas de las páginas que no se ven quedan ocultas (`.off-page`) para que el puntero no las toque. El cursor y
el detalle funcionan igual en todas las páginas. La rueda llega a Lua con `event.wheel`
([editar menús](../../guides/edit-menus.md)). Sin especies Mega y con todo en su rejilla (las reglas del original)
no hay flechas ni página 2, y las casillas del original siguen en sus cajas, con las columnas de Maduro y Ultra a 66dp
para que la caja Mega vacía quepa a su lado.

El árbol se abre en la página de la celda del compañero con el cursor sobre ella (`player.chart.partner`, su número de
especie, -1 si no hay), y el compañero siempre cuenta como conocido, así que un compañero inicial aleatorio se marca
desde el día 0. Un compañero sin celda en el árbol se nombra debajo, donde van los avisos de botones («{name} no
tiene lugar en este árbol.», `pause_menu.chart_partner_outside`, `#chart-partner-note`), y el árbol se abre en la
página 1.

Apagado, el árbol es el del original y sus nombres los de la [decisión 4 del glosario](../../guides/spanish-glossary.md);
el nivel 5 se llama «Ultra» también en el árbol (antes «Definitivo»).

La lista de opciones ya no cabe entera a 1280x720 en ninguna piel: se desplaza (`#page-options`, `overflow-y: auto`),
la navegación lleva la fila enfocada a la vista y la rueda del ratón la mueve. La comprobación de textos no cuenta las
filas que la lista deja fuera de su caja (`text_fit/TextOverflows.cpp`); se comprueban al llegar a ellas.

`route-canonical-stages.yaml` (en/es, piel original y moderna) enciende la opción con el contenido oculto, captura el
árbol de una página con la caja Mega, abre el detalle de `species_v` («Supremo») y el de `species_w`, la apaga y
captura el árbol original con flechas, el detalle de `species_w`, la página 2 (Abajo desde `species_s`, la última de su
columna: el cursor cae en `species_o`, en la misma columna) y la vuelta a la página 1; `route-mega-step.yaml` captura
el árbol con la caja Mega y la página 2 (`species_q`, al que evoluciona antes con `evolve` para que su casilla se abra,
y su detalle) con la opción apagada, y con ella encendida los cuatro Megas en una página y el detalle de `species_t`
([prueba vertical](../../guides/vertical-slice.md)).

## Objetos raros

Mejora opcional, apagada por defecto: el ajuste `rare_items` (fila «Objetos raros», «Rare items» en inglés, la última
de la pestaña Juego de las opciones del menú de pausa y de las del título, guardado en los ajustes del usuario) llega
desde `PlaySession` (`RareItemsSetting`) a `RareItems::setEnabled`. Encendido, y solo en una partida con el
contenido oculto (rulesets `oculto` u `oculto_mega`, que traen la sección `rare_items`), algunos puntos de objetos al
azar pueden dejar un objeto raro de evolución en vez del suyo
([evolution.md](../game/evolution.md#objetos-raros-de-evolución)). Apagado, o con el ruleset `original`, los objetos
del campo son los del original. Su ayuda (`pause_menu.help.rare_items`) avisa de que necesita el contenido oculto.

## Recogidas diarias del suelo

Una mejora del motor, encendida por defecto: en el original los scripts de cabecera del mapa ponen de nuevo los
objetos del suelo en cada carga, así que salir y volver a entrar los multiplicaba. La sección `daily_pickups` (esquema
`ruleset_daily_pickups`, en el ruleset `original` con `once_per_day: true`, así que la tienen todos los rulesets base)
hace que cada punto del suelo dé su objeto una vez por día del juego; un ruleset que pone `once_per_day: false`
devuelve el comportamiento del original:

```yaml
# rules/<id>/daily_pickups.yaml
once_per_day: true          # los objetos del suelo de los scripts
maps:                       # puntos que añade un paquete, opcional
  algun_mapa:
    - { cell: [12, 7], item: algun_objeto }
```

`DailyPickups` (un sistema de la sesión) guarda los puntos recogidos hoy, como `mapa@columna,fila` y el día, en su
propia sección de guardado `daily_pickups`; una partida guardada de antes empieza sin ninguno, y solo se escriben los
de hoy. Con `once_per_day`, `FieldItemsAdapter::spawnItem` deja fuera el objeto de un script en un punto recogido hoy,
y `FieldItemPickups::pickUp` marca el punto cuando el jugador lo coge (lo que suelta un enemigo vencido nunca es un
punto). Los puntos de un paquete aparecen al cargar el mapa (`FieldItemsAdapter::loadMap`, tras los objetos raros),
también una vez al día, diga lo que diga `once_per_day`. Al día siguiente del juego cada punto vuelve a dar. Pruebas:
`DailyPickupsTests.cpp`.

## Probabilidad de los raros errantes

Una mejora opcional, 10 % por defecto, de una propuesta de la comunidad: en el original los raros errantes salen tan
poco que los jugadores pasan horas entrando y saliendo de sus mapas. El ajuste `roaming_rare_chance` (fila "Raros
errantes", "Roaming rares" en inglés, pestaña Juego de las opciones del menú de pausa y de las del título, valores
`original`, `percent_5`, `percent_10`, `percent_25` y `percent_50`, guardado en los ajustes del usuario) llega a
`session::StoryRoamingRares::setChance` desde `PlaySession::applyPlayOptions` (`rule_options.hpp`:
`roamingRareStep`, `roamingRarePercent`). Clásico Mejorado lo fija en `original` (`modes/classic/mode.yaml`); Folder
Mode lo deja al jugador.

**La regla del original.** Cada raro errante lo coloca la sección MAPHEAD de su mapa (script 0), que corre en cada
entrada al mapa: `store_random` (`script_interp.c: scriptInstruction10to27`, `SCRIPT_OP_STORE_RANDOM`) escribe
`randomLimit(100)` (`math.c`: `(100 * rand()) >> 15`) en una variable, y la sección coloca al raro cuando vale 2 o
menos: 984 de las 32768 tiradas de `rand()`, un 3,0 %. No hay condición de hora, día ni etapa de la historia aparte del
trigger de "ya se unió" del propio raro, y no hay otros raros errantes: las demás tiradas de MAPHEAD colocan a vecinos
de la ciudad después de unirse (Piximon 2 de 10, MetalMamemon 1 de 8 en sus sitios del pueblo) o a personajes comunes
(Otamamon 1 de 3).

| Raro | Mapa | Sección MAPHEAD | Tirada | Lo coloca si | Notas |
|---|---|---|---|---|---|
| Piximon | trop01 (Jungla Tropical) | 0x0C | `store_random(100, 99)` | variable 100 ≤ 2 | Solo tira mientras el trigger 255 (unido) está apagado: una vez unido, la entrada no tira nada |
| Mamemon | miha01 (llanura del Monte Panorama) | 0x13 | `store_random(100, 99)` | variable 100 ≤ 2 y trigger 213 apagado | Siempre tira; si no, salen tres Tutimon (81) |
| MetalMamemon | fact02 (Ciudad Factorial) | 0x99 | `store_random(110, 99)` | variable 110 ≤ 2 y trigger 227 apagado | Siempre tira; si no, los guardias de día (7 a 18 h) o los de noche |

**La mejora.** Las tiradas son datos: la lista `roaming_rares` de la sección de historia del ruleset
(`rules/original/story.yaml`, esquema `ruleset_story`), cada una `{script, section, variable, highest, hits_at_most}`,
así que un mod añade las suyas. `StoryOrders::storeRandom` pregunta a un `StoryRollPort` en cada tirada; el del
adaptador solo responde si se eligió un paso distinto de `original`, la sección en curso
(`StoryRunner::sections().running()`, la última) está en la lista y coinciden la variable y el máximo. Entonces
`game::story::tunedRollValue` convierte la misma tirada única en el valor: un acierto (0 a `hits_at_most`) para las
`percent * 32768 / 100` tiradas más bajas y un fallo (por encima, hasta 99) para el resto, repartidos por igual. Solo
cambia la probabilidad: las condiciones propias de la sección (el trigger de unido, la hora) siguen decidiendo, y la
variable sigue tomando un valor de 0 a 99.

- **Original** es el camino del original sin tocar: el puerto no responde, `(100 * r) >> 15`, así que las semillas
  vanilla y la comparación con el oráculo no cambian.
- **RNG.** Todos los pasos tiran una vez por tirada, como el original, así que todas las tiradas posteriores de la
  sesión (el combate, el cuidado, el mapa siguiente) reciben los mismos números sea cual sea el paso. El mapa de Piximon
  sigue sin tirar nada una vez que se unió.
- **Cooperativo.** Cada juego corre sus propias entradas de mapa con el aleatorio de su sesión y su propio ajuste, igual
  que ya tira los demás dados de entrada del original (los visitantes de File City); los raros no son apariciones
  compartidas. Un raro que se une pone su trigger en el mundo compartido, así que se va de los mapas de los demás juegos
  ([multijugador](../../architecture/multiplayer.md), `CoopNpcPresence`). El versus no tiene campo.

Tests: "without a tuned roll store_random is the original's…", "a tuned roll hits its chance in 100 of the draws with
the same single draw", "a tuned roll hits about its chance over many seeded draws" y "a tuned roll's hits stay at
hits_at_most or less…" (`story_orders_tests.cpp`); "a roaming rare's tuned chance places it about that often, with the
original's draws" y "the tuned chance leaves the original's conditions and other rolls alone"
(`StoryAdapterRulesTests.cpp`); "the roaming rares appear 10% of the time by default and as the original in Classic"
(`mode_options_tests.cpp`).

## Combates rápidos

Mejora opcional, apagada por defecto: el ajuste `battle_speed` (fila «Combates rápidos», «Quick battles» en inglés, de
la pestaña Juego de las opciones del menú de pausa y de las del título, guardado en los ajustes del usuario) tiene tres
valores: `normal` (el original), `key` (cada combate empieza a su velocidad y la acción `battle_speed`, `R` o el
gatillo derecho del mando, pone y quita el doble) y `fast` (empieza al doble y la misma tecla lo quita). Lo lleva
`BattleSpeedChanger` (`battle_speed.hpp`) en `FrameTiming` del bucle (`loop/FrameTiming.cpp`).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Velocidad del combate | Un tick de la lógica por fotograma del bucle (`battle_main.c: BTL_battleTickFrame`); el reloj del juego está parado durante el combate | Con el doble puesto, cada tick del reloj corre dos ticks del combate (`ticksPerTick`), y lo que se dibuja entre ticks avanza igual. Cada tick es el del original: daño, IA, ganancias y tiempo de juego no cambian; solo se espera la mitad. El sonido y el tiempo de partida (`countPlayTime`) siguen el reloj real | «fast runs a fight at two ticks a frame, never the field, and the key switches it off» (`battle_speed_tests.cpp`) | Mejora (opción) |
| Momentos de reacción | El jugador carga el golpe final pulsando (`command_menu.c: BTL_tickFinisherChargeup`), revive al compañero caído antes de que acabe la cuenta (`BTL_tickDeathCountdown`) y lanza objetos con la bolsa abierta | Mientras se carga el golpe final, corre la cuenta del compañero caído, la bolsa está abierta o hay un objeto en la mano o en el aire, el combate va a la velocidad del original (`BattleScreen::reacting`), así el doble nunca quita tiempo para reaccionar | «a fight waits at the original's speed while the player has to react» | Mejora (opción) |
| Indicador | — | Con el doble puesto, el documento de combate muestra «x2» abajo a la derecha (`battle.fast`) | en vivo | Mejora (opción) |
| Campo, menús y escenas | — | Solo el combate (de su inicio a su caja final, `BattleScreen::fighting`) va al doble; el campo, los menús, las escenas y los torneos fuera del combate van a su velocidad | «fast runs a fight at two ticks a frame, never the field…» | Mejora (opción) |

## Velocidad del juego

Una mejora opcional, x1 por defecto: el ajuste `game_speed` (fila "Velocidad del juego" de la pestaña Juego de las
opciones, también en el título, guardado en los ajustes del usuario) tiene tres valores, `x1` (el original), `x2` y
`x4`. Lo lleva `GameSpeedChanger` (`GameSpeed.hpp`) en el `FrameTiming` del bucle: mientras corre una partida, cada
tick del reloj ejecuta esa cantidad de ticks del juego, así que todo va más rápido, el campo, los menús, las escenas,
los combates y la hora del día, como el avance rápido de un emulador. Cada tick es el del original, así que los
resultados no cambian. El sonido y el tiempo de juego siguen el reloj real. Se suma a los
[combates rápidos](#combates-rápidos) (x4 y un combate rápido corren ocho ticks por imagen); los momentos de reacción
de un combate (`BattleScreen::reacting`) y una partida cooperativa, que comparte el reloj de la sala, se quedan en x1,
igual que el título y sus menús. Si una imagen no alcanza para los ticks, el bucle los descarta como siempre
([Ritmo del bucle](#ritmo-del-bucle)), así que una máquina lenta solo acelera menos. Pruebas: `GameSpeedTests.cpp`.

## Pausa automática

Una mejora opcional, desactivada por defecto: el ajuste `auto_pause` (fila "Pausa automática" de la pestaña Juego de
las opciones, guardado en los ajustes del usuario). El original no tiene ventana, y dwe sigue corriendo detrás de
otras ventanas, música incluida ([audio](../../architecture/audio.md)). Con la opción, cuando la ventana pierde el
foco (`platform::FocusLost`, el foco perdido de SDL) el siguiente tick abre la caja de pausa de Start como si se
pulsara P (Start en el mando) (`PauseBox::focusLost`), donde esa pausa está permitida (no en el título, sobre un
vídeo, una caja de nombre o un fundido). Nunca termina una pausa: al volver, el jugador pulsa P o Esc (Start o Select en
el mando), que el recuadro nombra. Si el jugador cambia de dispositivo con el juego en pausa, el recuadro nombra las del
nuevo. Pruebas: `pause_box_tests.cpp` ("losing the focus…", "the options' key ends a pause…") y
`prompt_glyphs_tests.cpp` ("the pause box always names…").

## Bits de combate

Una mejora activada por defecto: el ajuste `battle_bits` (fila "Bits de combate" de la pestaña Juego de las
opciones, guardado en los ajustes del usuario): x1, x2, x3 o x5, **x3** si no se eligió (también con ajustes
antiguos). x1 paga los bits del original. Los bits de un combate ganado son los bits de los enemigos × el
`won_bits.percent` del ruleset / 100 × el multiplicador ([combate](../game/battle.md), «Bits de combate»); el tope
de dinero de la bolsa sigue aplicando. `BattleRewardOptions` guarda el ajuste y `BattleFighters::setBitsMultiplier`
lo pasa a cada combate. Classic Enhanced lo fija en x1. Pruebas: `BattleRewardOptionsTests.cpp`, `ExtrasTests.cpp` ("the battle bits option…").

## Capturas de pantalla

Una mejora sin opción (el original no tiene; dwe solo capturaba dentro de los informes de F12): la acción `screenshot`,
F8 o Impr Pant donde el escritorio se la deja al juego, guarda la siguiente imagen dibujada como PNG en la carpeta
`screenshots` de la carpeta de datos del usuario (`~/.local/share/dwe/screenshots` en Linux, `%APPDATA%` en Windows), con
el nombre `dwe-AAAAMMDD-HHMMSS.png` (`-2`, `-3`… para varias en el mismo segundo). Funciona en cualquier sitio, el título
y los menús incluidos. Cuando el archivo está escrito, el documento `screenshot_notice` muestra una tarjeta pequeña
arriba a la derecha durante tres segundos, "Captura guardada" y el nombre del archivo (o "No se guardó la captura" si no
se pudo escribir; el log dice por qué), así que la tarjeta nunca sale en la imagen. Cada skin le da el estilo de sus
otros avisos. El código es `ScreenshotTaker` (`ScreenshotTaker.hpp`, `UiFrame::screenshot`); prueba:
`ScreenshotTakerTests.cpp`.

## Vida de los rivales

Mejora opcional, apagada por defecto: el ajuste `enemy_hp_bars` (fila «Vida de los rivales», «Enemy life bars» en
inglés, de la pestaña Juego de las opciones del menú de pausa y de las del título, guardado en los ajustes del usuario)
llega desde `PlaySession` (`EnemyHpBarsSetting`) a `BattleScreen::setEnemyHpBars`; la regla es
`screens::enemyHpBarShown` (`enemy_hp_bars.hpp`).

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Barras de los rivales en un combate salvaje | `battle_main.c: BTL_addEnemyHPBars` (solo la llama `BTL_initializeCombat`) añade el objeto que dibuja, cada fotograma, la barra de cada rival un rato después de recibir daño (`BTL_renderEnemyHPBars`, 21 fotogramas de `enemy_hp_bar_frames`) | Igual sin la opción (`Battle::hpBarShown`) | «the original's bars: a wild enemy's a while after a hit, never a cup's» (`enemy_hp_bars_tests.cpp`) | Igual |
| Barras en un combate de copa | `std_main.c: STD_initializeCombat` no añade esas barras: la copa solo tiene sus paneles fijos de los dos luchadores | Sin la opción, ninguna barra sobre el rival en la copa (antes dwe la dibujaba tras cada golpe, como en un combate salvaje) | la misma prueba | Igual |
| Con la opción | — | Una barra sobre cada rival que sigue en pie (con vida y sin caer) todo el combate, también en las copas; con el aspecto original es la barra del original con su línea, con el moderno una barra compacta con la vida en cifras (`#hp-bars.always`, ajuste `battle.hp_bars.always`) | «enemy life bars: every enemy still standing, cups too, and none once it falls» | Mejora (opción) |

## Sesiones de gimnasio

Mejora opcional, a 1 por defecto (el original): el ajuste `gym_sessions` (fila «Sesiones de gimnasio», «Gym sessions» en
inglés, de 1 a 5, en la pestaña Juego de las opciones del menú de pausa y de las del título, guardado en los ajustes del
usuario) llega a `GymBatch::setSessions`; la regla es `GymBatch` (`gym_batch.hpp`), and its box `GymBatchBox`.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Una sesión por diálogo | La máquina del curso pregunta (Normal / Ruleta / Salir) y el guion fija el curso y la ruleta (variables 254 y 246) y llama a la rutina 7 (`script_interp.c`), que corre una sola sesión; para otra hay que volver a hablar | Igual con 1 (`GymScreen::startChosen`) | «at the original's one session a course never starts again» (`gym_batch_tests.cpp`) | Igual |
| Varias sesiones seguidas | — | Con 2 a 5, cuando acaba una sesión que empezó la historia, se cierra su caja de estadísticas y el campo queda libre (sin guion, texto, menú, combate ni escena del compañero: la caca, el baño, comer, felicitar, dormir, evolución, muerte), el mismo curso vuelve a empezar con la misma ruleta, hasta completar el número (`GymScreen::continueBatch`). Cada sesión es una del original: mismas ganancias, misma hora, mismo cansancio y lo que el compañero haga después | «a batch runs its course again each time the field is idle…», «a batch waits while something holds the field» | Mejora (opción) |
| Preguntar por el compañero | — | Si entre dos sesiones el compañero enseña una necesidad (hambre, baño, sueño), la tanda lo pregunta en una caja en cuanto el campo queda libre: «Tu compañero necesita algo. ¿Seguir entrenando?», con el nombre de las necesidades y las sesiones hechas debajo, y empieza en No. No (o cancelar) acaba la tanda, para que el jugador lo atienda; Sí hace las que faltan, y por esa necesidad no se vuelve a preguntar en la tanda, aunque por otra sí. Nada empieza debajo de la pregunta. Si hay en pantalla un aviso que la taparía (el de la bolsa y la pala de la primera caca), la pregunta espera a que se vaya, como mucho 5 segundos (`GymBatchNoticeSeconds`). En cooperativo la caja solo sale en la pantalla del jugador que empezó la tanda. Antes la tanda esperaba sin decir nada a que la necesidad se fuera y, como una sesión cuesta una hora, casi siempre salía una tras la primera: parecía que la opción hacía una sola sesión (informe de un probador del 2026-12-23) | «a need between two sessions is asked about once, and training on finishes the batch», «the question waits for a free field, and seeing to the partner first ends the batch», «the question waits for the notice of the first pile, which comes up once the field is free», «a chain of notices does not hold the question back for ever, nor a stop at all», «a batch that asks stops on another map»; ruta `route-gym-batch.yaml` | Mejora (opción) |
| Cortar la tanda | — | La tanda se acaba si el jugador cancela una sesión antes del premio (cancelar durante el recuento no la corta), si cambia de mapa o si se aleja de la máquina: el primer fotograma tras cada sesión marca dónde está e irse a más de 500 unidades (5 celdas, `GymBatchLeash`) de ahí la corta. También se acaba, y lo dice en una caja con el motivo y las sesiones hechas («El entrenamiento para: tu compañero no puede seguir. Cansado. Sesiones: 2 de 5»), si el compañero está cansado, enfurruñado, herido o enfermo | «a partner that cannot train ends a batch, which knows how many sessions it ran», «a cancel or a walk away stops a batch for good», «each session marks again where the player stands»; ruta `route-gym-batch-tired.yaml` | Mejora (opción) |
| Consola | — | `gym("<curso>")` sigue corriendo una sola sesión: solo los cursos que empieza la historia van en tanda | en vivo | Mejora (opción) |

## Combates sin espera

Mejora opcional, apagada por defecto: el ajuste `quick_battle_start` (fila «Combates sin espera», «Battles without wait»
en inglés, pestaña Juego de las opciones del menú de pausa y del título, guardado en los ajustes del usuario) llega desde
`PlaySession` (`QuickBattleStartSetting`) a `BattleScreen::setQuickStart`.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Espera antes del combate | `battle_setup.c: BTL_handleBattleIntro`: 20 fotogramas de marcas de enfado y luego el rótulo, que dura 200 fotogramas o dos más desde que el domador llega a su sitio, a 20 por segundo (medido, ver [battle](../game/battle.md)): de 1,1 a 11 segundos sin poder dar órdenes | Igual sin la opción | — | Igual |
| Con la opción | — | En un combate del campo (no en las copas, que guardan su apertura) la apertura se salta el mismo fotograma en que empezaría (`BattleScreen::skipIntro`): la tira de órdenes se abre, el domador se queda donde estaba en su postura de combate con su camino guardado intacto (una huida corre por él como siempre), suena el estallido y el combate empieza. El combate en sí es el del original | en vivo | Mejora (opción) |

## Dificultad

Mejora opcional, `normal` por defecto (el original): el ajuste `difficulty` (fila «Dificultad», «Difficulty» en inglés,
valores Normal, Fácil y Difícil, pestaña Juego de las opciones del menú de pausa y del título, guardado en los ajustes del
usuario). `RuleOptions` (`rule_options.hpp`) cambia valores del ruleset de la partida con los mismos cambios que el panel
de ajuste (`RulesetStore::setValue`), así cada sistema los lee como cualquier regla; al volver a Normal cada valor vuelve
al suyo, y tras recargar o cambiar de ruleset los cambios se hacen otra vez (un valor que el panel cambió entre medias se
queda como lo dejó el panel).

Qué cambian Fácil y Difícil lo dice la sección `difficulty` del ruleset (`rules/original/difficulty.yaml`, esquema
`ruleset_difficulty`): cada nivel es una lista de cambios `{ section, path, value | percent }`, un valor YAML nuevo o un
tanto por ciento del valor del ruleset, redondeado hacia abajo. Un mod ajusta la dificultad con su propia sección. El
ruleset original:

| Qué | Normal (original) | Fácil | Difícil |
|---|---|---|---|
| Daño que hace el compañero (golpes, remates, bloqueos; también en copas) | 100 % (`battle.damage.partner_dealt_percent`) | 150 % | 95 % |
| Daño que recibe el compañero | 100 % (`battle.damage.partner_taken_percent`) | 50 % | 100 % |
| PV, ataque, inteligencia, defensa y velocidad de los enemigos | 100 % (`battle.enemy_difficulty.*_percent`) | 100 % | 110 %, 150 %, 150 %, 105 %, 115 % |
| Potencia de los remates de los enemigos | 100 % (`battle.enemy_difficulty.finisher_power_percent`) | 100 % | 150 % |
| Lo mínimo que hace un golpe enemigo al compañero, como parte del mismo golpe contra defensa 0 | 0 % (`battle.enemy_difficulty.damage_floor_percent`) | 0 % | 15 % |
| Escalón de final de juego: enemigos de más de 3500 PV, en línea recta hasta 6500 | ninguno (`battle.enemy_difficulty.late`) | ninguno | hasta 150 % de PV y un mínimo de hasta 20 % |
| Ganancias de cada sesión de entrenamiento | 100 % (`training.gain_percent`) | 150 % | 100 % |
| Tiempo para darle de comer antes del error de cuidado | 90 minutos (`care.hunger.window_minutes`) | 180 minutos | 90 minutos |
| Parte de la probabilidad de enfermar que crece con las ocasiones | 5 (`care.sickness.tries_percent`) | 2 | 5 |

Los dos porcentajes de combate y el de entrenamiento son valores nuevos del ruleset, a 100 en el original: el daño de
`attack_hits.cpp` (`damageOf`) y las ganancias de `strategies.cpp` se multiplican por ellos (redondeo hacia abajo, con
los límites de daño de siempre). Pruebas: `rule_options_tests.cpp` (los cambios de Fácil existen en el ruleset, se
aplican, se mantienen tras recargar y se deshacen).

Difícil sigue el nivel difícil del mod dw1horizon (MIT; su `apps/docs/reference/hard-difficulty.md`), con su escalón de
final de juego solo dentro de Difícil: Normal sigue siendo el original. Los números de los enemigos se aplican donde el
combate los construye (`difficultyStats`, [combate](../game/battle.md#dificultad-dificil)), en combates Clásico y Carpeta
y en copas, no en versus. Los jefes de la historia y los demás combates fijos se quedan como están
(`enemy_difficulty.fixed_fights: false`; el mod también los escala, y un mod lo consigue con esa marca). Las
recompensas y las ganancias de estadísticas se siguen leyendo de las estadísticas propias del enemigo.

Difícil y la [dificultad cooperativa](#dificultad-cooperativa) son ajustes separados que se suman: en cooperativo el
Difícil del anfitrión fija primero la base de cada enemigo y el escalado cooperativo multiplica esa base según los
ayudantes; la Dificultad de un invitado no cuenta, porque solo la partida del anfitrión corre los combates. Pruebas:
`difficulty_tests.cpp` del combate (cada estadística, los topes, el escalón tardío, el mínimo en Clásico y Carpeta,
combates fijos y jefes fotograma a fotograma, el ruleset original sin cambios) y `rule_options_tests.cpp` («the game
pack's hard makes the battle's enemies tougher…»).

## Saltar evoluciones

Mejora opcional, apagada por defecto: el ajuste `skip_evolution` (fila «Saltar evoluciones», «Skip evolutions» en
inglés, pestaña Juego, guardado en los ajustes del usuario). Con ella, confirmar o cancelar durante la escena de
evolución ([La escena de evolución](#la-escena-de-evolución)) la acaba al momento (`EvolutionScene::skip`): se repone el
campo y se dibuja la forma nueva. El resultado es el mismo: la evolución ya está hecha en el estado del compañero antes
de la escena, que solo la enseña. Sin la opción la escena del original dura sus 0x162 cuadros y no atiende botones.

## Recuentos rápidos

Mejora opcional, apagada por defecto: el ajuste `fast_tallies` (fila «Recuentos rápidos», pestaña Juego, guardado en
los ajustes del usuario). El original cuenta la caja de stats tras una sesión de entrenamiento y la caja final tras un
combate de punto en punto por fotograma después de esperar 100 fotogramas; confirmar o cancelar (Enter o Esc en el
teclado) ya suma el resto de golpe. Con la opción:

- Entrenamiento: `RuleChoices::fastTallies` cambia las reglas del gimnasio como cualquier opción de reglas:
  `count.delay_frames` al 20 % (20 fotogramas) y `count.points_per_frame` (un valor del motor, 1 en el `gym.yaml` del
  original) a 5. `StatCountup` cuenta cada fotograma hasta esos puntos del primer stat con ganancia pendiente, con el
  mismo tope.
- Combate: `ui/battle/ending/boxes.lua` lee la opción con `options.get`: una quinta parte de
  `battle.end.count_delay_frames`, cinco puntos de un stat por fotograma y los bits en 20 fotogramas como mucho.
- Las dos cajas muestran la tecla que salta el recuento mientras corre (`common.skip_count`, el aviso de confirmar).

Las ganancias son las mismas: la sesión o el combate ya las dio, las cajas solo las muestran. Pruebas:
`StatsBoxTests.cpp` («points_per_frame counts several points a frame, capped») y `rule_options_tests.cpp`
(«fast_tallies shortens the gym count's wait…»).

## Encuadrar compañeros grandes

Mejora opcional, apagada por defecto: el ajuste `frame_tall_partner` (fila «Encuadrar compañeros grandes», pestaña
Juego, guardado en los ajustes del usuario; `FieldCamera::setFrameTallPartner`). La cámara del campo del original solo
sigue al jugador (`FieldCameraFollow`), así que un compañero muy alto puede quedar medio fuera de la pantalla. Con la
opción, mientras la cámara sigue al jugador y ningún script la mueve, `FieldCamera::followPixel` proyecta sobre el fondo
los pies y la cabeza del compañero (la `height` de su especie por la escala con que se dibuja). Con un compañero de más
de 450 unidades desplaza el foco hacia el centro de la caja que forman el jugador y el compañero (`framingTarget`), como
mucho 24 píxeles a los lados, 64 hacia arriba y 24 hacia abajo desde el jugador, así el jugador nunca sale de la
pantalla. El desplazamiento avanza 3 píxeles por tick del original (60 por segundo) en cada eje y se asienta
(`PartnerFraming`); se queda quieto mientras la cámara está retenida (un combate, un cambio de mapa) y vuelve al jugador
cuando el compañero vuelve a ser pequeño o se apaga la opción. El movimiento que sigue la cámara es el del jugador, como
antes: el desplazamiento solo se suma. Pruebas: `CameraFollowTests.cpp` («a tall partner's framing…»).


## Caminar como Rookie

Una mejora opcional, desactivada por defecto (el dueño la pidió apagada): el ajuste `walk_as_rookie` (fila "Caminar como
Rookie", pestaña Juego, guardado en los ajustes del usuario; `WalkAsRookie`, `WalkAsRookie.hpp`). Con ella, un
compañero más allá de Rookie camina por el campo dibujado como el Rookie que fue en esta vida: el último Rookie de las
formas por las que pasó (`PartnerRewind::line`, que toda partida registra para el
[retroceso](#retroceder-y-el-rito-del-regreso) de la máquina de guardado). Su forma real vuelve para un combate
(`BattleScreen::active`), una evolución, la escena de muerte, el gimnasio, la pesca y el curling, y siempre en una
partida cooperativa. Solo cambia el dibujo (`SpeciesModels::showPartnerSpecies`): stats, técnicas, cuidados y la partida
guardada son los de la forma real. Un compañero cuya línea no tiene Rookie (una partida de antes de que se registrara la
línea, o uno renacido que aún no creció) camina como sí mismo.

Diferencias con el mod que la inspiró: el cambio es inmediato, sin efecto propio (el campo muestra el nuevo modelo en la
siguiente imagen), y las formas que el mod deja visibles a propósito (sus formas de castigo) caminan como su Rookie como
cualquier otra. Prueba: `WalkAsRookieTests.cpp`.
## Efectos de stream

Un extra opcional para quien hace streams, apagado por defecto: el ajuste `stream_effects` (fila "Efectos de stream"
de la pestaña Juego de las opciones). Mientras está encendido y se juega una partida, los espectadores de un stream
votan pequeños efectos para el compañero, o pagan por uno, y el juego muestra la votación en una tira arriba a la
izquierda (el documento `stream_notice`, con un aspecto en cada skin; con un menú abierto se oculta y la votación espera, así ninguna acaba sin verse). El juego no abre ninguna conexión de red ni
guarda cuentas ni claves: la entrada es el propio bot de chat del streamer (cualquier herramienta que pueda añadir una
línea a un archivo, con las credenciales del propio streamer).

- **Carpeta.** `stream/` en la carpeta de datos del usuario del juego (junto a `screenshots/`). El juego crea
  `inbox.txt` y escribe allí `overlay.html`, `overlay.json` (el estado de la votación, dos veces por segundo como
  mucho) y `overlay.txt`.
- **Bandeja.** Una línea cada cosa: `vote <espectador> <número o id del efecto>`, `donate <espectador> <cantidad>
  [id del efecto]` y `trigger <espectador> <id del efecto>` (una recompensa del canal). Solo cuentan las líneas
  añadidas después de encender la opción; un archivo que se acorta se vuelve a leer desde el principio. Cada
  espectador vota una vez por votación; los nombres pierden `|` y los caracteres de control y se cortan a 24 bytes.
- **Efectos.** Datos del pack, `stream/effects.yaml` (esquema `stream_effects`): `vote_seconds` (60), `choices` (3)
  y `effects`, cada uno con `id`, el `name` del overlay, `lines` de consola (solo `partner_set`, `sleep`, `toilet`,
  `give_item`, `clock_speed` y `scold`, con un argumento simple; lo demás se rechaza al leer el archivo y otra vez
  antes de ejecutarlo), líneas `undo` opcionales que corren tras `seconds`, un `cooldown` (120 s) y la `donation` que
  lo dispara al momento (sin ella, las donaciones no lo eligen). Las pantallas del juego nombran un efecto con el
  texto `stream_effects.<id>`. El pack del juego trae ánimo, mal humor, segundo aire, agotado, la naturaleza llama,
  hora de la siesta y un reloj rápido de 30 segundos.
- **Rondas.** Cada votación ofrece los siguientes efectos que no se están enfriando; al terminar se dispara el más
  votado (ninguno sin votos). Una pausa, una película o una pregunta detienen la ronda y la bandeja; fuera de una
  partida y en un mundo cooperativo compartido la bandeja se lee y se descarta. Apagar la opción ejecuta las líneas
  `undo` pendientes.
- **Overlay.** En OBS, añade una fuente Navegador con "Archivo local" apuntando a `overlay.html` (lee `overlay.json`
  cada segundo), o una fuente de Texto que lea `overlay.txt`.
- **Código.** `stream/StreamEffects.hpp` (catálogo, líneas de la bandeja, `StreamRound`), `stream/StreamInbox.hpp` y
  `stream/StreamDirector.hpp` (archivos, líneas de consola, tira), llamados desde `UiFrame`. Pruebas:
  `StreamEffectsTests.cpp`.

## Mejoras de evolución

Tres mejoras opcionales adaptadas de los cambios de evolución de dw1horizon (MIT, con su crédito en los avisos de
terceros del paquete); el original no tiene ninguna.

**Mantener para cancelar** (`hold_to_cancel_evolution`, fila «Mantener cancelar para no evolucionar» de [más
opciones](#mas-opciones) del menú de desarrollo, encendida por defecto). Una evolución que eligieron las horas
(`EvolutionReason::Normal`, con la de respaldo del novato) la retiene `session::EvolutionAdapter` en vez de aplicarla:
la escena empieza con la forma vieja y la evolución se aplica cuando se cierra la ventana de cancelar (el acercamiento
de la cámara y el estallido hasta `grow.from`, cuadro 0xCC), o cuando la escena acaba o se salta. Al aplicarla se
reparten al momento los eventos del compañero (`EvolutionActions::commitHeld`) y la escena toma como suyo el `Evolved`
que sigue, así que una evolución retenida reproduce una sola escena, nunca una segunda de la forma nueva a sí misma.
Mantener cancelar (Ctrl o Retroceso en el teclado, el botón Este del mando) 20 cuadros de la escena (cerca de 1 s; se
vacía al doble de rápido al soltar) funde a negro en 16 cuadros y acaba la escena: el compañero se queda como estaba y
la comprobación de las horas espera a que duerma (`PartnerEvent::Slept`, un despertar o un renacer), así que puede
evolucionar tras su próximo sueño. Las evoluciones de la historia, de objeto, de la hora del elogio y del virus se
aplican al momento y no se pueden detener. Cada escena empieza con el estado de cancelar a cero, así que un cancelar
nunca deja atascada la siguiente. El documento `evolution_notice` muestra el aviso con la barra del mantenido.
Mientras la escena se puede detener, cancelar solo mantiene y `skip_evolution` responde a confirmar. Apagada en
cooperativo. Pruebas: `EvolutionHoldTests.cpp` («hold to cancel: …»).

**Info del tiempo de evolución** (`evolution_timer_info`, fila «Info del tiempo de evolución», encendida por defecto).
La página del compañero muestra las horas que faltan para la comprobación de su nivel (`partner.evolution.hours_left`,
`screens::evolutionHoursLeft`, nunca bajo 0: «Ya toca» cuando ya toca, nunca «0+») en vez del contador, y su vida en
rojo cuando es corta (`partner.life_short`, `screens::lifeIsShort`: 24 horas o menos, o menos de las horas que aún
espera la evolución, la regla de dw1horizon). En el campo un aviso lo dice una vez por día de juego (`LifeWarning`,
`evolution_notice.life`, 4 s). Pruebas: `partner_status_view_tests.cpp` («evolution timer info: …»),
`evolution_notice_tests.cpp`.

**Evolución elegible al azar** (`random_eligible_evolution`, fila «Evolución al azar entre las válidas», apagada por defecto). La
opción cambia `evolution.selection` del ruleset a `random_eligible` (`RandomEligibleSelection`): donde el original se
queda con la mejor media entre los destinos que cumplen, sortea uno con los números aleatorios de la sesión (se guardan
con la partida, así que al recargar sale el mismo). Los destinos que cumplen se toman en el orden del árbol, cada uno
puntuado contra el último tomado; con uno solo no se sortea, la vista previa de los requisitos muestra el primero, y la
forma fija del bebé y las evoluciones especiales no cambian. Pruebas: `selection_tests.cpp` («random_eligible: …»),
`rule_options_tests.cpp`.

## Cancelar cierra elecciones

Un fallo del original que dwe corrige siempre: en 23 de las 330 elecciones el cancel sigue en el código de la primera
opción (en la venta del manual de entrenamiento, cancelar compra). dwe cierra la elección.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Cancelar una elección con marca de fin | `script_interp.c: tickSelectionDialogue`: el cancel sigue tras la marca `0x12 0x00` que cierra la elección | Igual: el brazo `else` de `story.set_selection` es el código tras la marca | `lua_emitter_tests.cpp` | Igual |
| Cancelar una elección sin marca | 23 de las 330 elecciones no la tienen: el cancel sigue en el código que va detrás, el de la primera opción | dwx escribe al principio del brazo de cancelar de esas elecciones `if story.cancel_closes_choice() then return ENDED end` (`CancelGuard`, ver [guiones](../../formats/scripts.md)), que siempre es cierto: el guion acaba ahí y la elección solo se cierra | «a selection without its end marker asks before its cancel arm, and reads back so» | Corregido |

Necesita contenido extraído con `ExtractorVersion` 13 o posterior (módulos `-- dwx lua 4`): la partida vuelve a leer el
disco del jugador sola cuando su contenido es de otra versión. Un contenido más viejo (`-- dwx lua 3`) sigue cargando y
se juega como el original.

## Opciones de reglas

Mejora opcional, apagada por defecto: una fila de la pestaña Juego, guardada en los ajustes del usuario, que apaga una
regla del ruleset de la partida con `RuleOptions`, igual que la dificultad. Los fallos del original que versiones
anteriores ofrecían aquí como opciones (probabilidad de enfermar, media de evolución, olvido de técnicas, existencias de
cartas) ahora se corrigen siempre: ver [compañero](../game/partner.md), [evolución](../game/evolution.md) y
[sesión](session.md). Los ajustes guardados que aún tienen esas claves cargan como antes y las pierden al guardar.

| Fila | Ajuste | Valor que apaga | Original |
|---|---|---|---|
| Elegir el huevo al perder las vidas («Choose the egg after losing all lives») | `choose_egg_after_lives_lost` | `life.rebirth.random_egg_without_lives` | Sin vidas, la sección 0x49 del script 212 no abre la caja y `DOOA_getSequenceState` sortea el huevo (`rand() % 4`). Con la opción la caja se abre antes del renacer y cuenta el huevo elegido; el resto de la sección no cambia |

Prueba: `rule_options_tests.cpp`, `UserSettingsTests.cpp` (`settings of the removed bug-fix options…`).

## Hablar desde más lejos

Un probador no podía hablar con un personaje estando a su lado. Medido en el original (`tamer.c: checkMapInteraction`,
`map.c: entityCheckCollision`, `entityCheckEntityCollision`, `isRectInRect`, `entityIsInEntity`) y comparado con
`game::field::FieldNpcs::touchFromPlayer`: dwe hace lo mismo, así que no es un fallo.

| Qué | Original | dwe | Estado |
|---|---|---|---|
| Qué se compara | El cuadrado del jugador (medio lado = su radio, el `radius` de su especie en la tabla del original, 100) contra el del NPC (el radio de su especie), centrados en sus posiciones; sin cono de ángulo: cuenta cualquier lado que toque, bordes incluidos | Igual (`touchFromPlayer`, `npc.half`, `player.radius`) | Igual |
| Alcance al confirmar | Solo parado (`animId == 0`) y con confirmar recién pulsado: el cuadrado crece 50 hacia los lados a los que mira (`rotation` en (0, 0x800) a −x, en (0x800, 0x1000) a +x, < 0x400 o > 0xC00 a −z, en (0x400, 0xC00) a +z; en diagonal, en los dos ejes) | Igual (`talk_reach: 50` de `field/rules.yaml`, por el vector hacia el que mira) | Igual |
| Andando | Sin alcance: cuenta el cuadrado un paso de su animación por delante | Igual (`ahead` en `Field::touchNpcs`) | Igual |
| Varios NPC | El primero de la tabla que toca | Igual | Igual |
| Carteles | Las casillas de confirmar (80–109) solo bajo la posición del jugador (`getTileTrigger`) | Igual (`Field::checkConfirm`) | Igual |
| NPC y casilla a la vez | Primero el NPC: `callScriptSection` pone `IS_SCRIPT_PAUSED` a 0 y la casilla de ese fotograma se pierde, aunque la sección del NPC esté vacía | Igual (`Field::touchNpcs` antes de `checkConfirm`) | Igual |

Así, de lado o de espaldas a un NPC, a menos de un paso pero sin tocarlo, el original tampoco habla: el choque de
andar para al jugador hasta un paso antes (corriendo, 870 / 20 = 43,5 unidades).

Mejora opcional, encendida por defecto: el ajuste `generous_talk` (fila «Hablar desde más lejos» de [más
opciones](#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario) llega a
`game::field::Field::setGenerousTalk`. Con ella, al confirmar (parado o andando) el cuadrado del jugador crece 45 por
todos los lados (`GenerousTalkAround`: más que el paso de 43,5 que el choque puede dejar, así que pegado a un NPC se
habla mire hacia donde mire) y 100 hacia donde mira en vez de 50 (`GenerousTalkAhead`, el doble del original); y si la
casilla del jugador no es de confirmar, mira la casilla de 100 unidades por delante (`GenerousSignAhead`, una casilla:
el cartel que tiene delante). Pruebas: «a confirm talks to an NPC the player's square reaches, 50 further the way it
faces» y «with the generous talk range a confirm reads the sign's cell in front of the player» (`NpcTalkTests.cpp`).

La mejora solo alcanza lo que el original no: primero el NPC al alcance del original, luego la casilla de confirmar bajo
el jugador, luego la de delante y al final los NPC que solo el alcance amplio toca (`Field::touchNpcs`,
`Field::confirmCell`). Un probador no podía hablar con el NPC grande de la Región Glacial Antigua (koda02, radio 400 en
x 1439, z −2237: su cuadrado empieza en x 1039) con la mejora puesta: lo que dice está en las casillas de confirmar 82
de su lado (filas 73–77, columnas 57–64; sección 0x52) y su propia sección de hablar (7) está vacía. Medido en el
original mirando hacia él: desde x 850, z −2450 (850 + 100 + 50 = 1000, no llega a 1039) sale el diálogo (sección 0x52);
desde x 900 la confirmación va al NPC (sección 7) y no sale nada. Antes, con la mejora, el cuadrado ampliado (850 + 245)
tocaba al NPC desde casi todas esas casillas y se las quitaba. Prueba: «the generous talk range leaves a large NPC's
confirm cell to the player standing on it». El mismo caso de NPC junto a casillas de confirmar se da en los mostradores
de tiendas y en otros mapas (67 NPC en 45 mapas tienen una casilla de confirmar al alcance de la mejora); en todos, con
la mejora, la casilla bajo el jugador gana como en el original.

## Salas en línea

«Aventura en línea» en el menú del título abre el menú **Aventura en línea** (`ui/online_hub`): Cooperativo (Buscar
salas), Perfil y Volver (los combates entre dos jugadores tienen su propia entrada en el menú del título), sobre una ficha con el nombre en línea, el icono y el récord de versus del jugador.
Cooperativo lleva a **Buscar salas** (`ui/online_rooms`) y desde ahí a la **Sala** (`ui/online_room`). Cada una es un
documento propio que solo lee por el espacio `online` de la API de la interfaz
([API de la interfaz](../../modding/ui-api.md)), con un aspecto propio en cada skin; el lobby cooperativo que vivía
dentro del menú principal es ahora estas pantallas.

- **Perfil** (`ui/online_profile`): el nombre en línea (se escribe en el sitio; Intro o confirmar del mando lo guarda,
  cancelar borra una letra y con el campo vacío termina la edición), el icono de una lista fija (huevo, dispositivo, corona,
  espadas, árbol, pesa; izquierda y derecha lo eligen), la conexión (Directa, o Solo por relevo: confirmar, izquierda o
  derecha la cambian) y el récord de versus (victorias y derrotas). `OnlineProfile` (`online/rooms/OnlineProfile.hpp`)
  lo guarda en los ajustes del juego (`settings.yaml`, `online_relay_only` para la conexión), no en la partida, y su
  nombre es el del jugador en todas las salas (12 letras como mucho; hasta que se escribe uno, el
  `online.profile.default_name` del idioma, «Jugador» en español). Solo por relevo conecta las salas cooperativas y de
  versus solo por el relevo (TURN) del servidor de señalización, así el otro jugador nunca sabe la dirección de esta
  máquina; un servidor sin relevo hace fallar esa sala con «sin relevo».
- **Conectando y errores** (`ui/online_status`): mientras se crea una sala o se entra en ella la pantalla lo dice con
  puntos que se mueven y ofrece Cancelar; si falla, dice por qué con palabras (no se llega al servidor, la sala está
  llena, el código no existe...) con Reintentar (`online.retry` pide la misma sala otra vez) y Volver.

- **Buscar salas**: las salas públicas (nombre, modo, jugadores sobre plazas, barras de ping; una sala llena se ve pero
  no se puede elegir), cinco filas con flechas de desplazamiento, el filtro «Buscar sala», «Entrar por código» para
  salas privadas y amigos, «Crear sala» (pregunta Pública, en la lista, o Privada, solo por código; Pública primero) y
  «Buscar partida» (entra en la primera sala abierta de un modo que el juego puede jugar, o propone crear una pública).
  Avisos de teclas: Aceptar, Volver, Actualizar (`tab_next`), Buscar partida (`tab_previous`). Los campos de texto
  toman el teclado mientras se editan; con mando, arriba y abajo cambian la letra del código.
- **Sala**: la ficha de la sala (escena, nombre, código, anfitrión, modo, estado, jugadores, pública o privada), la
  lista de modos para el anfitrión (Campaña es cooperativo, Batalla es versus; Entrenamiento y Libre dicen que aún no
  están) o el modo elegido para un invitado, los jugadores (hasta cuatro) con la corona del anfitrión y las marcas de
  listo de los invitados, Iniciar (anfitrión) o Listo (invitado), el chip del código en los dos, Salir de la sala y un
  aviso de lo que pasa ahora. El anfitrión no tiene marca de listo: es quien inicia. Cancelar va primero a Salir de la
  sala, así un cancelar sin querer no deja la sala.

`OnlineRooms` (`online/rooms/OnlineRooms.hpp`) publica los ajustes `online.*` y recibe los pasos de las pantallas. Dos
costuras separan la parte de red: `RoomDirectory` lista las salas públicas y `RoomBackend` abre, une y lleva la sala.
Los pasos de la sala son los comandos del propio lobby cooperativo (`coop_host` con pública o privada, `coop_join` con
código, `coop_ready`, `coop_start`), que `CoopRoomBackend` (`online/rooms/OnlineCoopRoom.hpp`) pasa a `CoopScreen`;
`online_leave` corta el enlace (el `coop_close` del lobby conserva un compañero conectado para elegir partida).
`RoomListing` lleva los campos del listado del directorio (id de sala, código, nombre, mensaje, nombre del anfitrión,
modo, jugadores, plazas, creación y estado waiting, full o starting) más el ping, que el directorio aún no manda.

La fase de la sala es un `net::RoomSession` (`RoomSession.hpp`): Connecting, Open (el anfitrión tiene su
código), Connected (llegó el otro jugador), Ready, Playing y Closed. Sigue al enlace, y el lobby dice el resto: la marca
de listo del invitado (o quitarla) la pone en Ready, el inicio del anfitrión y la llegada del invitado al mundo del
anfitrión la ponen en Playing, salir o un fallo la cierran con el error. `CoopConnection` la lleva y la pantalla de Sala
enseña su fase tal cual. El anfitrión de una sala pública avisa al directorio de cada paso (`ready`, `playing`,
`closed`, con el token de la sala), así la lista enseña la sala llena y la quita cuando juega; un aviso que falla queda
en el registro y la entrada caduca en el servidor. El nombre del anfitrión llega al invitado al final de la bienvenida
cooperativa, así la Sala y la etiqueta del invitado lo enseñan (un anfitrión antiguo no lo manda: «Anfitrión»).
`VersusFlow` también lleva una sesión de sala, del código al final de la serie.

Con un servidor de señalización configurado, `SignalRoomDirectory` (`online/rooms/OnlineSignalDirectory.hpp`) pregunta
primero al servidor qué sabe hacer (`/v1/info`; uno sin salas públicas deja la lista sin servicio) y luego lista las
salas públicas de la clave de compatibilidad de este juego (`/v1/rooms?compat=`, de la versión del juego del protocolo
cooperativo y la suma del contenido: `net::compatKey`). Una sala creada como Pública se abre con `public=1` y el nombre,
icono, clave y modo del anfitrión, para que salga en esa lista; a una Privada solo se llega por su código. Las salas que
ya juegan no salen, y una lista actualizada demasiadas veces lo dice (`list_limit`). Sin servidor, la lista lo dice y
remite al código. El servidor no manda ping, así que una sala de la lista no muestra barras de ping. Una sala
cooperativa admite al anfitrión y un invitado, así que sus salas dicen 2 plazas y solo Campaña se puede jugar. Con las
herramientas de desarrollo (o `--online-sample`), la tecla del menú cambia a la fuente de ejemplo (`SampleDirectory`,
`SampleRoomBackend`): siete salas de ejemplo de hasta cuatro jugadores y una sala propia a la que entran dos invitados
de ejemplo que se ponen listos, marcadas «Datos de ejemplo» en pantalla; nunca inicia una partida. Tests:
`apps/game/tests/online_rooms_tests.cpp`, `apps/game/tests/online_profile_tests.cpp`,
`packages/engine/ui_rmlui/tests/Online*ScreensTests.cpp`.

### En la partida cooperativa

`CoopHud` (`coop/hud/CoopHud.hpp`) enseña el documento `coop_hud`, con un estilo propio que no cambia con el aspecto,
mientras tiene algo que enseñar:

- **Etiqueta con el nombre**: el nombre del otro jugador flota sobre su cabeza mientras el campo corre (se oculta con
  los paneles del HUD en menús, charlas y combates, y fuera de la ventana). Es el nombre en línea del otro jugador: el
  del invitado por el `Hello` del enlace cooperativo, el del anfitrión por su `Welcome`; sin uno, «Invitado 1» en el
  anfitrión y «Anfitrión» en el invitado. `FieldScene::coopPeerHeadInWindow` proyecta el personaje del invitado
  (anfitrión) o el anfitrión presentado (invitado) con la cámara del mapa.
- **«`<nombre>` se desconectó.»**: cuando el enlace del invitado se cierra durante la partida, el anfitrión ve este aviso
  unos segundos y la etiqueta se va; el hueco del invitado se queda para que vuelva a conectarse.
- **El anfitrión se fue**: cuando el enlace del anfitrión se cierra durante la partida, la partida del invitado acaba
  (era el mundo del anfitrión), vuelve el menú principal y encima sale el aviso «El anfitrión cerró la sala. Volviste
  al menú.».

La sincronía de pares del co-op (`net/CoopPeerSync.cpp`) engancha los dos donde suelta el puente de juego (`coopLinkLoss`). Tests:
`apps/game/tests/coop_hud_tests.cpp`.

**Combates juntos** ([multijugador, §6.1](../../architecture/multiplayer.md)): `CoopBattlesGateway` (`coop/battles/`) corre
un combate a la vez en el juego del anfitrión. En el invitado, `StoryBattles::handBattlesOver` pasa al anfitrión cada
combate que pide su historia como un `BattleAsk`; el anfitrión lo comprueba (`game::coop::BattleReferee`), lo empieza
con el compañero del invitado como `session::BattleRequest::visitor` (`PlaySession::startVisitorBattle`;
`FieldScene::BattlePartner::CoopGuest` lo dibuja sobre el compañero del invitado) y le cuenta al invitado cada combate
que corre (`BattleBegin`, un `BattleFrame` cada 3 ticks, `BattleEnd`). El campo del invitado se detiene
(`PlaySession::holdForCoopBattle`) y sus actores toman las figuras de los frames (`FieldFighters::holdFighter`; el
compañero del anfitrión es `BattlePartner::CoopHost`). El documento `battle` dibuja el combate como el HUD del propio
anfitrión en la piel del jugador (`coopBattleViewOf`, `GuestBattleHud::publish`): la tarjeta de su compañero, los demás
compañeros como filas de aliados, los enemigos y su tira; la tira da órdenes a su compañero, la carga anima y la bolsa
lanza objetos de su propia bolsa. El documento `coop_battle` solo es la caja final que cierra el que empezó. En el
anfitrión, `BattleScreen::visiting` bloquea sus propias órdenes y el remate y toma las del invitado
(`commandFromPlayer`, `cheer`, `throwLentItem`, `closeEnd`). Cuando los dos compañeros están en el mapa del combate, el
del invitado se une como aliado (`HostBattles` lee el `BattleOffer` del invitado; `BattleScreen::setCoopAllies`): cada
juego da órdenes a su propio
compañero (`BattleScreen::fighterOf`), la pantalla de combate muestra la tarjeta del otro (`battle.allies`) y el
resultado del aliado vuelve en el botín (`BattleScreen::takeAllyResults`);
`BattleAdapter::finishVisitor` deja los bits y los objetos en el mundo del anfitrión, y la parte del compañero vuelve
como `BattleSpoils`, que aplica el `BattleAdapter::finish` del invitado. El botón `extra` ordena el remate al jugador cuyo
compañero pelea y anima al ayudante. Tests: `packages/game/coop/tests/Battle*Tests.cpp`, `packages/session/tests/BattleAdapterMatchTests.cpp`.

**Intercambio de objetos** ([multijugador, §6.2](../../architecture/multiplayer.md)): `CoopTrades`
(`coop/trades/CoopTrades.hpp`) corre el `game::coop::TradeBroker` del anfitrión y el `TradeParty` propio de cada
jugador. La acción `trade` (T) se lo pide al jugador más cercano dentro de `CoopTradeReach`; cada etiqueta del HUD
cooperativo enseña la pista de la tecla (`coop_hud.tag.trade`, `coop_hud.tag.<n>.trade`) mientras se le puede pedir. El
documento `coop_trade` enseña la petición y después la bolsa del jugador, las dos ofertas y las dos marcas de listo, y
manda `coop_trade_answer`, `coop_trade_add`, `coop_trade_take`, `coop_trade_confirm` y `coop_trade_cancel`. Cada juego
cambia su propia bolsa con `InventoryTradeBag` (`Inventory::canSwap` e `Inventory::swap`, todo o nada; deshacer cambia
de vuelta), y solo se pueden dar los objetos que el original deja tirar. El puente de cada invitado entrega sus mensajes
de intercambio tal como llegan (`CoopGameplayBridge::receive(MessageFeature::Trades)`); su `CoopPeerSet` nombra al jugador del otro lado de
cada enlace, así que el anfitrión lleva el intercambio de dos jugadores cualesquiera, también dos invitados. Tests:
`packages/game/coop/tests/trade_tests.cpp`, `apps/game/tests/coop_trades_tests.cpp`.

## Versus en línea

El versus en línea es «Combates 1 contra 1» («1-on-1 battles» en inglés) en el menú del título, una fila propia en
todos los aspectos (con el original pregunta antes, diciendo qué es y que es en línea). El versus del original era de dos mandos en una consola; aquí es
de dos máquinas: cada jugador trae los compañeros que registró en la máquina de registro de su partida, y el combate
corre en las dos a la vez en lockstep ([versus](../game/versus.md), [net](../engine/net.md)). La demostración del
título no cambia: no usa red.

`VersusFlow` (`versus/match/VersusFlow.hpp`) es el flujo sin UI y `VersusScreen` lo pone en el documento `ui/versus` con
enlaces WebRTC de verdad (`net::RtcPeerLink`, con el servidor de señalización de `versus/network.yaml` o de
`--versus-server wss://…`); los tests usan dos flujos sobre `net::LoopbackNetwork`. Nada de esto escribe la partida: el
original tampoco guarda nada del versus.

Para probarlo con una sola máquina, `--versus-loopback` (opción de desarrollo, `VersusLoopback`) pone al otro jugador en
el mismo proceso: los dos flujos se hablan por una `net::LoopbackNetwork` con su propio reloj, y el otro jugador se une a
la sala que se crea, trae la primera partida con compañeros suficientes, elige los primeros y no da órdenes (sus
luchadores actúan solos). Los combates van en lockstep como en línea. Cada vez que se abre el versus hay otro jugador
nuevo. El reloj de esa red avanza como mucho un cuarto de segundo por tick, así que pausar el juego o una carga lenta
no cortan la serie por silencio.

1. **Crear partida**: el anfitrión elige 1, 3 o 5 combates y el escenario (los tres coliseos del original). La pantalla dice en qué va (creando la sala, esperando al
   otro, abriendo la conexión directa) y enseña en grande el código de la sala, de cuatro caracteres, para dárselo al
   otro jugador. No hay que abrir puertos: el servidor solo los presenta y la partida va directa entre los dos.
2. **Unirse a una partida**: el invitado escribe el código (letras y cifras, sin distinguir mayúsculas); un código que
   no puede serlo se queda en la pantalla con un aviso, y Volver borra la última letra.
3. Los dos eligen la partida de la que traen compañeros (una partida necesita tantos registrados como combates tiene
   la serie) y un compañero por combate, sin repetir.
4. Cada combate se ve en la arena como en el original: la entrada de los dos luchadores con sus datos y su música, el
   cartel «BATTLE», y el combate, en el que los dos se mueven, se animan y lanzan sus técnicas con sus efectos, chispas
   y estados, con la cámara del versus. Encima, el HUD del versus del original: por lado, las barras de PV y PM con su
   icono y su número, las letras de «FINISH!!» y el cuadro «PUSH», el nombre de la orden señalada y la tira de iconos de
   las órdenes y las técnicas; el reloj con 1P y 2P en medio. Este lado elige con izquierda y derecha y acepta; el
   remate va con su tecla (`extra`). Al caer uno, «1P WIN» o «2P WIN» en 3D y la pose del ganador; con el tiempo
   agotado, TIME UP. Las órdenes viajan con 3 frames de retraso; si el otro se retrasa, el combate espera y lo dice.
   Volver dos veces abandona la serie.
5. Entre combates, el marcador del original: una fila por combate y lado con la cara del luchador y un círculo o una
   cruz, la fila del combate que acaba sale, destella y vuelve, y las victorias y derrotas de cada lado; al final, las
   letras del ganador de la serie sobre él.
6. Si algo falla, un mensaje claro: no hay servidor configurado, no se llega al servidor, no hay sala con ese código,
   la sala está llena, se acabó el tiempo para conectar, no hay ruta directa (con la sugerencia de probar desde otra
   red), se cortó la conexión, el anfitrión no responde, el otro abandonó, otra versión, otro contenido, un compañero
   que este contenido no tiene, desincronización o un mensaje dañado.

| Qué | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Número de combates | `vs_select.c: VS__tickSelectMode`: 1, 3 o 5 (`VS__BATTLE_COUNTS`), y 3 o 5 solo si los dos registraron al menos tantos | El anfitrión elige de `versus.series` del ruleset; como no conoce aún la partida del invitado, una partida con menos registrados que combates no se puede elegir | `vs_select.c: a partner is picked once and a save needs one per battle` | Suposición (adaptado a dos máquinas) |
| Un compañero por combate, sin repetir | `vs_select.c: VS__isAlreadySelected`, `VS__handleDigimonSelected` | `VersusFlow::pickPartner`; Volver quita el último | el mismo test | Igual |
| Elegir arena | `vs_select.c: VS__tickSelectMap`: «STAGE SELECT», tres coliseos (`VS_ARENA_MODELS`: T_TOGI, B_TOGI y E_TOGI), izquierda y derecha dan la vuelta | El anfitrión lo elige en su preparación, una fila con las flechas junto al valor (`versus.arenas` de `battle.yaml`, la tercera arena en `tournament.yaml`); viaja en el `Setup` de la sala y las dos máquinas cargan la misma. Diferencias: es una fila de texto, sin la pantalla de las tres imágenes; el nombre del primero no se lee en la captura del original y aquí es «Coliseo» | `vs_select.c: the host's arena and each battle's entrance and score, on both machines` | Igual (adaptado a dos máquinas) |
| Número de combates en la preparación | — | «1 combate» / «N combates» («1 battle» en inglés), con las flechas junto al número como los demás selectores | — | Mejora (texto) |
| La serie entera | `vs_scene.c: VS_initializeVS` | `VersusFlow` sobre `session::VersusSeries` | `two machines play an online versus series from the menus to the result` | Igual (las reglas); presentación propia |
| Abandonar y fallos de red | — (una consola) | Mensajes por motivo, tiempos de 10 s y 8 s, 30 s para abrir la ruta y salas de 5 minutos | `a code that cannot be one stays on the entry...`, `a player who leaves a battle ends the series...` | Mejora (en línea) |
| Demostración de versus | `VS_playDemo` solo existe en la versión de prueba japonesa | La demostración del título sigue como estaba, sin red | — | No aplica |
| Carga de la arena | — (el original carga el versus antes de su menú) | La pantalla del versus abre sin cargar la arena (35 ms en Release; antes, 1,7 s de golpe). `VersusScreen` la construye mientras los jugadores se conectan, un tick después de que se vea la espera (1,5 a 3 s en Release), y en la espera carga los modelos de las otras arenas, uno por tick, para que el combate no espere al suyo | — | Mejora (carga) |
| Combate en la arena | `vs_scene.c: VS_initializeVS`, `VS_loadVSAssets`, `VS_loadFighterEntities`; `vs_combat.c: VS__combatMain`. Medido en el original (estado `vs_fight`): `VS_BATTLE_SETUP.stage` = 0, la arena de la primera copa; en 40 vblanks las dos entidades cambian de animación (46 → 40 y 34 → 40) y de sitio | `VersusArena` (`versus/match/VersusArena.hpp`) dibuja la arena elegida en su propia `FieldFeature`, la de los combates de la historia: el luchador del anfitrión como compañero y el del invitado como luchador de escenario, con sus clips, efectos de técnicas, estados y chispas (`battle_scene_view.hpp`) y la cámara del versus (`game::tournament::MatchCamera`). Antes del primer frame prepara cada combate igual en las dos máquinas, con lo que da solo el contenido (los clips de los modelos y los vuelos de los guiones de efecto); la cámara tira de sus propios números y las chispas del atacante no se comparten | `vs_scene.c: VS_initializeVS: both machines show and ready each battle alike` | Igual |
| Entrada y cartel | `vs_intro.c: VS__runIntro` (la entrada de la copa: cada luchador camina con sus datos y su música), `vs_combat.c: VS__combatSetup` (el cartel «BATTLE» sin las marcas de enfado, que estalla a los 60 frames, sonidos 0x16, 0x10 y 0x11, el clip 0x21) | `VersusArena`: `MatchIntro` de la copa y `BattleIntro` con `skipAnger` y `burstAfter(60)`; mientras se presenta, el flujo no avanza el lockstep (las dos máquinas esperan igual) y aceptar acorta la entrada | `vs_combat.c VS__combatSetup: a versus banner opens at once and bursts after 60`; el test de las dos máquinas | Igual |
| Música | `vs_scene.c: VS_loadVSAssets`: el banco de cada arena (30, 32, 31) y sus pistas de entrada, combate, victoria y derrota | `SessionMusic` del versus con las pistas de `tournament.yaml` (`music_font` por arena) | — | Igual |
| HUD del combate | `vs_hud.c: VS_renderFighterStatusBars`, `VS_renderHPBarDigits`, `VS_renderCommandMenu`, `VS_renderMoveName`; `vs_main.c: VS_COMMAND_NAMES`. Medido en la captura `versus2-original-fight.png` | `ui/versus` (`#hud`) con los sprites de la historia (marco y iconos de BI_IN, «FINISH!!», «PUSH», BTLCOMND, el reloj de la copa) y la pieza 2P del reloj; las órdenes con los nombres del versus («Auto», «A la defensiva»). Diferencias: la tira del rival señala su orden actual (el cursor del otro no viaja por la red); el destello de las letras al llenarse no está y «!!» sale a la vez; el cuadro «PUSH» del lado local lleva la tecla del remate en vez del botón cuadrado; en una ventana ancha cada lado se queda en su borde a la distancia del original, como en la historia | `vs_combat.c: VS__tickInput: left and right go round the commands past the finisher`; el test de las dos máquinas (iconos, señalada, nombre) | Igual; Mejora (pantalla ancha) |
| Cámara | `vs_combat.c: VS__tickBattle`: la de la copa, que vuelve a la órbita en cuanto nadie ataca ni sale despedido | `MatchCamera` con `Kind::Versus` | `match_show_tests` | Igual |
| Final de cada combate | `vs_combat.c: VS__deinitializeCombat`; `vs_hud.c: VS_addResultModelScene`, `VS_tickResultModelScene` (1P2PWIN.TMD; DRAW con los dos caídos), TIME UP, la pose 0x2a del ganador | `VersusArena`: `VersusWinLetters` o las letras de empate, TIME UP con la caja de la copa, la pose del ganador 140 frames y su pista; los efectos de las técnicas siguen hasta acabar (`vs_combat.c: VS__deinitializeCombat` sigue con `VS_tickFrame`) y el marcador los quita; se ve entre combates, cuando el resultado ya está asentado en las dos máquinas | `match_show_tests` | Igual |
| Marcador entre combates | `vs_scene.c: VS_playVersusIntroSequence`, `VS_tickVersusIntro`, `VS_renderVersusIntro` (TAISEN1, TAISEN2 y 16TAISEN; paneles 0x5b7080 y 0x805b5b; la fil