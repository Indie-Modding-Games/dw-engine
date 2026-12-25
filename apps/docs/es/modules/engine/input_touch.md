# input_touch

La pantalla táctil como dispositivo de entrada, sin SDL y sin dibujar: los controles táctiles (un mando virtual), el
desplazamiento con el dedo y su inercia, el gesto Select + Start del reporte de fallos y el reparto de la pantalla de un
plegable en el formato DS. Es un paquete de la capa `systems` (`packages/engine/input_touch`, headers como `<TouchPad.hpp>`,
espacio de nombres `dwe::input::touch`) sobre `core`, `platform` e `input`. El juego convierte los eventos de dedo de
SDL en `FingerEvent` (`apps/game/src/touch/finger_events.cpp`), dibuja los controles
(`apps/game/src/touch/touch_controls_drawer.cpp`) y les da la vibración corta del teléfono
(`apps/game/src/platform/android/Haptics.cpp`). Las reglas que cumple la disposición están en
[Controles](../../architecture/controls.md#controles-tactiles-android).

## Carpetas

| Carpeta | Qué contiene |
|---|---|
| `controls` | `TouchControls`, el stick virtual, el botón central y su abanico, la tabla de visibilidad por tipo y la tabla de disposición |
| `scroll` | `FlingScroller`, su ajuste (`FlingTuning`) y el objetivo que desplaza (`ScrollTarget`) |
| `report_chord` | `ReportChord`, Select + Start mantenidos para pedir un reporte de fallo |
| `ds` | `DsLayout`, `dsTarget` y `dsLayout`: cómo reparte la pantalla un plegable medio abierto |

## Controles táctiles

Lo que un teléfono o una tableta muestra en pantalla como un mando propio: un stick flotante bajo el pulgar izquierdo
(aparece donde cae el dedo en la mitad izquierda; un empuje corto anda, uno hasta el tope corre) y unos botones
redondos a la derecha. Los dedos sobre ellos se vuelven eventos `platform::GamepadAxisMoved` y `GamepadButtonChanged`
de un mando virtual (`TouchPadId`, con nombre `TouchPadName`; `connected()` lo anuncia), así que el juego los lee como
cualquier otro mando. Un dedo en otro sitio queda para el puntero, y `holdsFinger()` le dice al juego cuándo un toque es
de un botón para que no pase sus eventos de puntero.

- **Construcción.** `TouchControls(haptic)` recibe la vibración que suena al pulsar un botón (una
  `std::function<void()>`); el constructor por defecto no vibra, que es lo que usan las pruebas.
- **Dedos.** `handle(FingerEvent, out)` recibe el `Down`, `Move`, `Up` o `Cancel` de un dedo con su id y su posición
  normalizada a la ventana (0..1). `releaseAll()` suelta todos los botones (la ventana perdió el foco, o se ocultaron
  los controles).
- **Tipos de control.** Cada `Control` tiene un `ControlKind`: el botón central, Atrás, la burbuja contextual, la bolsa
  del combate, las píldoras Select y Start, una acción de menú y un elemento del abanico. El tipo decide cómo se atiende
  una pulsación (`setPressed` hace un switch sobre él) y cuándo se muestra el control: `control_visibility.cpp` es una
  fila por tipo, cada una un predicado sobre la escena (abanico abierto, menú abierto, combate, panel DS, cuidados
  visibles, acción), y un `static_assert` comprueba que cubre todos los tipos.
- **La acción del botón central.** `TouchAction` es lo que hace ahora el botón grande, y lo dice su icono: la mano
  (nada cerca: el cuidado del compañero), un bocadillo (alguien con quien hablar), una marca (un cartel o un objeto
  que leer o tomar, un menú que aceptar) y la caña de pescar.
- **Botón central y abanico.** `HubFan` es la pequeña máquina de estados del botón central: el abanico de cuidados
  (elogiar, regañar, dormir, bolsa, compañero) está cerrado o abierto, y el botón central y Atrás recuerdan qué
  significó su pulsación para que la suelta coincida (el central pulsado como confirmar manda una suelta de mando;
  Atrás pulsado para cerrar el abanico no manda ninguna). Su `placement()` dice dónde van los botones: `Field`,
  `Swapped` (algo con quien hablar, que leer o tomar al alcance con el abanico cerrado: la burbuja toma el sitio del
  central bajo el pulgar y el central el de la burbuja) o `Menu` (sobre un menú, un combate, la pesca o un título todos
  los botones bajan a la fila inferior de la ventana, lejos de las listas y la barra de ayuda del menú). Las órdenes
  del abanico (`PraiseCommand`, `ScoldCommand`, `SleepCommand`, `BagCommand`, `PartnerCommand`) se nombran una vez en
  `fan_commands.hpp`; `takeCommands()` da las pedidas desde la última llamada. Son los nombres propios del abanico, no comandos de UI:
  el juego traduce cada uno a su comando del contrato (`apps/game/src/touch/fan_command_routes.hpp`: `praise`, `scold`,
  `sleep`, y `open_partner_menu` en la página de objetos o de estado) y lo manda por el router de comandos mientras hay
  una partida.
- **Disposición.** `touch_layout.cpp` es una tabla de datos: una fila por control fijo (tipo, botón, tinte, tamaño y
  un ancla: el botón central, la fila inferior o el centro de arriba, más un desplazamiento en unidades), luego la fila
  generada de acciones de menú y el arco del abanico. Una unidad es el lado de un botón; `touch_constants.hpp` guarda
  todos los tamaños, distancias, tintes y tiempos. `layout(width, height)` coloca los botones para una ventana en
  píxeles; `frame().setArea` los limita a una parte de la ventana (la mitad inferior del formato DS; vacía es la
  ventana entera, y `inPanel()` dice cuál), y `frame().setSizing` guarda el tamaño y la opacidad del jugador. Ambos
  se aplican desde el siguiente `layout()`; `frame()` (`TouchLayout`) da también los controles y sus sitios.
- **Alcance.** `frame().reach()` es cuánto llega un dedo más allá del borde de un botón, en píxeles: los botones se usan al
  tacto, y dos botones cuyos bordes estén a menos del doble de eso compartirían dedos.
- **Menús.** El juego fija lo que muestra con `setScene(TouchScene)` en cada fotograma: `menuOpen` impide que un
  toque arranque el stick, así toda la pantalla es del menú, y `menuActions` muestra un botón por cada acción de mando que pide el menú abierto, hasta
  `MaxMenuActions`; se fija cada fotograma desde el menú abierto. `menuActionButtons(map, actions)` convierte las
  acciones que declara el menú (`Ui::promptActions`) en esos botones: los que un pulgar no puede hacer ya (Aceptar y
  Atrás son el central y Atrás, la cruceta es el toque del menú, Select y Start son las píldoras), primero los gatillos
  superiores y luego los botones frontales, cada uno una vez.
- **El stick.** `VirtualStick` toma el dedo que cae en su zona (la mitad izquierda, o la franja bajo un menú en el
  panel DS), manda los ejes pasada una zona muerta y `walk` en un empuje corto, sigue al dedo cuando se aleja, y manda
  ejes a cero al soltarlo. `stick()` da lo que se dibuja: el sitio de reposo y, mientras se sujeta, el centro y la
  palanca. En el panel DS, y sobre un menú, no se dibuja la pista de reposo (taparía la barra de ayuda del menú); el
  stick sigue arrancando bajo el pulgar.
- **Desvanecido.** `IdleFade` da lo visibles que son los botones: del todo mientras se toca la pantalla, y un contorno
  tenue unos segundos tras el último toque, para no tapar el juego. También suaviza el brillo de cada botón, la
  animación de pulsación (`Control::glow`, 0..1).

## Editor del diseño

El jugador puede mover y cambiar el tamaño de los controles táctiles (Android). El panel de ajustes de la consola táctil
tiene **Diseño**: el juego sigue corriendo debajo, los controles se muestran como en el campo, y un dedo sobre un
control lo elige (se ilumina) y lo arrastra. La barra de arriba cambia el tamaño del elegido (**Más pequeño**, **Más
grande**, del 60 % al 160 % en pasos del 10 %), separa su grupo para que cada botón se mueva solo o lo vuelve a unir
(**Separar / unir**) y devuelve esta orientación a como la coloca el juego (**Restablecer**). **Listo**, o Esc, guarda
el diseño en el archivo de ajustes. Horizontal y vertical guardan cada una su diseño; al girar el teléfono se ve el otro.

- **Grupos.** `TouchLayoutTweaks` (`src/controls/TouchLayoutTweaks.hpp`) va encima de la tabla fija: el grupo del hub
  (hub, Atrás, burbuja, bolsa de combate y el abanico alrededor), las píldoras (Select, Start, con las acciones del menú
  siguiendo su centro) y el lugar de reposo del stick. Un grupo se mueve y escala entero; separado, los botones del hub
  y de las píldoras llevan cada uno su propio desplazamiento y tamaño encima del del grupo. La fila de acciones del
  menú no se mueve.
- **Unidades.** Los desplazamientos van en unidades del diseño (el lado de un botón, `frame().unit()`), así un diseño
  se ve igual en otra pantalla. `applyTweaks` corre después de `layoutShapes` dentro de `TouchLayout::fit`, así el
  alcance, la zona del stick y el dibujo siguen a los botones movidos.
- **Archivo.** `app.touch_layout` en el archivo de ajustes, una línea: `touch1`, luego `L` y `P`, cada una con los tres
  grupos (`x y escala`), las tres marcas de separado (`0`/`1`) y los seis ajustes propios (hub, Atrás, burbuja, bolsa
  de combate, Select, Start). Una línea que no se lee queda en el registro y se usa el diseño fijo; sin línea, el diseño fijo.
- **Lado del juego.** `TouchHud::startEditing` manda los dedos a `TouchLayoutEditor` en vez de a los controles (los
  eventos del ratón se descartan mientras se sujeta un control); `TouchLayoutController`
  (`apps/game/src/touch_hud/TouchLayoutController.cpp`) responde a los comandos de la barra (`touch_layout_edit`,
  `_resize`, `_split`, `_reset`, `_done`). La barra es el documento `touch_layout_editor`, con un aspecto en cada skin.

## Desplazamiento con inercia

`FlingScroller` es una sola física de desplazamiento con el dedo que comparten las listas de la UI (RmlUi) y la pantalla
del primer arranque (Dear ImGui). Mueve un `ScrollTarget` (`offset()`, `maxOffset()`, `scrollTo()`) que cada lado
adapta: `ui::TouchFling` (`packages/engine/ui/src/UiTouchFling.hpp`, que mueve `RmlTouchScroll` en
`packages/engine/ui_rmlui/src/touch_scroll/`) y `ImGuiTouchScroll::dragWindow` en
`apps/game/src/touch/ImGuiTouchScroll.cpp`.

- `press` recuerda dónde cayó el dedo; `move` devuelve `DragStep::Started` en el movimiento que pasa el umbral (a lo
  largo del eje de desplazamiento, y al menos tanto a lo largo como de través), `Continued` después y `None` antes.
- Al arrastrar, el desplazamiento sigue al dedo desde la pulsación (`DragAnchor::Press`) o desde el último movimiento
  (`LastMove`), limitado al contenido. Cada movimiento mide la velocidad, suavizada por `keptSpeed` y limitada a
  `maxDragSpeed`, sobre el tiempo desde el último desplazamiento o desde el último movimiento (`SpeedWindow`), nunca
  menor que `minSampleSeconds`; una medida sin tiempo se descarta.
- `release` lanza la inercia si el dedo se movió y soltó a menos de `maxRestSeconds` de su último movimiento con al
  menos `minFlingSpeed` (limitada a `maxFlingSpeed`); si no, se para. `coast(target, seconds)` mueve la inercia y la
  frena por `e^(-decayPerSecond t)`; se para bajo `stopSpeed`, cuando un paso no puede moverse, o en un extremo con
  `stopAtEdge`.
- `stopFling()` acaba la inercia (un giro de rueda, una pulsación nueva); `stop()` olvida también la pulsación.

Cada lado guarda sus propios números:

| Ajuste | Listas de la UI (`RmlFlingTuning`) | Primer arranque (`ImGuiFlingTuning`) |
|---|---|---|
| Umbral de arrastre | 10 dp (por la densidad al pulsar) | El del llamador, en píxeles |
| Regla de eje | A lo largo al menos tanto como de través | Solo vertical (de través es 0) |
| Ancla del arrastre | Último movimiento | Pulsación |
| Ventana de velocidad | Desde el último desplazamiento | Desde el último movimiento |
| Medida más corta | Ninguna (las medidas sin tiempo se descartan) | 1/240 s |
| Velocidad conservada por medida | 0,5 | 0,4 |
| Velocidad máxima al arrastrar | Sin límite | 7000 px/s |
| Reposo máximo antes de soltar | 0,08 s | Sin límite |
| Velocidad mínima de inercia | 300 px/s | 30 px/s |
| Velocidad máxima de inercia | 8000 px/s | 7000 px/s |
| Frenado | `e^(-4.5 t)` | `e^(-3.5 t)` |
| Velocidad de parada | 30 px/s | 30 px/s |
| Se para en un extremo | No (se para cuando un paso no puede moverse) | Sí |

## El gesto del reporte de fallos

`ReportChord::tick` recibe en cada tick si Select y Start bajaron y si están abajo. Cada uno abre un menú por sí solo,
así que una pulsación espera `GraceSeconds` antes de pasar (`ReportChordStep::select`, `start`); si el otro se une en
ese tiempo no pasa ninguno, y cuando los dos se han mantenido `HoldSeconds` el paso dice `report` (una vez por
pulsación). Desactivado, toda pulsación pasa directamente. Ver [Controles](../../architecture/controls.md).

## El formato DS

Un plegable medio abierto (su bisagra de 30° a 147,5°: medido en un plegable cuyo sensor va de 5° en 5°, marca 145°
en la postura DS y 155° bien abierto) con su pantalla grande en vertical (al menos 1400 píxeles de ancho y más alta que
ancha) se juega como una DS: el juego ocupa la mitad de arriba, una franja de bisagra tapa el pliegue y la mitad de
abajo es el panel acompañante y los botones táctiles. `dsTarget(width, height, angle)` es 1 en esa postura y 0 si no, y
`dsLayout(width, height, progress)` da las filas en píxeles desde arriba de la ventana (`gameHeight` redondeado a 16,
`hingeTop`, `hingeHeight`, `panelTop`, `panelHeight`); un progreso menor que 1 junta las mitades (el juego pasa
`dsTarget` tal cual). Con un menú abierto en el panel, su `MenuBandFraction` inferior queda libre:
ahí viven el stick y los botones contextuales, así el compañero sigue andando en la mitad del juego mientras se lee el
menú.

El ángulo de la bisagra, la batería y el contador de sacudidas vienen de Android
(`apps/game/src/platform/android/DeviceSensors.cpp`, ver [Android](../../architecture/android.md)).

## La zona segura

`frame().setArea(area, insets)`, con lo que entra cada lado (izquierda, arriba, derecha, abajo), coloca los botones y el stick en la parte de la ventana (o del
panel DS) que no tapan ni un recorte ni una barra del sistema; la medida de un lado se corta a un cuarto de la ventana. El
stick sigue empezando con un dedo en la propia franja del recorte. El juego pregunta al sistema en cada fotograma
(`platform::Window::safeInsets`, `SafeArea` en `apps/game/src/platform/`) y da las mismas medidas al
[HUD](../../architecture/ui.md#la-zona-segura). El comando de consola `safe_area("90 0 0 0")` las inventa, izquierda,
arriba, derecha y abajo en píxeles, y `safe_area("")` vuelve a las del sistema.

## Pruebas

`dwe_input_touch_tests`: la física de la inercia (`tests/scroll`), la disposición de los controles contra una tabla de
formas de ventana en cada estado y los ajustes del jugador con su texto (`tests/controls`, descrita en
[Controles](../../architecture/controls.md#controles-tactiles-android)), el gesto del reporte (`tests/report_chord`) y
el reparto DS (`tests/ds`). El ajuste propio de la UI se fija en `packages/engine/ui/tests/touch_scroll_tests.cpp`.
