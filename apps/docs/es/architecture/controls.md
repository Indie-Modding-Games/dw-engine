# Controles

Qué acciones ofrece el motor, qué las dispara en cada dispositivo y cómo se usan según el contexto. Es la
referencia del mapa de acciones (`defaultActionMap`) y de los comportamientos por documento. La bolsa en batalla
se abre con `menu` (igual que en campo) y el teclado está en el racimo `WASD`; `Esc` abre las opciones y `cancel` va en
`Ctrl` ([más abajo](#esc-abre-las-opciones-cancel-va-en-ctrl)).

## Principios

Un mismo botón físico debe significar siempre lo mismo dentro de una familia:

- **`confirm`** — aceptar / elegir / avanzar. Nunca abre menús nuevos.
- **`cancel`** — volver / cerrar / deshacer. Nunca abre nada.
- **`menu`** — el menú del contexto. En campo, el menú de pausa completo (bolsa, compañero, opciones, guardar,
  salir). En batalla, el menú de batalla: solo bolsa y opciones, sin guardar ni salir.
- **`pause`** — congela el tiempo. Está disponible donde hay una partida en marcha.
- **`walk`** — modificador mantenido. No debe compartir botón con ninguna acción pulsada.
- **`alt` / `extra`** — acciones secundarias ligadas al mando original (○ y □). Solo se usan donde el contexto
  las lee. En el mando `alt` comparte el norte con `menu` (en la pesca y la tienda de cartas se lee mantenido
  —`isDown`— y ahí `menu` no abre nada); es una excepción consciente. En el teclado están en el racimo `WASD`,
  fuera de `Inicio`/`Supr`.

Además, dos reglas prácticas para el teclado:

- **Teclas modernas, jugables con una o dos manos.** Las acciones frecuentes van en el racimo de `WASD` y sus
  vecinos (`Q` `E` `R` `F` `C` `V` `X` `Z`, `Tab`, `Espacio`, `Shift`, `Ctrl`), no en filas de función ni en teclas
  de navegación del documento (`Inicio`, `Fin`, `Supr`, `RePág`).
- **Cuidado con las teclas que escriben texto.** El mapa de acciones usa teclas sueltas, sin modificadores. La caja
  de nombres (`flow/options/NamingBox.cpp`) procesa el texto **antes** que las acciones (`NamingBox::press`: *"its keys are also the
  movement and confirm actions"*), así que una letra asignada a una acción **se escribirá** al nombrar y no
  disparará la acción en esa pantalla. Por eso `E`/`Q` no
  disparan `alt`/`extra` en esa caja (ver la nota bajo el mapa).

Los avisos en pantalla se generan a partir de la acción (`ui::promptControl`), no del botón, así que reasignar
no rompe las pistas del jugador. El dispositivo usado por última vez decide el glifo que se muestra. Un
modificador asignado a sus dos lados (cancelar con los dos Ctrl, caminar con los dos Mayús) se nombra como el par:
el aviso dice «Ctrl», no «Ctrl izq.», que además cabe en las filas de avisos estrechas (la del árbol de evolución).

## Mapa actual de acciones

Fuente única: `packages/engine/input/src/default_action_map.cpp:defaultActionMap`. La primera vinculación de una acción es la
que muestran los avisos.

| Acción | Teclado | Ratón | Mando | Uso |
|---|---|---|---|---|
| `confirm` | Espacio, Intro, **F** | Clic izq. | Sur | Elegir comando (batalla), aceptar, avanzar cajas de texto, clic del elemento enfocado. `F` es el alias de «usar/interactuar» junto a `WASD`; `Espacio` es el que muestran los avisos. |
| `cancel` | Ctrl izq./der., Retroceso | Clic der. | Este | Volver / cerrar. `Esc` se liberó para `settings` (el menú clásico de pausa del PC); los avisos muestran el Ctrl. |
| `menu` | Tab | — | Norte | Menú de pausa en campo; **en batalla abre la bolsa**. |
| `pause` | P | — | Start | Congela el tiempo; la caja de pausa se abre también desde batalla. Se quitó la tecla multimedia «Pausa». |
| `settings` | Esc, F10 | — | Back | Opciones en partida: abren el menú de pausa directo en su página de opciones, y lo cierran si ya estaba ahí. Durante la pausa de Start la terminan, también donde las opciones están cerradas (un combate). El aviso bajo la caja de pausa nombra las teclas del dispositivo. |
| `world_map` | M | — | LeftShoulder | Mapa de la isla. Mejora de dwe; sin uso en el original. |
| `care` | C | — | Cruceta arriba | Menú de cuidados en el campo ([calidad de vida](../guides/quality-of-life.md#menu-de-cuidados)). Mejora de dwe. |
| `scoop` | **X** | — | Cruceta abajo | Recoge la pila de caca al alcance con el kit, sin abrir el menú de cuidados ([cuidado de la caca](../reference/poop-care.md)). Solo con la opción de limpieza activa y el kit en la bolsa. Mejora de dwe. |
| `sprint` | Alt izquierdo | — | Gatillo derecho | Mantenido mientras corre: un 40% más rápido ([calidad de vida](../guides/quality-of-life.md#esprintar)). Mejora de dwe. |
| `move_left/right/up/down` | A/D/W/S o flechas | - | Stick izq. | El movimiento del campo, y también las direcciones de los menús (`nav_*`). La cruceta del pad no anda. |
| `nav_up/down/left/right` | Flechas, y las teclas de `move_*` (W/A/S/D) | - | Stick izq., cruceta | Las direcciones de los menús en todas las pantallas. Las teclas de movimiento siguen la asignación de `move_*` del jugador. Tres sitios las guardan para otra cosa: un combate Folder (las posturas), la mesa del duelo de cartas (D es la carga) y un campo de texto, donde son letras; ahí también valen las flechas y el stick. Los avisos nombran las flechas. |
| `cross_up/down/left/right` | - | - | Cruceta | La cruz del mando como direcciones de los menús, en todas partes menos en un combate Folder, donde elige las posturas; uno Clásico no las tiene, así que ahí mueve el cursor (`stancesTakeDirections`). |
| `battle_stance_aggressive/hold/distance/defend` | W/A/S/D | - | Cruceta ↑/←/→/↓ | Las posturas de un combate Folder, en las direcciones de la cruz (Agresiva arriba, Mantener a la izquierda, Distancia a la derecha, Protegerse abajo). Dan la orden de la tira directamente; con un menú abierto no hacen nada. |
| `battle_slot_1/2/3/4` | 1 / 2 / 3 / 4 | - | - | Las ranuras de las técnicas de un combate Folder, en el orden equipado (el botón de la ranura nombra su número). Comparten teclas con `debug_time_*`, cuyas vistas están en otra parte. |
| `battle_target` | G | - | **RightShoulder (R1)** | El siguiente enemigo de un combate Folder (el Cambiar de la tira). G no comparte tecla; el `walk` de R1 es del campo. |
| `card_charge` / `card_redraw` / `card_look` / `card_menu` | D / C / V / Esc | — | L1 / R1 / Oeste / Back | Solo en el [duelo de cartas](../modules/game/card_duel.md#la-pantalla-del-duelo): una carta como puntos, otra mano, ver de cerca, y cerrar o el menú del duelo. Comparten teclas con el campo y la batalla, que están en otra parte. |
| `deck_remove` / `deck_side` / `deck_filters` / `deck_complete` | Supr / Tab / V / A | — | Oeste / Norte / L2 / R3 | Solo en el [constructor de mazos](../modules/game/card_duel.md#el-constructor-de-mazos): una copia fuera del mazo, de las cartas al mazo y vuelta, los filtros, y llenar los sitios libres. Comparten teclas con el campo, que mientras tanto está quieto; la A no es ahí una dirección. |
| `deck_rename` / `deck_menu` / `deck_page_previous` / `deck_page_next` | R / M / RePág, rueda / AvPág, rueda | — | — / R2 / Stick derecho arriba / Stick derecho abajo | Solo en el constructor de mazos: el nombre del mazo, su menú (usar, completar, nombre, copiar, nuevo, borrar) y las páginas de cartas. `tab_previous`/`tab_next` pasan de un mazo a otro. |
| `map_zoom_in` / `map_zoom_out` | + / − (también en el teclado numérico), Re Pág / Av Pág, rueda del ratón | — | R2 / L2 | Solo en el [mapa del mundo](../modules/apps/game.md#mapa-del-mundo): más cerca o más lejos. Las teclas + y − son las de los teclados de EE. UU., español y alemán. |
| `map_home` / `map_goal` / `map_filters` / `map_search` / `map_legend` / `map_friend` / `map_back` | H / G / V / B / L / Tab / Esc | — | L3 / Norte / Oeste / R3 / Back / R1 / — | Solo en el mapa del mundo: volver al jugador, marcar o quitar el destino, filtros, buscar, leyenda, el siguiente amigo, y un paso atrás, que en Android es también el botón atrás del sistema. Comparten teclas con el campo, que mientras tanto está quieto. |
| `map_pan_left/right/up/down` | arrastrar con el ratón | — | Stick der. | Solo en el mapa del mundo: lo mueve. Las flechas, la cruceta y el stick izquierdo pasan de lugar en lugar (`nav_*`). |
| `walk` | Mayús. izq./der. | — | **RightShoulder (R1)** | Mantener para andar en vez de correr. Ya no comparte el oeste con `extra`. |
| `alt` | **E** | — | **Norte (△)** | Botón ○ del original. Baja la cámara durante la pesca, comprar 10 en la tienda de cartas, cursor a «Atrás» en la caja de nombres (mando). Comparte norte con `menu`. |
| `extra` | **Q** | — | Oeste (□) | Botón □ del original. Dispara el remate en batalla; borra todo en la caja de nombres (mando); avanza fases en tiendas. |
| `tab_previous` / `tab_next` | **Q** / **E** | — | LeftShoulder (L1) / RightShoulder (R1) | Pestaña anterior / siguiente de una página con pestañas (las [opciones en partida](../modules/apps/game.md#opciones-en-partida)); llegan como `NavCommand::TabPrevious`/`TabNext` y una página sin pestañas no las usa. Comparten tecla con `extra`/`alt` y botón con `world_map`/`walk`, que con el menú abierto no actúan. |
| `help` | H | — | Gatillo izq. | Reglas del minijuego en pantalla (el trabajo en la tienda: abre y cierra su panel mientras se ve su barra). Mejora de dwe; F1 es de la consola. |
| `trade` | T | — | RightStick (R3) | Solo en cooperativo: pide un intercambio de objetos al jugador más cercano a su alcance ([multijugador, §6.2](multiplayer.md)). La pista bajo la etiqueta de ese jugador nombra la tecla. |
| `debug_console` | ` o F1 | — | — | Consola de desarrollo. |
| `dev_menu` | Ctrl+Shift+F9 | — | — | El menú de desarrollo oculto, solo con las tres teclas juntas (`dev_menu_ctrl`, `dev_menu_shift`, `developerMenuAsked`); ningún menú del jugador lo nombra. En Android el panel de ajustes DS tiene una entrada de depuración que hace el mismo cambio (`open_dev_menu`): un móvil no tiene teclado. Guarda los interruptores de desarrollo (herramientas de desarrollo, atajos de exploración) y, en partida, las acciones de la consola. Se pidió Ctrl+Shift+F10, pero F10 es `settings` y abriría también las opciones. |
| `report_bug` | F12 | Select + Start mantenidos un segundo | Select + Start (las dos píldoras de arriba) mantenidos un segundo | Reporte de bug de la partida. En mando y en los controles táctiles el gesto es `ReportChord` ([input_touch](../modules/engine/input_touch.md#el-gesto-del-reporte-de-fallos)): Select (opciones) y Start (pausa) abren cada uno un menú por sí solos, así que la pulsación de cualquiera de los dos espera 0,15 s antes de pasarse; si el otro se une en ese tiempo no se pasa ninguna, y cuando los dos llevan 1 s apretados el juego pide el reporte (el mismo camino de `report_bug` que F12, con su aviso). Soltar antes, o uno de los dos, no pide nada ni abre ningún menú. Solo en una partida y solo si el último dispositivo usado es un mando (los controles táctiles cuentan); con teclado se usa F12. |
| `screenshot` | F8, Impr Pant | — | — | Guarda una captura del juego como PNG en la carpeta de capturas y muestra una tarjeta pequeña con su nombre ([Capturas de pantalla](../modules/apps/game.md#capturas-de-pantalla)). En cualquier momento, el título incluido. Una mejora de dwe. |
| `debug_time_day/dusk/night` | 1 / 2 / 3 | — | — | Vistas de desarrollo (`dwe-game --map`). |
| `debug_next_map` | N | — | — | Vistas de desarrollo. |

> **Teclado y la caja de nombres.** `E`/`Q` son letras, así que al escribir un nombre se teclean y no disparan
> `alt`/`extra` (el texto se procesa antes que las acciones, `flow/options/NamingBox.cpp: NamingBox::press`); esos atajos quedan solo en el
> mando.

Los botones del mando se identifican por posición (`south`, `east`, `west`, `north`, `left_shoulder`,
`right_shoulder`, `start`, `back`, `dpad_*`, stick). El glifo que ve el jugador (X/Cross, ○/Circle, □/Square,
△/Triangle, A/B/X/Y, etc.) lo decide la fila de la familia en la tabla de familias de mando ([abajo](#paquetes-de-entrada)),
que leen los avisos (`packages/engine/ui/src/prompts/PromptGlyphs.cpp`).

## Paquetes de entrada

Cada tipo de dispositivo es su propio paquete en `packages/engine/`, e `input` los junta:

| Paquete | Atiende | Contiene |
|---|---|---|
| [`input`](../modules/engine/input.md) | Acciones | `ActionMap`, `defaultActionMap`, los ids de acción (`InputActionIds.hpp`), los códigos de tecla, `InputState` |
| [`input_keyboard_mouse`](../modules/engine/input_keyboard_mouse.md) | Teclado y ratón | Teclas y botones del ratón pulsados, dónde está el puntero y si el jugador lo movió |
| [`input_gamepad`](../modules/engine/input_gamepad.md) | Mandos | Mandos conectados, sus botones y ejes, la zona muerta, un mando perdido, y la tabla de familias de mando |
| `input_touch` | Pantallas táctiles | Los controles táctiles, que juegan como un mando virtual de la familia táctil |

Los eventos de la plataforma llegan a `InputState::handle`, que visita el evento (`std::visit` sobre `platform::Event`) y
lo pasa al paquete dueño de ese dispositivo: teclas, botones del ratón, el puntero y la rueda a `input_keyboard_mouse`,
los eventos de mando a `input_gamepad`, y la pérdida del foco a los dos. El paquete del dispositivo guarda lo pulsado y
dice qué hizo el evento (un movimiento real del puntero, un mando conocido, una mitad de stick que pasó del medio);
`InputState` lo convierte en las acciones pulsadas en el tick y en el último dispositivo usado, que elige los avisos.
Cada paquete de dispositivo también es dueño de sus tipos de vinculación (`KeyBinding`, `MouseBinding`,
`GamepadButtonBinding`, `GamepadAxisBinding`) y lee su valor; `ActionMap` solo los lista por acción.

Todo lo que el motor sabe de una familia de mandos (su id en las etiquetas y los scripts, su nombre en la UI de
depuración, cómo marca sus botones frontales, qué imprime en sus botones, cómo se leen sus clics de stick, si está en
uso nada más conectarse) es una fila de `input::gamepad::FamilyTable` ([input_gamepad, «La tabla de familias»](../modules/engine/input_gamepad.md#la-tabla-de-familias));
los avisos, los glifos, la UI de depuración, los scripts e `InputState` la leen. Los ids USB que toma prestados un mando virtual se quedan en `platform`, que lo conecta y está por
debajo de los paquetes de entrada.

## Cómo se entrega cada acción al juego

Hay dos caminos. El mapa completo importa para entender dónde hay que tocar cuando cambiamos una asignación.

### 1. La UI (documentos modales)

`packages/engine/ui_rmlui/src/input/MenuNavigation.cpp:MenuNavigation::step` convierte las acciones `move_left/right/up/down`, `confirm`, `cancel`
y `menu` en comandos de navegación (`up`, `down`, `left`, `right`, `confirm`, `cancel`, `menu`) y los entrega
al documento modal que esté arriba mediante su `on_action(document, action)`. Si devuelve `true`, la UI no
aplica la acción por defecto (mover el foco, confirmar el enfocado, volver, abrir el menú de juego).

Acceso directo a la bolsa y a las cajas por fuera de la UI: las pantallas de tienda, `naming_box`,
`item_keeper_screen`, `discard_screen`, etc. leen acciones concretas (`wasPressed("alt")`,
`wasPressed("extra")`, `isDown("alt")`) en su `tick`.

### 2. El juego y la batalla

En campo:

- `menu` abre el documento de pausa completo (`pause_menu`), con sus páginas: compañero, bolsa, opciones,
  guardar, salir.
- `pause` (Start) muestra la caja de pausa simple; `settings` (`Esc` o `F10` en teclado, Select en mando) salta
  directo a la página de opciones, y la cierra si ya estaba abierto en ella.
- `cancel` (`Ctrl` en teclado, Este en mando) cierra el menú.

En batalla (`packages/ui_classic/packs/ui_classic/ui/battle/main.lua:on_action` y `apps/game/src/play/session/PlayInputs.cpp:pressBattle`):

- `confirm` elige el comando enfocado, carga el medidor del remate mientras dura el aura (fase `charging`) y
  avanza las cajas de texto del resultado.
- `menu` **abre la bolsa** del domador (`open_bag`); en la caja final, `confirm` y `cancel` avanzan el texto.
- `cancel` **no** abre la bolsa: se consume
  porque si no, el `cancel` por defecto cerraría el documento de batalla y la terminaría.
- `extra` (**Q**) dispara el remate (`BattleScreen::pressFinisher`) cuando el medidor está lleno.
- Los comandos rápidos de un combate Folder (`main.lua:choose_command`): `battle_stance_*` (W/A/S/D, la cruceta del
  pad), `battle_slot_1/2/3/4` (1/2/3/4) y `battle_target` (G, R1) dan la orden de la tira directamente, sin navegación
  ni foco; los botones de la barra nombran su tecla, y en la entrada las teclas de postura también la toman
  (`main.lua:on_stance_action`). Con un menú abierto los pasos van a este, que los ignora.
- `up`/`down` se consumen para navegación y no llegan a abrir la pausa.
- El documento de batalla no responde durante `intro`, `victory` ni `closing` (las poses y el cierre).

## `Esc` abre las opciones; `cancel` va en `Ctrl`

El PC clásico usa `Esc` para el menú de pausa; aquí `Esc` es la acción `settings` — el menú de opciones en partida, que
desde la caja de pausa de Start o desde el campo abre el `pause_menu` directo en su página «Opciones», y lo cierra si ya
estaba abierto en ella. Para que un pulso no dispare dos acciones a la vez, `cancel` va en el par `Ctrl` (izquierdo y
derecho, como los dos `Shift` del `walk`); también valen `Retroceso`, el clic derecho y el Este del mando. Los avisos
`{prompt:cancel}` dibujan la cap «CTRL» en teclado, y la pista de la caja de pausa («P Continuar  Esc Opciones») se
muestra también en teclado. En un combate no hay opciones que abrir, así que ahí la pista es «P Continuar» y `Esc` también
termina la pausa.

Las pantallas que abre la historia (banco de objetos, tiendas, lista de descarte, gramola, intercambios) no tienen página de opciones que abrir, así que ahí `Esc`, `F10` y el Back del mando también salen, como `cancel` (`PlayInputs::leaveWithEscape`).


## Controles táctiles (Android)

Cuando un cuadro pide texto (poner nombre al compañero, a una sala, una línea de chat) el juego pide el teclado en pantalla del propio dispositivo (`Window::setTextInput`, entrada de texto de SDL, el IME de Android); los botones táctiles siguen siendo la otra forma de jugar el cuadro. En la familia táctil el cuadro de nombre (`ui/naming_box`) no dibuja la rejilla de letras propia: la clase `touch` en `#panel` y `#name-box` (`logic.lua: touch_layout`) deja solo el nombre y dos botones de 48 dp, Atrás (`naming.erase()`) y OK (`naming.accept()`), en la mitad alta de la pantalla donde el teclado no los tapa; las letras las escribe el teclado del dispositivo. Con un mando real (controles táctiles ocultos, p. ej. la AYN Thor) el cuadro conserva su rejilla de letras y el teclado del dispositivo no se abre (`text_input_focus.cpp`). Un toque en la caja del nombre devuelve el teclado si el jugador lo cerró. En los demás menús que piden texto (búsqueda y código de salas, perfil online, aleatorizador) el juego dice a la ventana dónde está el campo en uso (`Ui::editingField()`: el primer elemento visible con la clase `editing`; `Window::setTextInputArea`) y la actividad del juego lleva `windowSoftInputMode="adjustPan"`, de modo que Android sube la imagen lo justo para dejar ese campo sobre el teclado.

`TouchControls` ([input_touch](../modules/engine/input_touch.md#controles-tactiles), lo dibuja `apps/game/src/touch/touch_controls_drawer.cpp`) es un mando virtual sobre el juego cuando no hay mando real: un stick flotante en la mitad izquierda y botones redondos a la derecha. Los botones solo cambian qué se ve y qué envían; nunca tocan el tiempo de juego. Reglas que el layout cumple en toda forma de pantalla (exterior 2092x1080, interior 2208x1840 en ambos sentidos, mitad inferior del DS):

- Dos botones visibles nunca se solapan y el hueco entre ellos es al menos el doble del alcance del dedo (`reach()`, 0,15 unidades por lado). Cada botón, con el alcance, es un objetivo de 48 dp como mínimo. Todo queda dentro de la ventana (del panel en el formato DS).
- Select y Start van juntos arriba en el centro. No hay botón de mapa en ningún formato: tocar el minimapa abre el mapa. En el DS desaparecen Select y Start.
- En el campo el hub (dispositivo del compañero / aceptar) va abajo a la derecha; la burbuja contextual (hablar, leer, coger) y el hub intercambian sitio, siendo el segundo justo encima del hub; Atrás sale a la izquierda del hub solo con el abanico abierto. El abanico (elogiar, regañar, dormir, mochila, compañero) se abre arriba y a la izquierda.
- En un menú, un combate, la pesca o el título (`careShown` falso) todos los botones pasan a la fila inferior: el hub en la esquina, Atrás a su izquierda, y luego la mochila del domador (combate) o las acciones propias del menú. La pista del stick en reposo no se dibuja (taparía la barra de ayudas); el stick sigue naciendo bajo el pulgar.
- Acciones de menú: `TouchScene::menuActions = {RightShoulder, West, ...}` (hasta 3) muestra un botón por cada acción de la barra de ayudas del menú abierto que solo tenía el mando (p. ej. Actualizar en Multijugador > Buscar salas es el hombro derecho). Cada uno envía ese botón del mando virtual y solo aparece mientras el menú lo declara, nunca en el campo, un combate ni el panel DS.
- Botones táctiles sobre un menú (el gancho): el menú abierto declara sus acciones de mando con `element:set_prompt("<acción>")` (la misma llamada que dibuja el glifo de la barra de ayudas, que deja la acción en el elemento). En cada fotograma `TouchHud` lee `Ui::promptActions()` (las visibles del documento modal superior), `input::touch::menuActionButtons(actionMap, acciones)` conserva los botones que un dedo aún no puede hacer (hombro derecho `tab_next`, hombro izquierdo `tab_previous`, oeste `extra`, norte `alt`/`menu`; nunca aceptar y cancelar, que son el hub y Atrás, ni la cruceta, Select o Start) en ese orden, y `TouchScene::menuActions` muestra hasta 3 en la hilera inferior, a la izquierda de Atrás (hombro derecho: flecha circular, hombro izquierdo: L, oeste: la cabeza del compañero, norte: el signo de menú). Un menú no necesita nada más: declara la acción con `set_prompt` y el botón aparece (Actualizar en Buscar salas, las pestañas en Ajustes).
- Una pantalla con sus propios botones: con `TouchScene::ownButtons` todos los controles sobre el juego se ocultan y dejan pasar los dedos (los del panel DS se quedan). El mapa del mundo lo pide cuando su documento avisa de `world_map.fingers` = `own`: tiene sus herramientas y un botón de cerrar arriba a la derecha, y un dedo arrastra el mapa desde cualquier sitio.
- El stick sobre un menú: `TouchScene::menuOpen = ui.capturesInput()` impide que un toque inicie el stick, así que toda la pantalla es del menú (responden las pestañas de la mitad izquierda de unos Ajustes a pantalla completa) y los botones de acción, al ser controles, se comprueban antes que el stick de todos modos. En el campo, un combate, la pesca y el entrenamiento el stick sigue ocupando la mitad izquierda.

### En la app del juego

El bucle de la app (`loop/AppLoop.cpp`) solo llama una vez por fotograma a las piezas de abajo; cada una vive en `apps/game/src` en su carpeta o
archivo.

- `touch_hud/icons/TouchHud.cpp` (`TouchHud`) es dueño de `TouchControls`, del dibujante de los botones y del fondo del panel DS
  (el mismo dibujante con `setFrameOnly`) y de los iconos. Antes de los eventos de la plataforma `prepare` coloca los
  botones en la ventana (en el panel DS cuando está abierto), lee la batería cada 5 s y anuncia el mando virtual una
  vez; durante los eventos toma los dedos sobre botones visibles; después `update` descarta los eventos de ratón bajo
  un botón pulsado, suelta todo cuando la ventana pierde el foco, oculta los botones mientras hay un mando real
  conectado, alimenta la escena (acción, menú, acciones del menú, batalla, botones de cuidado) y manda al juego lo que
  pidieron los botones como comandos de la UI. La bolsa y el compañero del abanico abren el menú del compañero en su
  página de objetos o de estado (`touch/fan_command_routes.hpp`).
- La acción del botón grande es una tabla de reglas, gana la primera que aplica (`touch/touch_action_rules.cpp`): un
  entrenamiento o una batalla, un menú o no haber partida confirman; luego la pesca, luego lo que el campo tiene al
  alcance (hablar, una celda que coger); si no, elogiar.
- Las imágenes de los botones siguen a la skin de la UI (`touch/touch_icons.cpp`, datos en
  `touch/touch_icon_sheets.hpp`): el juego del concepto (`ui/touch/icon_*`) para toda skin, con las imágenes que una
  skin recorta de su propia hoja: las del original de `FI_INFO` del disco (paleta 12 para objeto y jugador, 13 para el
  resto), las de los looks pixel y devvago de su hoja `menu_icons` de 896 píxeles (casillas de 128). Una hoja dibujada
  más grande que su ancho propio (un reescalado) se recorta con el mismo factor entero.
- `touch/minimap_tap.cpp`: un toque o clic en el minimapa del HUD es una pulsación del hombro izquierdo del mando
  virtual, el mapa.
- `text_input_focus.cpp` (`TextInputFocus`): el teclado del dispositivo se abre con un cuadro de nombre, sigue cerrado
  con un mando real, vuelve con un toque en el cuadro del nombre (la franja del 20% al 40% de la altura de la ventana)
  y sabe dónde está el campo en uso.
- `platform/DeviceMotion.cpp`: cada sacudida desde el fotograma anterior (como mucho 4) es un `battle_charge` durante una
  batalla.
- `ds_panel/` (`DsPanel`): ver [UI, «El formato DS»](ui.md#el-formato-ds). Las entradas de sus ajustes (`ds_select`, la
  misma pulsación que Select en un mando, y `open_dev_menu`) son una tabla de manejadores
  (`ds_panel/ds_panel_commands.cpp`) por la que pasan primero los comandos de la UI.

Pruebas: `packages/engine/input_touch/tests/controls/TouchLayoutTests.cpp` y `TouchPressTests.cpp` comprueba una tabla de formas de ventana contra cada estado (campo reposo/hablar/coger/pescar/abanico abierto, menú, combate, menú con 1 y 3 acciones); la correspondencia del gancho (`menuActionButtons`), que sobre un menú el stick no arranca y las pestañas de la mitad izquierda responden, que cada botón de acción responde ahí y que Atrás conserva el alcance de un dedo libre de todo otro botón en los estados abanico, menú y combate, en las formas cubierta, interior y vertical.
