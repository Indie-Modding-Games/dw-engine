# Calidad de vida

Pequeñas mejoras del motor que ahorran al jugador idas y vueltas por los menús. Cada una es una opción, activa por
defecto, que la página de opciones no enseña: se apaga desde [más opciones](../modules/apps/game.md#mas-opciones) del
menú de desarrollo (guardada en los ajustes del usuario). Ninguna cambia una regla del original: solo muestran lo que
el juego ya sabe, o llegan antes a ello.

## Menú de cuidados

Opción `care_menu`. La acción `care` (C, cruceta arriba en el mando) abre sobre el campo una lista corta con solo lo
que el compañero necesita ahora, lo más urgente primero: hambre, sueño, baño, cansancio, herida, enfermedad, PV bajos,
PM bajos y una regañina que contaría. Como el mapa de la isla, detiene el campo mientras está abierto (ningún
combate empieza debajo).

- **Orden.** Primero las filas urgentes y luego el resto. En cada grupo las necesidades con plazo van por lo pronto
  que hacen un daño duradero (`game::partner::needDeadlinesOf`, el mismo orden que la burbuja apilada), los empates en
  el orden de la burbuja original; luego PV y PM bajos, las necesidades sin plazo y la regañina. Así unos PV bajos
  urgentes quedan encima de un hambre que aún no es urgente. `screens::careMenuViewOf` la construye; la UI solo la
  dibuja.
- **Urgente.** Una necesidad que hace daño dentro de la próxima hora de juego, la enfermedad y los PV bajos. Mientras
  haya una urgente, el HUD enseña un pequeño aviso sobre el botón del menú; un clic abre el menú.
- **Filas.** El hambre abre la bolsa con la comida, la herida y la enfermedad con las medicinas, los PV y PM bajos con
  los objetos que los curan (`partner_menu.filter`; los tipos salen del efecto de cada objeto,
  `screens::careKindsOf`). La fila de la regañina regaña. Sueño, baño y cansancio solo explican qué hacer.

Se abre donde podría abrirse el mapa de la isla: en el campo, con el juego en marcha, sin menú ni escena por medio.

## Burbujas de cuidado

Opción `care_bubbles`. La burbuja del compañero también enseña PV bajos y PM bajos (menos del 30% del máximo), con el
corazón de la batalla para los PV y su orbe para los PM, para que nunca se confundan, y un "!" mientras una regañina contaría más (`MoodState::scoldBoost`). Van
detrás de las necesidades del original y se turnan con ellas, o se suman a la burbuja apilada.

## Esprintar

Opción `sprint`. Mantener la acción `sprint` (Alt izquierdo, gatillo derecho del mando) mientras se corre mueve al
jugador 1,4 veces más rápido (`SprintSpeedFactor`). Andar (Shift) manda sobre ella. Solo esprinta el jugador local:
en cooperativo los comandos de los invitados no la llevan.

## Filtro de la bolsa en combate

Opción `battle_bag_filter`. En combate la bolsa solo lista los objetos que el combate puede usar
(`bag.slot.<i>.usable`, el color de combate del objeto), juntos. Desactivada, lista toda la bolsa como el original.

## PV y PM en el menú

Opción `menu_vitals`. El menú del campo (Tab, el botón triángulo del mando) enseña los PV y PM del compañero en una
caja pequeña bajo la suya: el icono de cada uno, actual/máximo y una barra. Lee los del HUD del campo
(`hud.pool.<i>.value` y `.max`, `partner.status()`) y los sigue mientras el menú está abierto. Desactivada, el menú es
solo el del original.

## Burbuja de la granja

Opción `farm_bubble`. En File City una burbuja quieta con carne flota sobre el granjero de la carne mientras espera
una cosecha, así el jugador sabe que hablar con él le dará carne. Sigue la propia charla del granjero (script 207,
sección 11, a la que llega cada versión de la ciudad por el NPC 6): hay cosecha cuando ha pasado un día desde la
última carne (variable 31), o antes de la primera charla, que da carne enseguida (ninguno de los disparadores 74, 225
y 246 puesto). Se oculta mientras corre un script, así nunca cuelga sobre el diálogo del granjero. `FarmBubble.hpp`
la decide y publica `hud.farm.*`; el HUD la dibuja (`field.farm_bubble()`).
