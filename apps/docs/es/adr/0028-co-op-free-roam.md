# 0028. Exploración libre en cooperativo: cada mapa lo simulan las partidas que están en él, un único mundo en el anfitrión

- **Estado:** Propuesta
- **Fecha:** 2026-11-28

## Contexto

En cooperativo el grupo va adonde va el anfitrión ([ADR 0024](0024-co-op-with-authoritative-host.md),
[cooperativo en línea](../architecture/multiplayer.md), decisión 2). Los jugadores quieren separarse y avanzar la misma
historia en sitios distintos a la vez. Cada partida de una sesión cooperativa ya ejecuta su propia copia del mundo del
anfitrión y sus propios scripts; solo los hechos compartidos, las reclamaciones y los montones pasan por el anfitrión.
El campo, la historia y el conjunto de NPC del anfitrión manejan un único mapa. Los detalles están en
[exploración libre en cooperativo](../architecture/coop-free-roam.md).

## Decisión

La exploración libre es una opción de la sala, la opción por defecto desde que pasó su ronda en vivo a cuatro
(«Juntos» sigue ahí). En exploración libre cada jugador puede estar en cualquier mapa. Un mapa lo simulan las partidas de los
jugadores que están en él: el mapa del anfitrión, el anfitrión como hoy; un mapa sin el anfitrión, la propia partida del
invitado, y un invitado **guía** cuando varios lo comparten (los demás reflejan sus NPC y entran en sus combates, con el
anfitrión de relevo). El anfitrión sigue siendo la única autoridad sobre el mundo (hechos, reclamaciones, montones, el
reloj, las partidas guardadas); unos pocos mapas de grupo (la mazmorra final y el final) solo admiten a un invitado
mientras el anfitrión está allí.

## Consecuencias

- En el anfitrión no se ejecuta nada nuevo para los mapas en los que no está; las charlas, los toques y los combates en
  solitario de un invitado siguen siendo locales e inmediatos.
- Se confía en el invitado para lo que cambian los scripts de su mapa, como ya se confía en él para su compañero y su
  bolsa; el registro del mundo sigue tomando solo hechos compartidos, en el orden del anfitrión.
- Varios invitados en un mapa sin anfitrión necesitan un guía (NPC, suelo, combates): hasta esa fase cada uno ejecuta su
  propia copia del mapa.
- La instantánea sigue significando «el mapa del anfitrión»; los jugadores de otros mapas viajan en un mensaje propio y
  la lista de jugadores dice dónde está cada uno.
- El trabajo llega por fases en una única rama; el juego en solitario y «Juntos» no cambian.

## Alternativas descartadas

- **El anfitrión simula fuera de pantalla todos los mapas ocupados:** el campo, la historia y la escena son de un solo
  mapa; varios mapas cargados costarían memoria y tiempo al anfitrión, y cada interacción de un invitado esperaría un
  viaje de ida y vuelta.
- **Lockstep de cada mapa entre sus jugadores:** el campo no es determinista entre máquinas (ADR 0024).
- **Un invitado guía su mapa sin el registro del anfitrión:** dos partidas escribirían el mundo; un reclutamiento o un
  cofre podrían tomarse dos veces.
- **Progreso de la historia separado por jugador:** el usuario quiere una única historia compartida que avance desde
  varios sitios.
