# input_gamepad

Los mandos, uno de los paquetes de dispositivo de [input](input.md) ([Controles, «Paquetes de entrada»](../../architecture/controls.md#paquetes-de-entrada)).

## Estado de los mandos

`Gamepads` guarda los mandos conectados (`connected()`, cada uno con su id, familia y nombre), los botones y ejes que tiene pulsados cada uno, y si se perdió un mando en este tick (`lost()`, para que el juego pueda pausar). Todos los mandos mueven las mismas vinculaciones, `ButtonBinding` y `AxisBinding` (que `input` nombra como `input::GamepadButtonBinding` e `input::GamepadAxisBinding`); el valor de una vinculación es el más fuerte entre los mandos. Los eventos de un mando que no está conectado se ignoran.

Una vinculación de eje es una mitad del eje: `direction` 1 para la mitad positiva (derecha, abajo, un gatillo apretado) y -1 para la negativa. La zona muerta (`DefaultDeadzone`, 0,2 de cada mitad desde el centro salvo que el jugador ponga otra) se ignora y el resto se reescala a 0..1. Una acción está pulsada desde `DownThreshold` (0,5), y una mitad de stick que lo cruza es una pulsación de esa mitad (`AxisMove::pressed`), medida igual. Salir de la zona muerta significa que el jugador está usando ese mando (`AxisMove::active`); `use` hace de su familia la última, que elige los avisos.

## La tabla de familias

`gamepad::FamilyTable` (`dwe/input/gamepad/family_table.hpp`) tiene una fila por cada `platform::GamepadFamily`, en su orden, y es el único sitio que dice lo que el motor sabe de una familia; `familyInfo(family)` lee una fila (la genérica para un valor desconocido) y `buttonSymbol(family, button)` lo que una familia imprime en un botón.

| Columna | Uso |
|---|---|
| `id` | El nombre de la familia en las etiquetas (`prompt.family.<id>.<button>`) y en los scripts (`input.gamepad_family()`) |
| `label` | Su nombre en la ventana de entrada de la UI de depuración |
| `faceStyle` | Cómo marca sus botones frontales: letras, las cuatro formas del mando del original, o solo su posición |
| `stickClickMark` | Cómo se leen sus clics de stick: `LS`/`RS`, o `L3`/`R3` |
| `usedOnConnect` | En uso nada más conectarse: los controles táctiles son el dispositivo de una pantalla táctil antes de que se apoye el primer dedo |
| `buttonSymbols` | Lo que imprime en un botón: las marcas propias de Start y Select, y el confirmar (`@accept`, una marca de visto) y el atrás (`@back`, una flecha) de los controles táctiles en los botones frontales sur y este |

Los avisos (`ui/src/prompts.cpp`), los glifos dibujados (`ui/src/glyph_art.cpp`, los símbolos de `dwe/input/gamepad/symbols.hpp`), la UI de depuración y los scripts leen la tabla. Una familia nueva es un valor nuevo de `GamepadFamily` y una fila nueva. `InputState` lee `usedOnConnect` cuando se conecta un mando. Los ids USB que toma prestados un mando virtual de una familia (`Platform::attachVirtualGamepad`) se quedan en `platform`: conecta el mando y está por debajo de este paquete, y nada más los usa.
