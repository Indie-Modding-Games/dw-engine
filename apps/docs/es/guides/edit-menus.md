# Editar menús

Los menús y el HUD son documentos de RmlUi en el paquete de la interfaz clásica, `ui_classic`
(`packages/ui_classic/packs/ui_classic/ui/`), el repositorio dw-ui-classic fijado como submódulo
(`git submodule update --init packages/ui_classic`; [dónde vive la interfaz](../architecture/ui.md#dónde-vive-la-interfaz)).
Un cambio se hace commit allí y el nuevo pin aquí. Se editan como texto y, en un build de desarrollo, el juego los
recarga solo al guardarlos. Arquitectura en [ui.md](../architecture/ui.md).

## Dónde está cada cosa

```
packages/ui_classic/packs/ui_classic/ui/
  common/base.rcss           la estructura común, igual en todos los aspectos: display, tamaño, navegación
  common/ui_skin_choice.lua  la fila «Aspecto de la interfaz» de las opciones
  skins/modern/skin.yaml     el aspecto moderno: qué hojas pone sobre cada pantalla
  skins/modern/theme.rcss    su estilo común: fuente, botones, avisos de botones
  skins/modern/<pantalla>/style.rcss
  skins/original/skin.yaml   el aspecto original (el de por defecto): extiende el moderno, sus hojas de sprites
                             (imágenes del disco por asset id y paleta) y document_classes
  skins/original/<pantalla>/style.rcss
  pause_menu/document.rml    el menú de pausa
  pause_menu/structure.rcss  su comportamiento en todos los aspectos: las listas dan la vuelta
  pause_menu/main.lua        sus puntos de entrada; tabs.lua, options.lua, chart/... tienen el resto
  sleep_menu/                el menú de dormir (dormir, o guardar y dormir)
  save_slots/, dialog/       la lista de ranuras de la portada y el diálogo de guardar
  hud/document.rml           el HUD con el minimapa
  hud/presenter.lua          qué enseña el HUD (de los datos del juego)
  hud/view.lua               cómo lo dibuja; bubble.lua, la burbuja del compañero
  ui_sounds.yaml             qué sonido toca cada aviso de los menús (mover, confirmar, cancelar): un banco de
                             sound/ y un sonido de él (ver apps/docs/architecture/audio.md)
```

Las fuentes (`ui/fonts/`, con `original_look.yaml`) y el Lua de la API de la interfaz (`ui/api/`) se quedan en el
paquete `game` (`packages/content/packs/game/ui/`).

Cada documento va en su carpeta porque los ficheros se leen por asset id, que es la ruta sin extensión:
`menu.rml` y `menu.rcss` en la misma carpeta chocarían. Un mod puede sustituir cualquiera de estos ficheros con uno
del mismo id en su paquete, o añadir un aspecto entero con su `ui/skins/<id>/skin.yaml` (ver
[Aspectos](../architecture/ui.md#aspectos)). Un documento sustituido no recibe las entradas que el juego añada luego
al suyo: un menú de pausa sustituido no tiene «Dormir» (`#sleep`, que envía `sleep` y se pone en gris con
`pause_menu.sleep_enabled`) hasta que lo añade. Un aspecto que necesita marcar elementos de un documento compartido (por
ejemplo, que las barras del HUD se llenen a cuadritos con la clase `pips`) no copia el documento: lo dice en
`document_classes` de su `skin.yaml`, por documento e id de elemento, y el juego pone y quita esas clases al
cambiar de aspecto.

Las hojas de sprites de un aspecto nombran imágenes del paquete base por su asset id (`texture/etcdat/system_w`), su
paleta y su tamaño en el original (`original_size`); si un paquete de capa remaster trae la misma imagen más grande
(su `_meta.yaml` dice `scale`), el aspecto la usa sin cambiar nada y se ve más nítida. Así llegan las del aspecto
original: `dwx extract` las agranda ×4 con la receta incluida `packages/content/enhance/ui_original.recipe.yaml`. Una hoja
con `upscale: smooth` (las dos de la portada) se dibuja en cambio suavizada por el reescalador de texturas de los
modelos (`render::upscaleRgba`, el alfa interpolado como un color, así el borde recortado no hace escalones), desde
los píxeles del original hasta 2560 de ancho, cuando el filtro de texturas del jugador es «reescalado»; con los otros
filtros se dibuja nítida como el resto. Una hoja con `mirror_sides: [izquierda, derecha]` dibuja su imagen más ancha,
con esas columnas de cada borde en espejo: así la portada sigue en una ventana más ancha que ella
(`ui/common/title_picture.lua`).
Un aspecto de un mod que quiere sus propias imágenes agrandadas escribe una receta igual (las imágenes que dibuja, `scale` y el
modo de `index_scale`) y la pasa a mano por `dwx upscale <receta> <paquetes> -o <carpeta>`, que escribe un paquete
remaster para montar al lado ([página de dwx](../modules/apps/dwx.md#dwx-upscale-y-las-recetas-incluidas)). Nunca
se reparte arte del original: cada jugador lo saca de su disco. Las medidas del aspecto original están en
[UI](../architecture/ui.md#el-aspecto-original).

El estilo va en el aspecto, no en el documento: un documento solo
enlaza `../common/base.rcss` y, si la pantalla tiene un comportamiento propio que no cambia con el aspecto (por
ejemplo, que una lista dé la vuelta), su `structure.rcss`.

## RML y RCSS

RML es casi HTML y RCSS casi CSS; la referencia es la [documentación de RmlUi](https://mikke89.github.io/RmlUiDoc/).
Lo propio de este proyecto:

- Las medidas, en `dp` (un dp es un píxel a 720 líneas; la UI escala sola con la ventana y la opción del jugador).
- Las rutas son relativas al documento (`href="../common/base.rcss"`) o a la raíz de los paquetes
  (`/ui/skins/modern/theme.rcss`). Las imágenes se piden sin depender de la extensión (`.png` encuentra la `.ktx2`
  de un remaster) y con `?palette=N` usan otra paleta de una imagen indexada.
- Un elemento se puede elegir con teclado y mando si tiene `tab-index: auto; focus: auto; nav: auto;` (los `button`
  ya lo tienen en `base.rcss`). `nav-up: #id` y compañía fijan a dónde va cada dirección, por ejemplo para dar la
  vuelta en una lista. El estilo del elemento elegido es `:focus`; el ratón también mueve el foco.
- `autofocus` marca el elemento que recibe el foco al abrir el documento.
- El HUD no debe tapar el ratón: su `body` tiene `pointer-events: none`.
- No hay estilos por defecto: un elemento nuevo necesita su `display` en `base.rcss`.

## Lógica en Lua

Un documento carga sus scripts con `<script src="logic.lua"></script>` (o en línea). Corren en un entorno de Lua
propio del documento, en el sandbox de la UI (sin ficheros, ni `os`, ni cargar código). Los atributos de evento son
Lua y ven `event`, `element` y `document`:

```xml
<button id="quit" onclick="ui.send(commands.Quit)" text-key="pause_menu.quit"></button>
<button id="open-options" onclick="open_page(document, 'options')" text-key="pause_menu.options"></button>
```

Una pantalla larga reparte su lógica en ficheros de su carpeta (`pause_menu/`, `battle/`, `partner_menu/`). Cada
fichero define una tabla con el nombre de la pantalla y del fichero (`pause_chart_layout` para
`pause_menu/chart/layout.lua`), y `.luacheckrc` la declara. El documento los lista con `<script src>` antes de
`main.lua`, que conserva las funciones que el documento y el juego llaman por su nombre (`on_show`, `on_action`, los
manejadores de su marcado). Todos corren en el entorno del documento, así que un fichero llega a otro por su tabla. Lo
que comparten dos pantallas va en `common/` (`common/battle/widgets.lua` para el combate y el HUD del versus).

Un documento no lleva texto escrito: el atributo `text-key` pone el texto de esa clave en el idioma del juego, al
cargar y al cambiar de idioma. Las claves están en `packages/content/packs/game/localization/<idioma>/` y cada una tiene que
estar en inglés y en español ([localización](../architecture/localization.md#añadir-un-texto)).

El documento puede definir estas funciones, que la UI llama con el documento como primer argumento:

| Función | Cuándo |
|---|---|
| `on_show(document, args)` | Al mostrarse; `args` es la tabla que pasó `ui.show` (vacía si no pasó nada) |
| `on_hide(document)` | Al ocultarse |
| `on_action(document, acción)` | Por cada paso de navegación mientras es el documento modal de arriba: `up`, `down`, `left`, `right`, `confirm`, `cancel`, `menu`. Si devuelve `true`, la UI no hace lo de por defecto |
| `on_setting(document, nombre)` | Cuando la app cambia un ajuste |
| `on_device(document)` | Cuando el jugador cambia de dispositivo (para los avisos de botones) |
| `on_language(document)` | Cuando cambia el idioma: los `text-key` ya están en el nuevo; aquí se reescribe lo que el script puso con `t()` y los avisos de botones |
| `on_tick(document, segundos)` | En cada tick lógico mientras está visible |

API disponible:

| Llamada | Qué hace |
|---|---|
| `ui.send(nombre, valor)` | Envía un comando a la app (ver la tabla de comandos en [ui.md](../architecture/ui.md)) |
| `ui.setting(nombre)` | El valor actual de un ajuste que publica la app, o `nil` |
| `t(clave[, valores])` | El texto de una clave en el idioma del juego, con sus marcadores rellenos: `t("pause_menu.ui_scale.value", {percent = 150})` |
| `ui.languages()` | Los idiomas que tienen los paquetes (`{"en", "es"}`) |
| `ui.skins()`, `ui.skin_name_key(id)` | Los ids de los aspectos que ofrecen los paquetes (`{"modern"}`) y la clave del nombre de uno, para `t()` |
| `ui.prompt(acción)` | El nombre del control de esa acción en el dispositivo actual (`"Enter"`, `"A"`, `"Cross"`), en el idioma del juego; los textos están en `localization/<idioma>/prompt.yaml` |
| `ui.device()`, `ui.gamepad_family()` | `"keyboard_mouse"` o `"gamepad"`; `"xbox"`, `"playstation"`, `"nintendo"`, `"steam"` o `"generic"` |
| `ui.show(nombre[, modal[, args]])`, `ui.hide(nombre)`, `ui.is_visible(nombre)` | Muestra u oculta un documento cargado; con `modal` verdadero el documento recibe la navegación (como el menú que abre el juego). `args`, una tabla de sí/no, números y textos con nombre, le llega a su `on_show` ([API de la interfaz](../modding/ui-api.md)) |
| `ui.cue(nombre)` | Suena `box_open` o `box_close` (las cajas del aspecto original) o `confirm` (una pulsación que no pasa por la navegación, como la tecla extra), de `ui_sounds.yaml` |
| `document_name` | El nombre del propio documento |
| `element:get(id)` | Un elemento descendiente, o `nil` |
| `element:set_text(texto)`, `element:text()` | Cambia el texto (siempre como texto, nunca como RML) o lee el contenido |
| `element:set_class(clase, sí)`, `element:has_class(clase)` | Clases |
| `element:attribute(nombre)`, `element:set_attribute(nombre, valor)` | Atributos (`set_attribute` no acepta los de evento, `on...`) |
| `element:set_property(nombre, valor)`, `element:remove_property(nombre)` | Una propiedad de estilo, como `display`; quitarla devuelve la de la hoja de estilo |
| `element:focus()`, `element:has_focus()`, `element:click()` | Foco y clic |
| `element:scroll_to_top()` | Lleva una lista que se desplaza a su principio (una lista que se llena de nuevo) |
| `element:rect()` | Izquierda, arriba, ancho y alto del elemento en dp desde la esquina de la ventana |
| `element.id`, `element:valid()` | Su id; si sigue existiendo |
| `event.type`, `event:stop()` | En un atributo de evento: su tipo; parar la propagación |
| `event.wheel` | En `onmousescroll`: cuánto giró la rueda, positivo hacia abajo (0 en otros eventos) |

Las cajas del aspecto original se abren y se cierran con el contorno gris del original con
`ui/common/original_box.lua` (`original_box.open`, `close`, `tick`, `cancel`, `busy`): el documento enlaza el script,
pone `<div id="box-outline" class="box-outline hidden"></div>` bajo el `body` y llama a `tick` desde `on_tick` y a
`cancel` desde `on_hide`. Fuera del aspecto original todo termina al momento. El borde de tres líneas es el decorador
`original-box(3dp)`, o la clase `.original-box` de `skins/original/theme.rcss`. Si la caja añade un relleno propio
(`vertical-gradient`), va al final de la lista de decoradores: RmlUi pinta encima el primero, como CSS con los fondos,
y un relleno puesto delante tapa el borde.

Un menú no cambia ajustes por su cuenta: envía el comando y muestra lo que la app publica en `on_setting`. Así sus
etiquetas siempre dicen la verdad (por ejemplo, si la pantalla completa no se pudo activar).

## Dar estilo a una pantalla nueva en cada skin

Una pantalla es un documento, `ui/<pantalla>/document.rml`, y es el mismo en todas las skins; su aspecto lo pone la hoja
que cada skin tiene para ella. Una pantalla que solo tiene las hojas de `ui/<pantalla>/` (o solo la de la skin moderna)
se ve igual en todas las skins, así que con la original o la pixel muestra un panel que no pega con ellas. Para que no
pase, una pantalla nueva lleva una hoja en cada skin:

1. En cada skin, `ui/skins/<skin>/<pantalla>/style.rcss`, listada en el `skin.yaml` de esa skin:
   `screens: {<pantalla>: {styles: [<pantalla>/style]}}`. Copia las medidas, colores y marcos de una pantalla
   parecida de esa skin (las hojas de la original citan la fuente del juego original de cada valor).
2. Ejecuta `python3 checks/skin_coverage.py` en el checkout de dw-ui-classic (`packages/ui_classic`; menos de un
   segundo).

**La comprobación** (`checks/skin_coverage.py` de dw-ui-classic, parte de la CI de ese repositorio) recorre los ficheros, sin compilar. Para cada documento de pantalla y cada skin del pack `ui_classic` pide una hoja:
en el `skin.yaml` de la propia skin (`screens.<pantalla>.styles`, o un `document` de reemplazo) o en una skin de su
cadena `extends:`. Las skins de `base_skins` (la moderna) no cuentan para las que las extienden: sus hojas son la capa
sobre la que se construye cada aspecto, como `ui/<pantalla>/structure.rcss`. Así la skin pixel puede tomar la hoja de
una pantalla de la original, que extiende, pero ninguna la toma de la moderna. Un fallo dice la pantalla, las skins sin
hoja y la ruta que falta.

**La lista de herencia** (`checks/skin_coverage.yaml`) guarda los pares en los que quedarse con el
aspecto genérico es lo correcto, cada uno con `screen`, `skin` y `reason` (el aviso de recursos de desarrollo se ve
igual en todas las skins a propósito). No es un sitio para deuda: las pantallas que no tenían hoja propia cuando llegó
la comprobación ya tienen todas su estilo, así que una pantalla nueva lleva sus hojas en vez de una entrada (la
comprobación avisa de las entradas que ya tienen estilo).

Una hoja moderna para una pantalla a la que las otras skins ya dan estilo también queda debajo de ellas, porque todas
las skins extienden la moderna: limita sus reglas a `#<raíz>:not(.skin-original)` y marca esa raíz `skin-original` en
los `document_classes` de las skins original y devvago (la pixel toma los de la original), como hacen la caja de dinero
y la de pausa.

**La hoja de skins** (`packages/tooling/skin_sheet.py`) enseña una pantalla en todas las skins a la vez, para comparar
las hojas nuevas entre sí y con las demás pantallas de cada skin. Ejecuta el propio juego, una vez por skin, sin
ventana en un display Xvfb propio, con una ruta de autotest ([formato de ruta](vertical-slice.md#formato-de-una-ruta)),
`--ui-skin <skin>` y ajustes, partidas y capturas desechables (nunca lee ni escribe tu `settings.yaml`), y junta las
capturas lado a lado con el nombre de cada skin bajo su columna:

```sh
PRESET=ci packages/tooling/dev.sh build --filter game --part code
python3 packages/tooling/skin_sheet.py pause_menu --content <contenido extraído> --out pause_menu.png
python3 packages/tooling/skin_sheet.py mi_pantalla --state abrir_mi_pantalla.yaml --skins original,pixel --out mi_pantalla.png
```

Una pantalla se abre en el campo de una partida nueva si no se dice otra cosa. `--state` dice cómo llegar a ella: un
preset (`hud`, `pause_menu`, `partner_menu`, `battle`, `main_menu`, `save_slots`; una pantalla con un preset de su
nombre no necesita `--state`) o un fichero de ruta cuyas claves de arriba (`main_menu`, `load_save`, `new_game`...) y
`steps` (`menu_select`, `script: give_item("meat 3")`, `tap`...) van antes de la captura. Luego la herramienta espera a
que se vea el documento, comprueba que la skin está puesta y hace la captura. `--size` fija la ventana (1280x720),
`--column` el ancho de cada columna de la hoja (640), `--keep <carpeta>` guarda la ruta, el log y la captura de cada
ejecución, y `PRESET` o `--game` eligen la compilación. Lo que va tras `--` pasa tal cual a cada ejecución del juego:
`-- --start room13 --story-stage stage_3 --mods <paquete>` abre una pantalla que necesita un lugar, una etapa de la
historia o un paquete. Necesita Xvfb y Pillow, y el contenido extraído con dwx
(`--content` o `DWE_CONTENT`), porque las skins original, pixel y devvago dibujan con sus imágenes.

### La comprobación del aspecto de cada skin

La comprobación de cobertura pide una hoja por skin; la del aspecto (`checks/skin_look.py`, también parte
de la CI de dw-ui-classic) mira si esa hoja da de verdad su aspecto a cada elemento. Para cada elemento de cada documento de
pantalla y cada skin que no sea base, toma las reglas de la capa genérica (las hojas del propio documento, `ui/common/`
y `ui/<pantalla>/structure.rcss`, y las hojas de las skins base) que ponen un color, un relleno (fondo, decorador,
sombra), un marco (bordes, radio) o una fuente al elemento, y falla en cada una que las hojas propias de la skin (su
tema, sus hojas de pantalla y las de las skins que extiende) no sustituyen con una regla igual de específica o más. Un
fallo nombra la hoja, el selector, las skins y algunos de los elementos a los que llega.

El modelo es aproximado a propósito y solo lee los ficheros (unos segundos, sin compilar):

- una regla se aplica cuando su último compuesto nombra la etiqueta, el id o una de las clases del elemento (los
  `document_classes` de la skin incluidos); los ancestros y hermanos se comparan tal como están escritos;
- una clase que el documento nunca tiene pero que algún Lua de la interfaz podría poner (cualquier literal de texto
  del Lua de las pantallas, un prefijo unido a un valor, las clases `glyph-`, `family-` y `face-` del motor) es un
  estado, como `:focus`: la regla puede aplicarse, y solo la cubre una regla de la skin que no pida otro estado;
- los elementos que oculta un `display: none` sin estado quedan fuera con sus hijos; los rellenos y marcos
  transparentes no cuentan;
- las skins base (`base_skins` en `skin_coverage.yaml`, la moderna) no se comprueban: sus hojas y las de estructura
  son la capa sobre la que se construyen los demás aspectos.

**La lista** (`checks/skin_look.yaml`) guarda las reglas cuyo aspecto genérico es el correcto en algunas
skins, cada una con `sheet` (bajo `ui/`), `selector` (`"*"` para todas las reglas de la hoja), `skins` y `reason`: una
imagen que es igual en todas las skins (un icono, el glifo de una tecla, el mapa), una caja medida del juego original.
Las entradas cuya razón es `baseline` son deuda de antes de la comprobación: dales estilo en la skin y quita la
entrada. La comprobación avisa de las entradas que ya no llegan a nada sin estilo.
`python3 checks/skin_look.py --all` enseña también los hallazgos de la lista, para ir saldando la deuda.

## Probar

- `packages/tooling/dev.sh run -- --ui-demo --content <contenido extraído>` abre la demo de la UI con el minimapa de un mapa
  (`--map <id>`) y un jugador que pasea; la acción `menu` (Tab, botón norte) abre el menú. Editar y guardar un `.rml`,
  `.rcss` o `.lua` de `packages/ui_classic/packs/ui_classic/ui/` lo recarga al momento.
- Los errores de RML, RCSS y Lua salen en el log con el fichero y la línea.
- `dwe_ui_tests` recorre el menú de pausa con teclado, mando y ratón; si se cambian los ids de sus elementos hay que
  actualizar sus tests.
