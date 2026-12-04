# input

Entrada por acciones ([ADR 0014](../../adr/0014-gamepads-and-input.md)). El juego pregunta por acciones (`confirm`, `move_left`…), nunca por teclas o botones. `ActionMap` dice qué entradas producen cada acción; `InputState` guarda su valor en cada tick y qué dispositivo se usó por última vez.

`input` es la cabeza de la familia de entrada ([Controles, «Paquetes de entrada»](../../architecture/controls.md#paquetes-de-entrada)): `InputState` pasa cada evento de la plataforma al paquete de dispositivo dueño de él, [input_keyboard_mouse](input_keyboard_mouse.md) o [input_gamepad](input_gamepad.md), y convierte lo que estos informan en acciones. Los ids de acción de `defaultActionMap` son constantes en `dwe/input/action_ids.hpp` (`actions::Confirm`, `actions::Walk`…), y los códigos de tecla están en `dwe/input/keys.hpp`.

En el campo se corre por defecto, como en el original; `walk` (Mayúsculas, o en el mando el botón superior derecho R1) se mantiene para andar. El cuadrado del mando ya no anda: es solo `extra`, así que mantenerlo no mueve al jugador (apps/docs/architecture/controls.md).

`confirm` tiene dos teclas de teclado: **Espacio** (la que muestran los avisos) e **Intro**, y se añade **F** como alias moderno de «usar/interactuar», junto a `WASD`; en el mando es el Sur. En la caja de nombres `F` escribe «f» en lugar de confirmar (el texto va antes que las acciones), así que allí se confirma con Intro.

`alt` y `extra` son los otros dos botones frontales del mando original (○ y □; `dw/input.h: ALT_BUTTON` y 0x80). En el mando `alt` va en el botón norte, porque el este es `cancel`, y `extra` en el oeste; en el teclado usan **`E`** (`alt`) y **`Q`** (`extra`), ambas dentro del racimo `WASD`. En la caja de nombres esas letras se escriben en lugar de disparar la acción (el texto se procesa antes, `flow/options/NamingBox.cpp: NamingBox::press`), así que los atajos «Atrás» y «borrar todo» solo están disponibles en el mando; en teclado se cubren con las flechas del grid y `Retroceso`. Ver [Controles](../../architecture/controls.md).

`defaultActionMap` trae también acciones de las vistas de desarrollo (`dwe-game --map`): `debug_time_day`, `debug_time_dusk` y `debug_time_night` (teclas 1, 2 y 3) cambian la hora del día del mapa y `debug_next_map` (N) pasa al siguiente mapa de la lista. `report_bug` (F12) guarda un [reporte de bug](../../guides/vertical-slice.md#reportar-un-bug-f12) de la partida. `debug_map_overlay` (F3) enciende y apaga la [capa de depuración del mapa](../../guides/remote-control.md#capa-de-depuración-del-mapa).

`menu` (Tab, o el botón norte en el mando) abre el menú de pausa en el campo. **En batalla abre directamente la bolsa del domador** (antes se lanzaba con `cancel`): el mismo botón, misma acción, contexto distinto (apps/docs/architecture/controls.md).

`settings` (`Esc` o `F10` en teclado, Select/Back en el mando, que el original no usaba en el campo) abre el menú de
pausa directamente en su página de opciones, también desde la pausa de Start, y la cierra si ya estaba abierto en ella
([opciones en partida](../apps/game.md#opciones-en-partida)). `Esc` vino del `cancel`, que pasó al par `Ctrl` (con
`Retroceso`, el clic derecho y el Este del mando como estaba): ver [Controles](../../architecture/controls.md).

Otras acciones del mapa por defecto: `pause` (P, Start en el mando), `world_map` (M o el botón superior izquierdo
L1: abre el [mapa de la isla](../apps/game.md#mapa-de-la-isla)), `tab_previous` y `tab_next` (Q y E, L1 y R1) para pasar de
pestaña en los menús, `battle_speed` (R o el gatillo derecho: cambia un combate entre la velocidad del original y el doble, con la [opción de combates rápidos](../apps/game.md#opciones-en-partida)), `help` (H o el gatillo izquierdo: las reglas del [trabajo en la tienda](../../reference/shop-job.md)) y `debug_console` (`º` o F1) para la [consola de desarrollo](debug.md).

## Andar en una pantalla táctil

`walk` también está vinculado al clic del stick izquierdo del mando: el stick de los controles táctiles lo pulsa para un empuje suave. No pueden mantener el botón superior derecho (R1) para eso, porque en los menús ese botón es la pestaña siguiente.

En una pantalla táctil (`InputState::setTouchScreen`) el sistema convierte los dedos y su tecla de atrás en eventos de puntero y de tecla. Eso no quiere decir que el jugador tenga teclado, así que nunca cambian los avisos a él: los avisos siguen siendo los de los controles táctiles (un mando de la familia táctil, en uso nada más conectarse) o los de un mando real en cuanto se usa uno.
