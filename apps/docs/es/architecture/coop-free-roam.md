# Exploración libre en cooperativo (documento de diseño)

**Estado:** diseño aprobado por el coordinador (2026-11-28); todas las fases (F1 a F5) hechas en la rama
`feat/coop-free-roam`; la exploración libre es la opción por defecto de las salas desde F5. ADR:
[0028](../adr/0028-co-op-free-roam.md). Parte de [cooperativo en línea](multiplayer.md) (§5.7, §5.8, §6),
[combate cooperativo](coop-combat.md) y [entrenar en un mundo compartido](coop-training.md).

## 0. Qué se pide

Hoy en cooperativo el grupo va adonde va el anfitrión: las salidas propias de un invitado están retenidas
(`Field::holdExits`) y el cambio de mapa del anfitrión se lleva a todos (multiplayer.md §5.7, decisión 2). La exploración
libre deja que de dos a cuatro jugadores se separen: uno habla con Coelamon para reclutarlo mientras otro avanza por la
cueva de Drimogemon, y cada uno mueve la misma historia desde su lado del mismo mundo.

Fijado por el coordinador:

- Es una **opción de la sala** que elige el anfitrión: «Juntos» (lo de hoy, la opción por defecto hasta que la
  exploración libre pase una ronda en vivo) o «Exploración libre».
- **Un mundo, un reloj** (el del anfitrión). El anfitrión sigue siendo la autoridad del mundo: triggers y variables de
  la historia, reclutamientos y prosperidad, cofres, objetos del suelo, cacas, partidas guardadas. Cada jugador conserva
  su compañero, su bolsa, sus bits y sus vidas, como hoy.
- Cada jugador puede estar en cualquier mapa. Los jugadores de un mismo mapa se ven y comparten combates como hoy; los
  de otros mapas se muestran como un marcador con el nombre de su zona.
- El juego en solitario y «Juntos» no cambian.

## 1. Lo que el código ya da

La exploración libre cuesta menos de lo que parece porque el cooperativo nunca fue «el anfitrión simula el mapa del
invitado»:

- **Cada partida ejecuta su propia copia del mundo del anfitrión** (multiplayer.md §5.8, §6.1). Un invitado ejecuta
  sus propios scripts, diálogos, escenas, tiendas y entrenamiento; solo viaja lo compartido: hechos (`WorldAsk` →
  `WorldLedger` → `WorldChange`), reclamaciones de objetos (`ItemClaim`), cacas (`PileAsk`), eventos retenidos
  (`EventStatus`).
- **En un mapa donde no está el anfitrión, un invitado ya lo ejecuta solo**: sus NPC andan por su cuenta
  (`CoopNpcMirror` solo refleja la instantánea del anfitrión cuando nombra el mapa del invitado), su suelo es suyo (sin
  reclamación) y un combate que pide su script se rechaza como `NotHere` y se juega en solitario en su propia partida
  (§6.1). Hoy eso solo pasa durante los fotogramas en que un invitado va detrás del anfitrión; la exploración libre lo
  convierte en el caso normal.
- **Los hechos no van atados a un mapa.** `WorldLedger::take` acepta los triggers y variables de un invitado sea cual
  sea el mapa desde el que pregunta; solo las ediciones en vivo del mapa (puertas, celdas cerradas) se aceptan para el
  mapa del anfitrión (`AskVerdict::WrongMap`). Las reclamaciones de cofres miran el trigger, no el mapa. Las peticiones
  de cacas nombran su mapa.
- **Los eventos retenidos son por mapa** (`CoopEvents::heldBy(mapId)`), el reloj es del mundo (`WorldClock`) y el
  progreso del invitado vuelve a casa por secciones (§5.6) esté en el mapa que esté.

Lo que estorba es solo el pegamento de «el grupo va adonde va el anfitrión»:

| Pegamento | Dónde | Exploración libre |
|---|---|---|
| Las salidas del invitado retenidas | `net/CoopPeerSync.cpp`, `Field::holdExits(true)` en el invitado | abiertas |
| Un estado en otro mapa rechazado | `WorldAuthority::accept`, `StateVerdict::WrongMap` | aceptado: es un cambio de mapa de ese jugador |
| Cada invitado recolocado cuando cambia el mapa del anfitrión | `CoopHostWorld::tick`, `placed_` vaciado por mapa | solo una recarga del mismo mapa (el reinicio de una sala, #422) recoloca, y solo a los invitados que están en él |
| El cuerpo de cada invitado en el campo del anfitrión | `net/CoopPeerSync.cpp` añade un cuerpo por par; `Field::placeOtherPlayersNearHost` | solo los invitados del mapa del anfitrión tienen cuerpo allí |
| El aviso de zona antes de seguir | `CoopGuestWorld::takeZoneChange`, `online.coop.host_changed_zone` | ninguno: nadie sigue a nadie; en su lugar, un aviso de zona por jugador |

## 2. Quién simula qué

**Decisión: un mapa lo simulan las partidas de los jugadores que están en él.** El anfitrión sigue simulando su propio
mapa como hoy. Un mapa sin el anfitrión lo ejecuta la propia partida del invitado; cuando varios invitados comparten un
mapa sin anfitrión, uno de ellos es el **guía del mapa** y los demás lo reflejan (F3).

Por qué no el anfitrión fuera de pantalla:

| | Lo ejecuta el invitado (elegido) | El anfitrión ejecuta todos los mapas ocupados |
|---|---|---|
| Coste | Nada nuevo en el anfitrión; el invitado ya ejecuta su mapa | Un segundo `Field`, escenario de `StoryAdapter` y conjunto de NPC por mapa ocupado en el anfitrión; `FieldFeature` y la historia son de un solo mapa |
| Latencia | Las charlas, toques y combates del invitado son locales | Cada charla y toque del invitado espera un viaje de ida y vuelta, como una pantalla remota |
| Trampas | El invitado podría falsificar hechos, como ya puede hoy en el mapa del anfitrión; el registro solo toma hechos compartidos | Más difícil de falsificar, pero ya se confía en el invitado para su compañero, su bolsa y su entrenamiento (ADR 0024) |
| Determinismo | No hace falta: una partida guía cada mapa | Tampoco, pero el anfitrión tendría que ejecutar scripts que no muestra |

El anfitrión sigue juzgando lo que pasa a ser mundo: los hechos de un invitado pasan por `WorldLedger` (solo los
compartidos, el primero que llega gana, se descartan las peticiones superadas), lo que toma por reclamaciones y sus
cacas por peticiones de caca, exactamente como hoy. Comprobar los hechos de un invitado contra lo que pueden poner los
scripts de su mapa es un refuerzo para más adelante (§9).

**El guía del mapa (F3).** Varios invitados en un mapa sin anfitrión moverían cada uno sus NPC, así que un enemigo
salvaje estaría en dos sitios y podría combatirse dos veces. El anfitrión nombra un guía por cada mapa sin anfitrión: el
primer invitado que llegó (estable: otra llegada nunca le quita el puesto) y, cuando se va o deja de oírse (3 segundos y 40
pasos de instantánea del anfitrión sin noticias, `CoopHostWorld::LeadQuiet` y `LeadQuietPaces`, así que un fotograma
lento en cualquiera de los lados no le quita el puesto a nadie), el siguiente por orden de llegada. La partida del guía simula los NPC del mapa y se los manda al anfitrión
(`LeadNpcs`, la codificación de NPC de la instantánea); el anfitrión los reenvía a los demás invitados de ese mapa,
cuyo `CoopNpcMirror` los toma como toma la instantánea del anfitrión. El suelo del guía es el suelo del mapa: los demás
ven su lista y reclaman a través del anfitrión (§12). Cuando el anfitrión entra en un mapa, pasa a ser
su guía al momento (su campo carga el mapa con los hechos del mundo, como hoy; los invitados de allí pasan a reflejar la
instantánea del anfitrión, cosa que `CoopNpcMirror` ya hace cuando la instantánea nombra su mapa). El campo del
anfitrión toma los NPC del guía donde la partida del guía los tenía (F4, §13), así que nada salta.

## 3. Los scripts de la historia en el mapa de un invitado

Los scripts de cada jugador se ejecutan en su propia partida (decisión 6). Sus efectos:

| Efecto | Cómo llega al mundo | Conflictos |
|---|---|---|
| Triggers y variables (un evento jugado, un reclutamiento, una tienda abierta, la prosperidad) | `WorldAsk` → `WorldLedger` del anfitrión → `WorldChange` a cada invitado, desde cualquier mapa (hecho) | Decide el orden del anfitrión; los valores son absolutos, así que repetir un valor es ponerlo una vez. Un hecho que otro jugador cambió después de la revisión que vio quien pide supera la petición y se le devuelve (#422). |
| Hechos propios de cada jugador (cañas, medallas, la granja de carne, el trabajo de la tienda del cañón) | nunca se envían (`player_own_variables`, `player_own_triggers`) | ninguno |
| Un reclutamiento ya hecho | El NPC del reclutamiento está en un solo mapa. En el mismo mapa, el evento retenido (#417) impide que un segundo jugador lo empiece; en otro mapa el NPC no está | Dos jugadores en un mapa sin anfitrión antes de F3 podrían empezarlo los dos dentro de un mismo viaje de ida y vuelta: el segundo pone el mismo valor, así que el mundo tiene un solo reclutamiento |
| Cofres | `ItemClaim` por trigger, en cualquier mapa (hecho) | gana la primera reclamación, `online.coop.item_gone` para la segunda |
| Objetos del suelo de un mapa sin anfitrión | el suelo propio del invitado (hecho) | antes de F3 dos invitados allí ven cada uno sus objetos aleatorios; el suelo del guía (F3) |
| Puertas y mecanismos (ediciones en vivo del mapa) | F1: solo en la partida del propio invitado (`AskVerdict::WrongMap` en el anfitrión); F2: el registro acepta ediciones del mapa de quien pide y las manda a los jugadores de ese mapa | por carga de mapa, como #422 |
| Saltos de mapa de un script (una escena manda al jugador a File City) | el cambio de mapa propio del invitado; la exploración libre acepta el mapa nuevo | ninguno |
| Dinero y objetos que da un script | los bits y la bolsa propios del jugador (hecho, §5.6) | ninguno |
| Cambios del compañero (evolución, muerte, renacer) | del propio jugador (hecho) | ninguno |
| Escenas | del propio jugador (hecho); sus cambios de NPC llegan a los demás por hechos y `CoopNpcPresence` | ninguno |
| Un trigger que necesita un script mientras otro lo cambia | la réplica del invitado toma el cambio del anfitrión entre ticks; una sección en marcha lee la réplica como a solas | un hecho cambiado bajo una escena en marcha es lo mismo que el cambio del anfitrión de hoy |

**Mapas de grupo.** Algunos sitios cambian el juego para todos a la vez, así que el grupo entra junto. Están en las
reglas de la historia (`coop_group_maps`, patrones de mapa como los del bloqueo de historia): en las reglas base, la
montaña Infinito (`mgen01`–`mgen10`, `mgen98`, `mgen99`) y el final (`tend*`). En exploración libre se rechaza la salida
o el salto de script de un invitado a un mapa de grupo mientras el anfitrión no está en ese mapa, con el aviso
`online.coop.group_map`; el anfitrión entra primero y los demás lo siguen. La casa de Jijimon (`room08`) y las puertas
de los jefes no son mapas de grupo: sus escenas son de cada jugador y sus efectos son hechos.

**Solo del anfitrión, en cualquier mapa.** Guardar el mundo (la ranura del anfitrión), el reloj del mundo (su sueño,
los saltos de tiempo de sus scripts), las entradas a la partida y las opciones de la sala siguen siendo del anfitrión,
como hoy.

## 4. Reloj y tiempo

- Un reloj, el del anfitrión (`WorldClock`, coop-training.md §4.1), esté cada jugador en el mapa que esté. No cambia
  nada.
- **Dormir:** el sueño del anfitrión mueve el mundo; el sueño de un invitado espera a oscuras la mañana del mundo
  (`SleepScreen`, coop-training.md §4.5). Sin cambios.
- **Entrenar:** cada partida juega su propia sesión; el compañero paga su hora en el reloj del mundo (#446 libera al
  jugador tras la animación). Sin cambios.
- **Tiendas y pantallas:** una pantalla propia del invitado para su reloj y lo pone al día después; las del anfitrión
  ya no paran el mundo (coop-training.md §4.8). Sin cambios.
- **El cambio de mapa del anfitrión** sigue parando el reloj del mundo durante su fundido (coop-training.md §4.8, «lo
  que todavía lo para: un cambio de mapa (se lleva a todos los jugadores)»). En exploración libre solo se lleva al
  anfitrión, así que deja de parar el mundo (F2).
- **Una escena propia de un invitado** sigue el reloj del mundo y su compañero vive ese tiempo al quedar libre
  (`heldByOwnScript` en `SessionWorldClock.cpp`). Sin cambios.

## 5. Combates

- **Por mapa.** Un combate pertenece al mapa en el que empieza. En el mapa del anfitrión es del anfitrión, como hoy:
  entra cada compañero libre de ese mapa (`coopPlayerHere`, presencia por mapa).
- **Un invitado solo en un mapa sin anfitrión** combate en solitario en su propia partida
  (`BattleRefused::NotHere`, hecho). El resultado de su compañero es suyo; sus bits son suyos; los triggers de historia
  que pone el combate (un jefe vencido) llegan al mundo como hechos.
- **Varios invitados en un mapa sin anfitrión (F4, §13):** el guía del mapa juega el combate con el código de combate
  del anfitrión (`HostBattles`) y el anfitrión reenvía los mensajes de combate entre el guía y
  los demás de ese mapa (`LeadBattle`). Un enemigo salvaje con el que combate un invitado sigue sin combatirlo otro a la
  vez (F3: el anfitrión responde `Busy` a esa petición), así que nadie tiene un doble.
- **El combate del anfitrión mientras un invitado está en otra parte:** el invitado no entra (presencia) ni lo ve; su
  marcador dice que el anfitrión combate (F2).
- **Enemigos vencidos.** En el original los enemigos salvajes vuelven con cada carga del mapa; un combate quita sus NPC
  del mapa de la partida que lo jugó (y de los demás de ese mapa por `BattleEnd`, o por `NpcsGone` en un mapa sin
  anfitrión, F3). Los jefes de la historia son triggers, así que quedan vencidos para todos. No se añade estado de reaparición por mapa.

## 6. Guardar, volver a casa, desconexiones

- **Guardar:** el anfitrión guarda su propio mundo como partida en solitario (§5.6). Los sitios de los invitados no
  están en ella. Sin cambios.
- **Volver a casa:** el compañero, los movimientos, las especies criadas, la bolsa y los bits de un invitado vuelven a
  casa en los puntos seguros y al final (§5.6), esté en el mapa que esté. Sin cambios.
- **Un invitado que se cae** conserva su asiento durante el margen de gracia (§5.10). F1: vuelve junto al anfitrión,
  como cualquiera que entra. F5: el asiento guarda el último mapa y sitio del invitado; un invitado que vuelve empieza en
  el mapa del anfitrión (su copia del mundo es la partida del anfitrión) y el anfitrión le manda una corrección a ese
  mapa y sitio, para que siga donde se cayó. Un mapa de grupo, o el propio mapa del anfitrión, lo deja junto al
  anfitrión (§14).
- **El anfitrión se cae:** la sala termina, como hoy.

## 7. Red

Protocolo **17** (desde 16) lleva F1 y F2, **18** lleva F3; F4 y F5 lo suben:

| Versión | Cambio | Fase |
|---|---|---|
| 17 | `Lobby.roam` (`CoopRoam`: juntos o libre); `RosterEntry.mapId` (dónde está cada jugador; la revisión de la lista avanza cuando un jugador cambia de mapa) | F1 |
| 17 | `MapPlayers` (`0x74`, no fiable, anfitrión → invitado): los jugadores y compañeros de un mapa sin anfitrión, para los invitados que están en él | F2 |
| 17 | `MapEdits` (`0x76`, fiable, anfitrión → invitado): las ediciones en vivo de un mapa para el invitado que llega a él; ediciones de mapa de `WorldAsk` para el mapa propio de quien pide, que el anfitrión guarda por mapa | F2 |
| 17 | `PlayerState.fighting`, `RosterEntry.fighting`: quién combate, para los marcadores del mapa de la isla | F2 |
| 18 | `LeadNpcs` (`0xD0`, no fiable, guía → anfitrión → seguidores): los NPC del mapa; `RosterEntry.lead` | F3 |
| 18 | `NpcsGone` (`0xD1`, fiable, invitado → anfitrión → los demás de allí): los NPC que un combate quitó de un mapa sin anfitrión | F3 |
| 18 | `GroundTaken` (`0xD2`, fiable, anfitrión → guía): un objeto del suelo del guía concedido a otro jugador; `GroundItems` también invitado → anfitrión (el suelo del guía) | F3 |
| 19 | `LeadBattle` (`0xD3`, invitado → anfitrión → invitado): un mensaje de combate (`BattleAsk`, `BattleBegin`, `BattleRefused`, `BattleFrame`, `BattleAction`, `BattleEnd`, `BattleOffer`) envuelto con el id del otro invitado: el destino de camino al anfitrión, el remitente de camino al otro; no fiable cuando lleva un fotograma | F4 |
| 20 | `TravelAsk` (`0xD4`, fiable, invitado → anfitrión): «Ir con» otro jugador; el anfitrión responde con una `PlayerCorrection` al sitio de ese jugador, o no responde | F5 |

Los tipos de F3 a F5 tienen su propio rango (`0xD0`–`0xD4`) para no chocar nunca con los que otras ramas añaden por debajo;
la prueba de unicidad (`CoopCheckTests.cpp`) revisa cada byte de tipo.

**Las instantáneas conservan su significado:** la `Snapshot` del anfitrión es solo su mapa, y su `mapId` le dice al
invitado dónde está el anfitrión (los combates, el reflejo de NPC y las reclamaciones la leen así). Los jugadores de
otro mapa nunca van en ella: su sitio llega en `MapPlayers` (F2) y su zona en la lista de jugadores.

**Ancho de banda.** Una instantánea son como mucho 1200 bytes a 20 Hz, unos 24 KB/s por invitado, como hoy.
`MapPlayers` solo se manda a un invitado que comparte un mapa sin anfitrión con otro jugador: dos o tres jugadores, unos
150 bytes, 3 KB/s. El `LeadNpcs` de un guía es como mucho un datagrama a 20 Hz (24 KB/s de subida desde el guía,
reenviados a dos seguidores como mucho). El peor caso en el anfitrión, cuatro jugadores en tres mapas: 3 × 24 KB/s de
instantáneas más 2 × 24 KB/s reenviados, menos de 150 KB/s de subida. Los fotogramas del combate de un guía pasan por
el anfitrión como van los suyos a un invitado (uno cada 3 ticks, recortado a un datagrama), solo mientras dura ese
combate.

## 8. Interfaz

- **La opción de la sala.** Los ajustes de cooperativo de la pestaña Juego de las opciones ganan «Exploración»
  (`coop_roam`: libre, por defecto desde F5, o juntos). La pantalla de la sala la muestra en la información de la sala
  (`online.info.roam`) a todos y deja que el anfitrión la cambie antes de que empiece la partida (`tab_next`,
  `online.set_coop_roam`). Va en el `Lobby` del anfitrión y queda fija para la partida una vez empieza.
- **Dónde está cada uno.** En exploración libre el HUD cooperativo lista a cada jugador que está en otro mapa con el
  nombre de su zona (el nombre de carga del mapa, como lo muestra el mapa del mundo): `coop_hud.away.<n>.*`, debajo del
  minimapa. Los jugadores de este mapa conservan su nombre sobre la cabeza.
- **Avisos de zona.** Cuando otro jugador entra en una zona con otro nombre, «{name} entró en {zone}»
  (`online.coop.entered_zone`), como mucho una vez cada 10 segundos por jugador; un jugador que llega a este mapa dice
  «{name} está aquí» (`online.coop.came_here`).
- **Mapas de grupo.** El camino rechazado dice `online.coop.group_map`.
- **Mapa de la isla (F2).** En exploración libre la pantalla del mapa del mundo (M) marca dónde está cada otro jugador
  con el retrato de su compañero y su nombre, en rojo y con «en combate» (`world_map.fighting`) mientras ese jugador
  combate, y los lista en una esquina.
- **«Ir con {name}» (F5).** En el mismo mapa de la isla, la tecla de compañeros (o un clic en un marcador o en la lista) elige los
  jugadores por turno; con uno al que este puede ir ahora sale «{confirmar} Ir con {name}» (`world_map.go_to`) y confirmar
  lleva allí: un cambio de mapa al mapa de ese jugador, a su lado, solo desde el campo libre y a un mapa de grupo
  solo con el anfitrión allí. Uno rechazado dice `online.coop.go_to_closed` (§14).

## 9. Fases

Todas las fases van en una rama (`feat/coop-free-roam`) que se fusiona con main cuando estén hechas todas. Cada fase
deja la compilación y las pruebas en verde y se apoya en la anterior.

| Fase | Contenido | Pruebas | Prueba en vivo |
|---|---|---|---|
| **F1** (hecha, §10) | La opción de la sala de punta a punta (ajuste, pantalla de la sala, `Lobby`, protocolo 17). Salidas de los invitados abiertas; la autoridad acepta estados en cualquier mapa; el anfitrión no recoloca a nadie al cambiar de mapa (solo el reinicio de una sala, a los invitados de ese mapa); el campo del anfitrión solo tiene los cuerpos de los invitados de su mapa. Lista de jugadores con el mapa de cada uno; lista en el HUD de los jugadores que están en otra parte con su zona; avisos de zona. Mapas de grupo rechazados con un aviso. Combates fuera del mapa del anfitrión en solitario (como ya está). | autoridad (cualquier mapa, revisión de la lista, «Juntos» sin cambios), mundo del anfitrión (sin recolocar, el reinicio recoloca), paradero y avisos, la puerta de grupo, ida y vuelta del protocolo, reglas de historia | Dos PC: separarse, reclutar en un lado y recorrer una cueva en el otro; anfitrión e invitado ven la zona del otro; la montaña Infinito rechazada al invitado solo |
| **F2** (hecha, §11) | Los invitados de un mapa sin anfitrión se ven (`MapPlayers`); ediciones en vivo por mapa; el cambio de mapa del anfitrión ya no para el reloj; marcadores en el mapa del mundo; el marcador dice que un jugador combate | reenvío con dos invitados en un mapa, ediciones solo a ese mapa, reloj | Tres PC: dos invitados juntos en una cueva sin el anfitrión |
| **F3** (hecha, §12) | Guía del mapa: los NPC de un mapa sin anfitrión los simula el guía y los demás los reflejan; el suelo del guía; relevo del guía; un enemigo salvaje lo combate un solo invitado a la vez; protocolo 18 | elección y relevo del guía, reflejo desde un guía, combates en curso, el suelo del guía reclamado | Dos invitados combaten al mismo enemigo salvaje sin duplicarlo |
| **F4** (hecha, §13) | Combates compartidos en un mapa sin anfitrión que juega su guía, con el anfitrión de relevo; dificultad cooperativa por los combatientes de allí | combate de guía sobre enlaces loopback, desconexión del guía | Dos invitados vencen juntos a un jefe lejos del anfitrión |
| **F5** (hecha, §14) | Volver a la partida en el propio mapa; «Ir con {name}»; el guía se mantiene con fotogramas lentos; protocolo 20; la opción por defecto pasa a exploración libre tras una ronda en vivo | el asiento guarda el mapa, reglas del viaje, relevo del guía por pasos perdidos | Ronda completa en vivo de cuatro |

**Riesgos.** Scripts que daban por hecho que el grupo se movía con el anfitrión (un salto de historia del anfitrión se
llevaba a todos; ahora solo al anfitrión). Cabeceras de mapa que colocan NPC según hechos que otro jugador cambió en
otra parte (`CoopNpcPresence` se ocupa del mapa actual; la siguiente carga lee los hechos nuevos). Dos invitados en un
mapa sin anfitrión antes de F3 ejecutan cada uno sus NPC y su suelo. Que el anfitrión quite y añada cuerpos de
invitados cuesta una carga de modelo por llegada (un invitado por fotograma, como hoy). Un invitado podría falsificar
hechos de un mapa en el que no está (como hoy en el mapa del anfitrión).

**Fuera del alcance.** Relojes separados por jugador; progreso de la historia por jugador; un servidor dedicado; pasar
la autoridad a otro jugador cuando el anfitrión se va; pantalla partida local.

## 10. F1 en detalle

- **Protocolo 17.** `game::coop::CoopRoam` (`Together`, `Free`), `Lobby::roam`, `RosterEntry::mapId`.
- **Autoridad.** `WorldAuthority::setRoam`: en exploración libre un estado en un mapa distinto del del anfitrión se toma
  como el cambio de mapa de ese jugador (sin comprobar el alcance entre mapas); la revisión de la lista avanza cada vez
  que un jugador cambia de mapa (`WorldAuthority::accept`, `setHostPose`, `relocate`), así cada partida sabe dónde está
  cada uno.
- **Mundo del anfitrión.** `CoopHostWorld::setRoam`: en exploración libre el cambio de mapa del anfitrión no recoloca a
  nadie; una recarga del mismo mapa (el reinicio de una sala) recoloca a los invitados que están en él, como hace
  «Juntos». `CoopHostWorld::bodyWanted` dice qué invitados tienen cuerpo en el campo del anfitrión (los que informan del
  mapa del anfitrión); `net/CoopPeerSync.cpp` quita los cuerpos de los demás y los vuelve a añadir cuando llegan, fuera de los
  combates.
- **Invitado.** Sus salidas siguen abiertas en exploración libre. Sus propios saltos se mantienen: el anfitrión acepta
  sus estados en el mapa nuevo.
- **Dónde está cada uno.** `CoopWhereabouts` (`apps/game/src/coop/roam/CoopRoam.hpp`) convierte la lista de jugadores
  (invitado) o los registros de la autoridad (anfitrión) en la lista del HUD de jugadores de otros mapas y en los avisos
  de zona.
- **Mapas de grupo.** `coop_group_maps` en las reglas de la historia (`StorySectionRules::coopGroupMaps`); el
  `StoryFieldLink` del invitado rechaza una salida o un cambio de mapa de script hacia uno mientras la entrada del
  anfitrión en la lista nombra otro mapa, con `online.coop.group_map`.
- **Interfaz.** La opción `coop_roam` (pestaña Juego), `online.current.coop_roam`, la orden `online_coop_roam`, la fila
  de información y el cambio de la pantalla de la sala (el anfitrión pulsa E, la tecla de pestaña siguiente, antes de
  empezar; la elección se guarda como `coop_roam`); textos en los nueve idiomas.

Fuera de F1 (de F2 en adelante, ver §11): que los invitados se vean en un mapa sin anfitrión, las ediciones en vivo allí, el guía
del mapa, los combates compartidos lejos del anfitrión, volver en el propio mapa, los marcadores del mapa del mundo.

Pruebas: `packages/game/coop/tests/authority_tests.cpp` (casos de exploración libre),
`packages/protocol/tests/codec/` (ida y vuelta del lobby y de la lista), `apps/game/tests/coop_roam_tests.cpp`,
`apps/game/tests/coop/world/` (sin recolocar al cambiar el mapa del anfitrión en exploración libre, un
reinicio sigue recolocando), `packages/session/tests/StoryAdapterRulesTests.cpp` (`coop_group_maps`).

## 11. F2 en detalle

- **Invitados juntos sin el anfitrión.** El anfitrión guarda el estado más nuevo de cada invitado
  (`CoopHostWorld::receive`) y, al ritmo de la instantánea, manda a cada invitado de un mapa en el que no está los
  estados de los demás que están allí (`CoopHostWorld::mapPlayers`, `MapPlayers`); cuando ya no queda nadie con él, una
  lista vacía lo dice una vez. En el invitado, `CoopMapPlayers` (`apps/game/src/coop/roam/CoopMapPlayers.hpp`) pone a
  cada jugador y compañero en una pista propia, medida con la secuencia de ese jugador, con sus clips (la replicación de
  w170), y `net/CoopPresent.cpp` la presenta en lugar de la instantánea del anfitrión mientras esta nombra otro mapa. Un
  jugador en una escena propia no se dibuja; uno del que el anfitrión no sabe nada desde hace un segundo (un enlace
  caído cuyo asiento espera) no se reenvía, así que nunca se queda congelado.
- **Ediciones de mapa en vivo por mapa.** En exploración libre el registro acepta las ediciones de puertas y mecanismos
  de un invitado en su propio mapa (`WorldLedger::setRoam`); el cambio nombra ese mapa y solo lo aplican los invitados
  que están allí. El anfitrión lo aplica en su campo solo en su propio mapa. `MapEditLog` guarda las ediciones en vivo
  de cada mapa ocupado (el valor más nuevo de una puerta, un rectángulo cerrado una vez): el invitado que llega a ese
  mapa las recibe (`MapEdits`, por lotes), el campo del anfitrión las toma cuando él llega a un mapa donde hay
  invitados, y un mapa en el que ya no queda nadie se descarta, así que se carga de nuevo como en el juego de uno.
  «Juntos» no guarda registro.
- **Figuras** (protocolo 27). Las [figuras](../formats/maps.md#figuras) de un mapa están donde dice el anfitrión, también
  en «Juntos»: la partida de un invitado lo pide (`WorldEditKind::MapFigure`, `MapFiguresHome`) y no mueve nada hasta que
  el cambio vuelve, así que nunca hay dos partidas con figuras distintas. El anfitrión rechaza un sitio donde en su campo
  no cabe, o uno pedido antes de ver el último movimiento de la figura. En un mapa donde no está solo conoce sus ediciones
  en vivo: rechaza un punto que tomó otra figura. Un invitado que carga un mapa con figuras pregunta dónde están
  (`MapFiguresAsk`) y las recibe como `MapEdits`; los cambios de los mapas donde no está van a su propio `FigureStore`
  (`apps/game/src/coop/world/CoopFigures.hpp`). Dos mapas con [las mismas figuras](../formats/maps.md#un-lugar-dos-mapas)
  comparten todo esto: cada edición de una figura nombra el mapa que las declara, aparte de las de las puertas y la
  historia, y la pregunta lleva el número del mapa donde está el invitado, así que el anfitrión conserva sus ediciones en
  vivo mientras haya alguien en cualquiera de los dos.
- **Jinetes** (protocolo 27). El estado de un jugador dice qué figura monta (`PlayerState::riding`, el número de la
  figura en el mapa que la declara); la instantánea del anfitrión lista quién monta las de su mapa y `MapPlayers` lleva
  el resto. Un asiento es del primer jugador cuyo estado aceptó el anfitrión en él, y del anfitrión si los dos subieron
  en el mismo tick (`apps/game/src/coop/world/CoopRiders.hpp`). Un estado en un asiento de otro se rechaza
  (`StateVerdict::SeatTaken`): tras tres, la corrección de siempre deja a ese jugador junto a la figura, sin montar y
  sin ningún empujón pendiente. El anfitrión tampoco acepta que otro mueva una figura montada. El asiento queda libre con
  el primer estado del jinete sin él, desde otro mapa o desde una escena propia, y cuando se va. Cada partida dibuja al
  jinete sobre su propia copia de la figura (`FigureRiders`), así que nunca se separan; un número que no conoce no sienta
  a nadie.
- **Reloj.** El cambio de mapa del propio anfitrión ya no detiene el reloj compartido en exploración libre
  (`SessionWorldClock::setRoamsFree`, `heldByOwnMapChange`): solo lo hacen sus scripts, como los de un invitado.
- **Mapa de la isla.** `WorldMapPlayer`, `worldMapPlayerMarks` (`apps/game/src/world_map.hpp`) y
  `WorldMapScreen::setPlayers` publican `world_map.players` y `world_map.player.<i>.*`; `WorldMapFriends` coloca hasta
  tres, uno al lado de otro cuando están juntos, y el documento dibuja sus marcadores y la lista. `RosterEntry.fighting` (del
  `PlayerState.fighting` de un invitado, de la pantalla de combate del anfitrión y de los luchadores de los combates
  compartidos) pone el punto en rojo.
- **Entrar tarde, salir, volver.** Un invitado que entra recibe la lista y la sincronización de la historia como antes,
  y luego las ediciones del mapa que informa. Un invitado que sale se quita del reenvío y del registro de ediciones; los
  demás de su mapa reciben la lista más corta. Volver a un mapa que quedó vacío lo carga de nuevo.
- **Fuera de F2 (F3):** los NPC y los objetos del suelo de un mapa sin anfitrión siguen siendo de cada invitado hasta
  que el guía del mapa los lleve; los combates allí siguen siendo en solitario.

Pruebas: `packages/protocol/tests/codec/` (`MapPlayers`, `MapEdits`, marcas de combate, direcciones),
`packages/game/coop/tests/authority_tests.cpp` (quién combate en la lista), `packages/game/coop/tests/world_state_tests.cpp`
(registro en exploración libre, `MapEditLog`), `apps/game/tests/coop/world/` (reenvío con dos invitados en un
mapa sin anfitrión, salida, «Juntos» sin cambios), `apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (ediciones solo en ese
mapa, al llegar, al llegar el anfitrión, descartadas al quedar vacío), `apps/game/tests/coop_map_players_tests.cpp`,
`apps/game/tests/world_map_tests.cpp`, `apps/game/tests/coop_host_clock_tests.cpp`.

## 12. F3 en detalle

- **Elección y relevo.** `MapLeads` (`packages/game/coop/src/CoopMapLead.hpp`) guarda a cada invitado
  oído en el último segundo en el orden en que llegó a su mapa; el primero de un mapa sin el anfitrión es su guía. Un
  guía que deja el mapa, deja la sesión o deja de oírse (`CoopHostWorld::MapPlayersQuiet`) pasa el puesto al siguiente
  por llegada; al volver se pone a la cola. El mapa del anfitrión no tiene guía invitado. El anfitrión elige al ritmo
  de las instantáneas (`CoopHostWorld::mapPlayers`, mediante `CoopRoamMaps`) y la lista de jugadores dice quién guía
  (`RosterEntry.lead`).
- **NPC.** La partida del guía manda sus NPC cada 3 ticks mientras otro jugador está allí
  (`CoopGuestWorld::leadNpcs`, `makeCoopLeadNpcs`); el anfitrión solo los toma del guía de ese mapa y en ese mapa, y
  reenvía los más nuevos a los demás de allí. El puente del seguidor los reproduce en una pista propia
  (`CoopHostView::presentedLeadNpcs`, que los suelta tras un segundo sin noticias) y `CoopNpcMirror` los refleja
  como refleja la instantánea del anfitrión. El guía no refleja nada: sus NPC son suyos.
- **Sin dobles.** Un invitado en un mapa sin el anfitrión que comparte con otro invitado también pide sus combates al
  anfitrión (`GuestBattles::setRoamShared`). En exploración libre una petición desde otro mapa es el combate propio del
  invitado aunque el anfitrión combata (`HostMoment::roamsFree`, `NotHere` antes que `Busy`); el anfitrión anota con
  qué enemigos combate ese invitado (`NpcEngagements`) y rechaza la petición de otro jugador con alguno de ellos
  (`Busy`) hasta que el primero deja de combatir, sale del mapa o no muestra combate en 5 segundos. De todos modos la
  sección de un NPC que retiene el evento de otro jugador se descarta antes (`CoopEvents::heldByOthers`), así que en
  juego el filtro atrapa los toques que llegan a la vez. Solo los enemigos que un combate quitó se avisan al anfitrión
  (`NpcsGone`, `CoopGuestWorld::noteFought`, aceptado aunque el escenario del combate aún oculte a los demás), que los
  reenvía a los demás de allí y a quien llegue después mientras alguien siga; un mapa que queda vacío carga de nuevo.
  El combate de un seguidor deja en paz los demás NPC del guía (`BattleScreen::setNpcsMirrored`): los que están fuera
  de su pantalla no salen del mapa y al terminar solo se van los enemigos.
- **Suelo.** La partida del guía lista su suelo para el anfitrión (`CoopGroundTracker`, `GroundItems` invitado →
  anfitrión); el anfitrión guarda la lista de ese guía (la descarta al cambiar de guía) y la manda a los demás de allí y
  a los que llegan. El `CoopGroundMirror` del seguidor guarda la lista del mapa en el que está; una recogida se reclama
  por el id del objeto y el anfitrión concede la primera (`CoopRoamMaps::grant`), avisa al guía (`GroundTaken`) y manda
  la lista más corta. Las recogidas del propio guía en un mapa compartido se reclaman igual.
- **Llega el anfitrión.** En el mapa del anfitrión ganan al momento su instantánea y su suelo; el guía de allí deja de
  serlo.

Fuera de F3 (F4): combates compartidos entre invitados en un mapa sin anfitrión (cada uno sigue en solitario), el
combate del guía reenviado por el anfitrión, el traspaso de las posiciones de los NPC cuando llega el anfitrión (saltan
una vez a las suyas).

Pruebas: `packages/game/coop/tests/map_lead_tests.cpp` (elección, relevo al salir y al caerse, mapa del anfitrión,
combates en curso), `packages/game/coop/tests/BattleRefereeTests.cpp` (juicio en exploración libre),
`packages/protocol/tests/codec/` (los tres tipos, `RosterEntry.lead`, direcciones),
`apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (reenvío de los NPC del guía, NPC quitados aun desde un invitado
en combate, el suelo del guía reclamado por el otro invitado y por ambos a la vez, relevo, llegadas, mapa vacío; un
invitado avisa solo de los enemigos que combatió y quita los que le avisan), `apps/game/tests/coop/world/` (el guía
manda sus NPC solo si comparte mapa), `apps/game/tests/coop_gameplay_bridge_tests.cpp` (reparto en anfitrión e
invitado).

## 13. F4 en detalle

- **Quién juega un combate.** En un invitado, `CoopLeadBattles` (`apps/game/src/coop/battle_view/CoopLeadBattles.hpp`)
  elige su papel cada tick: en un mapa de juego libre donde no está el anfitrión y que comparte otro invitado, el guía
  del mapa juega allí los combates y cada otro invitado los sigue. El `HostBattles` del guía hace el papel del anfitrión
  con un enlace de relevo por cada otro invitado (`CoopBattleLink`); el de un seguidor hace el del invitado con un solo
  enlace, hacia su guía. En otra parte los combates van al anfitrión como antes. Un papel tomado mientras corre su
  combate, o mientras espera una petición, se queda hasta que eso acaba, sea quien sea el guía del mapa entonces.
- **Relevo.** Cada mensaje de combate entre ellos viaja en un `LeadBattle` por el anfitrión, que solo lo pasa entre dos
  invitados sentados de una sesión de juego libre. El guía manda justo lo que mandaría el anfitrión (su propio
  compañero con el id del anfitrión); el seguidor cambia el id del anfitrión por el del guía al recibirlo
  (`swapBattlePlayers`), así que el compañero del guía se ve como del guía. Los fotogramas se recortan a un datagrama.
  Una petición que llega a una partida que ya no guía se rechaza con `NotHere` y quien la pidió lo combate por su cuenta.
- **Aliados y dificultad.** El guía coloca los compañeros de los otros invitados desde sus cuerpos en su campo, o desde
  sus poses dibujadas cuando no están en su campo (`CoopViews::coopStandingOf`). El combate escala con la dificultad
  cooperativa del anfitrión (un invitado la toma del lobby, `HostBattles::setSessionLevel`) y ayudan los invitados de
  ese mapa que no combaten, como en el mapa del anfitrión (`CoopGuestWorld::playersOn`).
- **El guía se va.** Un seguidor deja el combate del guía (`GuestBattles::hostLeft`, como cuando se va el anfitrión) en
  cuanto el guía dejó la sesión, en cuanto otro invitado guía el mapa y el guía lleva un segundo callado
  (`CoopLeadBattles::LeadQuiet`; cualquier mensaje del guía cuenta como noticia, F5), o tras 10 segundos sin noticias de todos modos (`RunnerQuiet`); vuelve a su campo y
  el siguiente combate de allí es del nuevo guía. Un guía cuyo seguidor se fue sigue sin él (`HostBattles::guestLeft`).
- **Llega el anfitrión.** El anfitrión guarda los `LeadNpcs` más nuevos de cada mapa sin anfitrión (5 segundos) y los
  NPC que un combate quitó allí (`CoopRoamMaps::handOver`). Cuando su propio mapa cambia a uno de esos, su campo coloca
  cada NPC una vez donde lo tenía la partida del guía y deja fuera los quitados hasta la siguiente carga
  (`CoopHostWorld`, 60 ticks); después los NPC del anfitrión son los del mapa y los invitados reflejan su instantánea.
  Un guía solo en su mapa sigue mandando sus NPC cada 30 ticks, para que el anfitrión los encuentre donde están.

Prueba en vivo (anfitrión en room08, dos invitados lejos): el guía juega un combate salvaje y un combate de historia
con el compañero del otro invitado al lado del suyo o ayudando; las dos partidas lo terminan juntas. Parar la partida
del guía a mitad de combate pasa el mapa al otro invitado, que deja el combate tras un segundo y toma el siguiente. El
anfitrión que viaja al mapa encuentra al enemigo salvaje donde lo tenía el guía.

Pruebas: `packages/protocol/tests/codec/` (ida y vuelta de `LeadBattle`, tipos internos erróneos,
direcciones, unicidad del tipo), `packages/game/coop/tests/BattleRefereeTests.cpp` (el compañero del guía visto como del
guía), `apps/game/tests/coop_lead_battles_tests.cpp` (el combate de un guía por el anfitrión hasta el otro invitado y
su orden de vuelta, el relevo solo en juego libre, un guía perdido, el rechazo de una petición, invitados que se
fueron), `apps/game/tests/coop/world/` (el ritmo de NPC del guía solo, el anfitrión que toma un mapa de su
guía).

## 14. F5 en detalle

- **De vuelta al asiento.** Cuando un invitado deja una partida en exploración libre, `CoopHostWorld::leave` guarda su
  pose más nueva como el sitio de su asiento si estaba en otro mapa que el del anfitrión. El asiento dura mientras la
  sala lo guarda (`CoopConnection::held`, los 5 minutos de gracia) o el invitado está volviendo (`keepSeats`, cada
  fotograma); un mundo que se va con su último invitado le pasa los sitios al siguiente (`seats`, `restoreSeats`). Un
  invitado que vuelve a entrar con ese id no queda junto al anfitrión: el siguiente tick del anfitrión le manda una
  corrección a ese mapa y sitio, y su cuerpo sale del campo del anfitrión. Un sitio en el mapa del anfitrión, o en un
  mapa de grupo (story.yaml: `coop_group_maps`, `setGroupMaps`), lo deja junto al anfitrión como a cualquiera que entra.
- **«Ir con {name}».** El mapa de la isla lleva, por cada otro jugador, su id y si este jugador puede ir con él ahora
  (`WorldMapPlayer::canGo`): este jugador está en el campo libre (sin combate, sin cambio de mapa, sin escena de
  muerte) y `coopTravelOpen` dice que ese jugador está en otro mapa abierto para él (uno de grupo solo con el anfitrión
  allí; el anfitrión va a cualquiera). La elección manda `world_map_go_to` con el id; `PlaySession` cierra el mapa y lo
  guarda para `takeCoopGoTo`. El anfitrión va él mismo (`CoopViews::moveCoopSelf` a la pose más nueva de ese
  jugador); un invitado manda `TravelAsk` y el anfitrión, tras revisar las mismas reglas con sus propios registros (el
  que pide informa de campo libre y no tiene un traslado pendiente), lo pone allí con una corrección
  (`CoopHostWorld::travel`). Un rechazo muestra `online.coop.go_to_closed`. En los dos casos la partida que llega se
  pone al lado de ese jugador, no encima: el sitio libre más cercano a un ancho de jugador y un paso, primero a sus
  lados, sin pared en medio, mirándolo (`ActorSpacing::spotBeside`), y el compañero detrás. Un invitado sabe que una corrección
  es esa porque cae en el mapa que pidió (`CoopGuestWorld::askedToGo`); el anfitrión toma sus estados desde allí como
  en cualquier llegada.
- **Traslados a otro mapa.** Un asiento o un «Ir con» ponen el paradero del invitado en el mapa nuevo al momento y lo
  mantienen allí hasta que sus estados llevan la época de la corrección, así que lo que aún informa desde el mapa viejo
  de camino nunca devuelve un cuerpo al campo del anfitrión (`CoopHostWorld::moveTo`).
- **Fotogramas lentos.** El anfitrión pasa un mapa a otro guía solo cuando el guía lleva `LeadQuiet` (3 segundos) y
  `LeadQuietPaces` (40) de sus propios pasos de instantánea sin noticias: un fotograma largo de la partida del guía, o
  de la del propio anfitrión, ya no le quita el puesto. Un seguidor cuenta cualquier mensaje de su guía como noticia
  antes de mirar su silencio.
- **Por defecto.** La opción «Exploración» de las salas empieza en libre (`ui/api/option_list/game_coop.lua`,
  `coop_roam`); el ajuste parecido al original conserva «Juntos».

Comprobación en vivo (cuatro partidas: el anfitrión y tres invitados, compilación de depuración, unos 35 minutos): los
invitados se separaron del anfitrión, dos en un mapa y uno en otro, cada mapa con su guía; los dos juntos lucharon una
batalla salvaje dirigida por su guía, la perdieron y despertaron en room08. El mapa de la isla mostró las
marcas de los otros jugadores y la fila «Ir con»; un invitado fue al mapa de otro invitado y el anfitrión fue al mapa
de un invitado, quitándoselo a su guía con los NPC donde estaban. Un invitado cuyo enlace cayó 20 segundos volvió a su
propio mapa, en el sitio donde lo dejó; un invitado que entró pasada la espera apareció junto al anfitrión. Paseos al
azar y cambios de mapa en las cuatro partidas siguieron sin cuelgues, sin guías rechazados y con las dos partidas de un
mapa compartido de acuerdo en sus NPC.

Pruebas: `packages/protocol/tests/codec/` (ida y vuelta de `TravelAsk` y unicidad del tipo),
`apps/game/tests/coop/world/` (un invitado de vuelta en su puesto, los estados viejos de camino, un puesto
retenido, un mapa de grupo y el mapa del anfitrión; «Ir con» según las reglas: a sí mismo, mapa de grupo, en combate,
un traslado pendiente, al anfitrión, juntos), `apps/game/tests/coop_roam_tests.cpp` (`coopTravelOpen`),
`apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (un tirón de la partida del guía o de la del anfitrión no le quita el
puesto), `apps/game/tests/coop_lead_battles_tests.cpp` (lo que llega tras un tirón cuenta antes que el silencio),
`apps/game/tests/coop_gameplay_bridge_tests.cpp` (un `TravelAsk` llega al mundo del anfitrión),
`packages/game/field/tests/OtherPlayersTests.cpp` y `apps/game/tests/coop/world/` (llegar al lado del jugador, de su
lado de una pared, y solo tras un «Ir con»).
