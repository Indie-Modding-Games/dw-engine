# input_keyboard_mouse

El teclado y el ratón, uno de los paquetes de dispositivo de [input](input.md) ([Controles, «Paquetes de entrada»](../../architecture/controls.md#paquetes-de-entrada)).

`KeyboardMouse` guarda las teclas y los botones del ratón pulsados, dónde está el puntero y si el jugador lo movió en este tick. `InputState` le pasa los eventos de tecla, de botón del ratón, de puntero y de rueda, y perder el foco suelta todo lo que tiene pulsado. Lee el valor de sus dos tipos de vinculación, `KeyBinding` y `MouseBinding`, que `input` nombra como `input::KeyBinding` e `input::MouseBinding`.

## El puntero

Una ventana vuelve a informar del puntero al recibir el foco, sin que el jugador toque el ratón. Solo un informe a 2 píxeles o más del anterior cuenta como movimiento (`movePointer` devuelve true): ese movimiento cambia los avisos al teclado y ratón y hace que `pointerMoved()` sea true hasta que acaba el tick. `notePointer` coloca el puntero por un movimiento que la UI se quedó para sí, para que un clic posterior caiga donde está el puntero, sin contarlo como movimiento del jugador.
