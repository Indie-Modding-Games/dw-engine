# Reglas de módulos

Cómo se reparte el código en módulos, qué puede usar cada uno y las comprobaciones que lo mantienen así. Las reglas
viven en el build y en el lint, no en comentarios: quien rompe una recibe un mensaje que dice qué hacer en su lugar y
enlaza la sección de abajo. Las [reglas de dependencias](dependency-rules.md) explican por qué existen las capas.

## Capas {#layers}

Cada módulo se declara con `dwe_add_module` (o `dwe_add_app`) y un `LAYER`. Un módulo usa su propia capa y las de
abajo, nunca una de arriba. De abajo hacia arriba:

| Capa | Carpeta | Qué es | No puede usar |
|---|---|---|---|
| `core` | `packages/engine/core` | Tipos, logs, resultados, matemáticas | |
| `base` | `packages/engine/{platform,rhi,net}`, `packages/formats` | La ventana y los dispositivos, la GPU, la red, los formatos del juego original | |
| `systems` | `packages/engine/*` | Assets, render, audio, entrada, escena, animación… | |
| `services` | `packages/engine/*` | Script, UI, ruleset, debug y el marco de módulos (`packages/engine/modules`) | |
| `game` | `packages/game/<sistema>` | El dominio puro: las reglas de cada sistema del juego | `rhi`, `platform`, `modules` |
| `session` | `packages/session` | La sesión de juego que une los sistemas | `rhi`, `platform`, `render` |
| `presentation` | `packages/screens` | Los modelos de vista de las pantallas | `rhi`, `platform`, `render` |
| `features` | `packages/features/<feature>` | La capa de aplicación de cada feature: su módulo, services, controllers, presenters y gateways, sobre su dominio en `packages/game/<feature>` | `rhi`, `platform` |
| `apps` | `apps/*`, `packages/content`, `packages/field_scene` | Los programas; `apps/game` es una raíz de composición delgada que arma las features y las corre; `packages/field_scene` dibuja el campo detrás de los puertos de `packages/features/field` | |

Qué hacer cuando una regla te frena:

- Un módulo de juego que necesita la ventana, la GPU o un dispositivo declara un puerto (una interfaz que
  exporta) y la capa de arriba lo llena.
- `session` y `presentation` corren sin ventana (`dwe-sim`, los tests): reciben puertos que llena la app, o arman
  modelos de vista que la app dibuja.
- El dominio puro no conoce el marco de módulos: lo registra la feature en `packages/features/<feature>`.
- Una feature llega a la ventana y a los dispositivos por puertos que llena la app.

Otras reglas: `packages/engine/` solo usa el motor; los módulos de `packages/game/` están todos en la capa `game` y los
de `packages/features/` en la capa `features`; ningún paquete usa `apps/`; solo `dwx` usa `formats`. El marco de
módulos de `packages/engine/modules` es genérico: no sabe nada del juego, cosa que ya hace cumplir la regla del motor.

El paquete de una feature se llama `<feature>_feature` (`packages/features/battle` es `battle_feature` en
`packages/tooling/dev.sh --filter` y en las etiquetas de ctest), para distinguirlo de su módulo de juego; su módulo se nombra
igual.

## Exports {#exports}

Un paquete plano (D14) exporta los headers de la raíz de su `src/`, con el nombre de su sistema adelante
(`BattleFeature.hpp`, `BattleStarter.hpp`) y únicos en todo el repositorio, así que los demás los incluyen por nombre:
`#include <BattleStarter.hpp>`. Sus subsistemas son carpetas simples dentro de `src/` (`src/rules/`, `src/turns/`), y
son suyas: ningún otro paquete las incluye. Sus dobles de test van en `src/testing/` y solo los incluyen los tests. Otro
paquete solo incluye lo exportado, y lista el paquete en sus `DEPS`:

```
error: packages/game/battle/src/core/Battle.cpp:3 includes packages/game/field/src/motion/Bodies.hpp
  A module only uses what another exports: its include/ folder, or the root of its src/ once it is flat; its
  subsystem folders are its own. Ask field for what you need through an exported header, and list field in the DEPS
  of battle. See apps/docs/architecture/modules.md#exports
```

- Nunca incluyas las carpetas de subsistema, el `src/` ni los `tests/` de otro paquete desde código de producción.
- Los tests pueden compartir los fixtures de test de otro módulo (`packages/game/<sistema>/tests/fixture.hpp`), nunca
  su `src/`.
- Los módulos de juego no se usan entre sí, ni siquiera sus exports: declara la interfaz que necesitas en tu módulo y
  deja que `session` (más adelante, la feature) los una.
- Las features se usan entre sí solo por los puertos que una feature exporta; exporta puertos chicos (`FieldQueries`,
  `BattleStarter`), nunca la clase entera.

## Plataforma {#platform}

Solo `platform` incluye o enlaza SDL. Todo lo demás usa la API del módulo `platform` (`Platform.hpp`, `PlatformWindow.hpp`...); lo que falte
se le agrega. Los archivos que incluían SDL antes de la regla están en la lista base del lint y salen de ella al
moverse.

## Carpetas {#folders}

La raíz del repositorio tiene tres carpetas (D15): `apps/` para todo lo que se ejecuta o se despliega (el sitio de la
documentación es `apps/docs`), `packages/` para las librerías y los datos (`packages/content` separa la librería C++ de
`src/` de sus datos, `packages/testing` guarda el soporte de los tests y `packages/tooling` el build y el CI) y
`vendors/` para el código de terceros. Fuera de ellas en la raíz solo van archivos de configuración; cualquier otra
cosa hace fallar el lint.

Un paquete (D14) es una carpeta con un `CMakeLists.txt`, un solo `src/` y sus `tests/`, que repite las carpetas de
subsistema de `src/`. No hay carpeta `include/` ni un `src/` dentro de `src/`. Una carpeta de
subsistema tiene unos 12 archivos. Cada paquete tiene un `README.md` de forma fija, para que el lector sepa por dónde
empezar:

````markdown
# battle

Para qué sirve el paquete, en cinco líneas como mucho.

## Public files

- `BattleFeature.hpp`: arma la feature y la hace avanzar
- `BattleStarter.hpp`: el puerto que empieza una batalla

## Diagram

```mermaid
graph LR
  BattleFeature --> rules & turns
```
````

Su lista de Public files son exactamente los headers de la raíz de `src/` (o, antes de que el paquete se mude, los de
`include/`). Los títulos de las secciones van en inglés, como el README.

## Nombres {#names}

Los archivos C++ se nombran en PascalCase según su tipo principal: `BattleController.hpp` y `BattleController.cpp`, y
sus tests `BattleControllerTests.cpp`. Una responsabilidad por archivo: los tipos e interfaces, las constantes, una
clase y las funciones libres van cada uno en su archivo. Las carpetas siguen en minúsculas. Rust, Lua, YAML y los
scripts siguen las convenciones de su lenguaje, y también los headers C (un `.h` con un bloque `extern "C"`, como
`dwe_ui_backend.h`), cuyo nombre fija la ABI. El nombre dice qué es el archivo: ninguno se llama `Manager`,
`Helper`, `Util` ni `Misc`, en ningún lenguaje.

Un archivo C++ nuevo o movido que no está en PascalCase hace fallar el lint, y también cualquiera de
`packages/engine/modules` o `packages/features`. En el resto el lint solo dice cuántos faltan, como aviso: los
archivos existentes toman su nombre cuando su módulo se muda.

## Duplicación {#duplication}

Reutiliza el código en vez de copiarlo: la lógica compartida va en una función, una tabla o un paquete que se usa en
todos lados donde haga falta. `packages/tooling/ci/clone_check.py` busca clones a nivel de tokens (50 tokens o más, sin
contar comentarios ni espacios) en el código C++, Lua, Rust y TypeScript. Un clon que toca una línea de código que el
cambio agrega es un error; los clones que ya estaban muestran su cantidad como aviso (`--top N` lista los más grandes).

En C++, una declaración de miembro que termina en `override;`, sin cuerpo ni inicializador (`= default`, `= delete` y
`= 0` sí cuentan), se deja fuera como un comentario: las clases que implementan la misma interfaz repiten la misma
lista de overrides, y esa lista no es código compartido. El código alrededor sigue contando, y el código a ambos lados
de una lista así se compara como un solo tramo.

## El lint {#the-lint}

`packages/tooling/dev.sh lint` corre `packages/tooling/ci/module_lint.py` sobre el código C++ que revisa y, en el
host, los [límites](#limits) (`packages/tooling/ci/arch_limits.py`), el mapa de features y el chequeo de duplicados.
Con `--since <commit>` los clones miran lo que el cambio agrega y los límites los archivos que agrega, mueve o edita;
con `--staged`, que corre el hook de pre-commit, los límites miran los archivos del índice. El CI corre `lint --since`
en cada pull request y los límites de todo el árbol con `--strict`. `packages/tooling/ci/module_lint_baseline.txt` lista las violaciones que ya estaban antes de
una regla. Solo se achica: cuando una violación listada desaparece, el lint falla hasta que se borra su línea. Los
tests de los chequeos (`packages/tooling/ci/tests/`) incluyen un caso que debe fallar por cada regla.

CMake revisa las mismas capas al configurar (`packages/tooling/cmake/DweModule.cmake`), así que una dependencia
prohibida falla antes de compilar nada.

### El backend de la UI {#ui-backend}

La UI son dos módulos, para que una UI pueda traer su propio backend. `ui` es neutral: la fachada `Ui` que tiene la app,
sus tipos de valores, el contrato, las fuentes de mapa de bits, los glifos, las imágenes y el renderer de la lista de
dibujo. `ui_rmlui` es el backend de RmlUi + Lua: documentos, skins, fuentes, scripts y addons. Cada faceta de `Ui` pasa
sus llamadas a su grupo de `ui::Backend` (`UiBackend.hpp`), una interfaz de C++ con la forma de la tabla C del
backend; `RmlUiBackend` la implementa. El juego crea su `Ui` con `ui::createUi(desc, ui::chooseBackend(...))`, que corre
RmlUi por su tabla C como cualquier backend del header C ([el header C](#c-header), [backends enlazados y
bibliotecas](#ui-plugins)); `RmlUiBackend::entry()` lo sigue creando directo, para los tests. Solo
la app (y el contrato, por la API de Lua propia del backend) dependen de `ui_rmlui`; el resto del juego usa `ui`.

La regla `ui-backend` del lint falla cuando un fuente de `ui` incluye RmlUi, sol2, Lua o el módulo script, sin
baseline. `packages/tooling/ci/ui_classify.yaml` le da una clase a cada archivo C++ de los dos módulos: A neutral, B
backend, C partido entre los dos. `ui` tiene solo archivos A y C y `ui_rmlui` solo B y C; un archivo nuevo agrega su
línea ahí (los tests del lint revisan las dos cosas). El código de `ui` que necesita el backend lo pide por
`ui::Backend`.

### Aislamiento del backend {#backend-isolation}

`ui_rmlui` va a salir de dwe a un repositorio propio, así que solo llega a dwe a través de `ui`. La regla
`backend-isolation` del lint falla cuando un fuente de `ui_rmlui` incluye algo de dwe que no sea uno de los headers de
`ui` que `ui_classify.yaml` marca `backend_facing`: los grupos de llamadas de `ui::Backend`, las tablas del host, sus
vistas y los tipos que llevan, el lado C++ del [header C](#c-header), y los headers C que lista bajo `abi`. La biblioteca estándar, las bibliotecas de terceros del
backend (RmlUi, sol2, Lua, FreeType, SheenBidi, glm) y la biblioteca `script` (el sandbox de Lua, enlazado como
biblioteca) están permitidas. Un header `backend_facing` solo incluye otros headers `backend_facing`, los headers
C y los `host_values` que lista el mismo archivo: valores simples y ayudas sin estado, como `core::Result` o un id de asset.
Los archivos, los textos, el dibujo, la entrada, el reloj y el log llegan por las tablas del host. La regla no
mira los tests del backend y ya no le queda ninguna línea en el baseline; los tests del lint lo mantienen así.

### Tablas del host y lista de dibujo {#host-tables}

Lo que el backend recibe en `BackendDesc::host` es `ui::HostTables` (`UiHostTables.hpp`), la mitad del host del
[header C](#c-header): `HostTables` es `dwe_ui_host`, y cada tabla, valor y tipo de dibujo de `UiHostTables.hpp` y
`UiDrawList.hpp` es un alias de su tipo C, así que el backend recibe las mismas tablas que un backend en C. Cada llamada recibe
primero el `user` del host y solo valores simples: los textos son trozos (puntero, longitud) válidos durante la
llamada, las imágenes son bytes RGBA con su tamaño, las texturas y geometrías son handles de 32 bits (0 es ninguno),
los ids de asset y las referencias de imagen viajan como texto. Lo que el host presta (los bytes de un archivo, una
imagen decodificada) sigue siendo del host hasta su release; una llamada que falla devuelve 0 y deja su mensaje en
`last_error`. `caps` dice si el host dibuja y si muestra el cursor del skin. `UiBackendHost` arma las tablas con el
`UiDesc` que la app pasa a `ui::createUi`, es dueño de ellas y del estado sobre el que corren (`HostState`), y vive
más que el backend.

Una referencia de imagen es un asset de los packs o `glyph/...`, una tecla o un botón de mando que dibuja el propio
motor: el backend la arma con el `symbol` de `prompt_glyph` y la carga como cualquier otra imagen (las formas están en
`UiGlyphArt.hpp`).

El backend llega a las tablas por `ui::UiHost` (`UiHost.hpp`), una vista C++ por tabla que vuelve a convertir los
valores simples en `Result`, textos y vectores, así que su código se lee como antes:

| Vista | Header | Tabla | Lo que recibe el backend | El lado del host |
|---|---|---|---|---|
| `HostFiles` | `UiHostFiles.hpp` | `files` | archivos de los packs por id de asset (y los ids bajo un prefijo), las reglas de código del motor, imágenes | `PackFiles` sobre el índice de assets |
| `HostLog` | `UiHostLog.hpp` | `log` | el log | el log del proceso |
| `HostTime` | `UiHostTime.hpp` | `now_seconds` | segundos desde el arranque | `AppClock` |
| `HostText` | `UiHostText.hpp` | `text` | textos por clave con argumentos prestados, los idiomas, mayúsculas y minúsculas, números | el catálogo de textos |
| `HostInput` | `UiHostInput.hpp` | `input` | las acciones del jugador, el dispositivo en uso, las ayudas de botón de sus controles | `InputFeed`, atado a la entrada del frame |
| `HostGfx` | `UiHostGfx.hpp` | `gfx` | texturas, geometría, el suavizado de imágenes, el cursor | `RendererGfx` sobre el renderer de la UI |

Los dibujos del frame van al revés. El backend tiene su propia lista de dibujo (`UiDrawList.hpp`,
`dwe_ui_draw_list`): por dibujo un handle de geometría, un handle de textura, la traslación, una transformación afín
2D o un puntero a una de 4x4, un scissor y flags (scissor, texels nítidos, transformación 4x4). Tras el update del
backend, `UiFrame::update` le pasa al host un puntero a esa lista (sin copia); `ui` es dueño del pipeline y
`UiRenderer::draw` la repite en el pase de UI. La lista sigue válida hasta el siguiente update del backend. El host
guarda un handle de geometría o de textura liberado, y lo que nombra, hasta que la lista enviada tras liberarlo también
se reemplaza, así que una lista nunca nombra un handle que se volvió a usar.

Los eventos de la plataforma llegan al backend como valores `ui::UiEvent` (`UiEvent.hpp`), que `UiFrame` convierte
desde los de la plataforma. El arrastre con el dedo y la inercia sobre una lista es `ui::TouchFling`
(`UiTouchFling.hpp`), una ayuda de `ui` a la que el backend adapta sus listas.

### El header C {#c-header}

`packages/ui_backend` guarda la ABI C entre el host y un backend de UI: `dwe_ui_backend.h` (ABI 1.6, `DWE_UI_ABI`), que
incluye la mitad del host `dwe_ui_host.h`, y `dwe_ui_types.h`, las claves, los tipos de valor y de entrada y los
descriptores del contrato, que el `dwe_ui_contract.h` generado incluye en vez de definirlos. Los tres son C99 simple que
cualquier módulo, en C o C++, puede incluir; el target `dwe::ui_backend_abi` solo añade su carpeta. El lado del host es
`dwe_ui_host`: sus caps, su `user`, la tabla del contrato y las tablas del log, del lado del juego del contrato
(ajustes, comandos, reportes, sonidos), de archivos, texto, entrada y gráficos, más el reloj y `last_error`. El lado del
backend es `dwe_ui_backend_api`: create, destroy y una subtabla por faceta de `ui::Backend` (frame, screens, look, hud,
addons). La función de entrada de un backend (`dwe_ui_backend_entry_fn`) la rellena tras comprobar la versión mayor de
la ABI del host, sus caps y el hash del contrato. Un `dwe_ui_dev_api` opcional reúne la inspección, la recarga y los
scripts. Desde la ABI 1.1 `extension(name)` da las tablas que un backend añade además de las facetas;
`dwe_ui_documents.h` (`dwe_ui_documents_1`) es la que da RmlUi, las llamadas de `ui::Backend` que hablan de documentos,
skins, fuentes y addons por nombre, así que toda la superficie de RmlUi cruza el header C. Desde la ABI 1.2 la tabla del
contrato también describe los resultados de sus consultas y acciones (`dwe_ui_result`, `dwe_ui_result_field`; ver
[resultados](../modding/ui-api.md#results)). Los valores cruzan como `dwe_ui_value`: bool, entero, Q16.16, double y
trozos UTF-8. El perfil T0 (`DWE_UI_PROFILE_PS1`) quita los double y los textos. Las claves cruzan como `dwe_ui_key`, un
id de entrada y hasta tres índices. Los argumentos con que se abre una pantalla llegan como `dwe_ui_field` con las
claves de los argumentos de esa pantalla, y la tabla de un evento como campos cuya `key.entry` es el lugar del campo en
`result_fields`, desde 1. Desde la ABI 1.3 un backend que nombra `DWE_UI_CAP_TYPED_VALUES` en sus `uses_caps` recibe las
claves de texto, los enums, los assets y los números enteros y de punto fijo como esos tipos: un enum es su lugar en el
conjunto de ids de la entrada (`dwe_ui_entry_sets::value_set`), y una clave de texto y un asset son ids que da el host
(`id_of`, `id_text`). Un valor que no cabe en su tipo cruza tal cual, y cualquier otro backend recibe textos y doubles
como antes. La ABI 1.4 añade `texture_create_mipmapped` a la tabla de gráficos; con un host cuya tabla acaba antes se
usa `texture_create`. La ABI 1.5 añade las acciones del mapa del mundo a las de entrada, y la 1.6 la cuarta casilla de técnica del combate. Cada struct empieza por su `size`, así que una versión menor solo añade al final.
`dwe_ui_backend_c99_tests` compila el header como C99 en los dos perfiles y comprueba sus tamaños y offsets. El
generador falla si los tipos de valor y de entrada que nombra no coinciden con `dwe_ui_types.h`.

`DweUiBackend.hpp` es el lado C++, solo cabecera para que un backend fuera de dwe necesite solo esta carpeta: ayudas
para valores y claves, `OwnedValue` (un valor que guarda su texto), `plainValue` (el texto o el número que un valor con
tipo representa), `refusal` (por qué un backend no puede correr en un host) y `ui_backend::Instance`, que pide su tabla
a una entrada, la comprueba, crea el backend y lo destruye consigo. El módulo `ui_backend` añade `RecordingBackend`, un
backend que no dibuja nada: lee por la tabla del contrato del host los ajustes que el host dice que cambiaron, apunta
pantallas, aspectos y eventos, y en el siguiente update manda los comandos, reportes y sonidos que un test dejó en cola.
Sus scripts `eval` también los ponen en cola por nombre del contrato: `command`, `report` y `echo`, que manda un comando
con el valor que tenía un ajuste la última vez que lo leyó. Su registro se reproduce en otro backend con `replay`. Su
entrada estática es `dwe_ui_backend_entry_recording`.

`ui::tableBackend(entry)` (`UiTableBackend.hpp`) es lo que `ui::createUi` recibe para correr un backend del header C:
`ui::Backend` sobre la tabla que da la entrada, así que las llamadas del juego llegan al backend igual que a RmlUi. Los
ajustes se quedan en dwe: `UiDesc::contract` le da al host el contrato del juego (el `dwe_ui_contract_table`
generado), `ContractKeys` convierte sus nombres en claves y al revés (`player.chart.3.level` es la entrada
`player.chart.<n>.level` con índice 3; un índice también puede ser uno de los nombres de un conjunto de ids,
`player.tool.2.icon`, de una lista que da el contrato o, para las especies y las interfaces, una que el host llena a
medida que las encuentra), y `ContractStore` guarda los valores de los ajustes, le dice al backend qué
claves cambiaron antes de su update, responde lo que lee por `dwe_ui_host::game` y guarda para las facetas los
comandos, reportes y sonidos que manda. Una opción es un ajuste y un comando con un mismo nombre, y un
nombre que tienen varias pantallas usa la entrada de la primera. Un ajuste que el contrato no nombra no tiene clave: un
backend con la extensión de documentos lo recibe por nombre (`set_setting`), así que los ajustes propios de la UI
clásica siguen llegando a sus documentos; cualquier otro no lo ve, y el host lo dice una vez en el log. Un grupo que la tabla deja en NULL (look, hud, addons, dev) no responde nada; los documentos
por nombre necesitan el grupo dev o la extensión de documentos. Los archivos cruzan prestados: `HostFiles::borrow`
da los bytes del host y los devuelve al terminar, y un texto más largo que el búfer de quien llama se formatea una
vez y se sirve entero en la siguiente llamada. Los tests del contrato (`ui_contract_tests`) meten un ajuste y
esperan el comando de vuelta tanto en el backend de grabación como en RmlUi.

Un backend sin la extensión de documentos recibe la entrada lista para usar. `tick` trae los pasos de menú del
dispositivo del jugador (`DWE_UI_NAV_*`), con las repeticiones de una dirección mantenida; Start cuenta como el paso de
menú mientras el juego no tiene un menú que abrir (`DWE_UI_NO_SCREEN` en `set_menu_screen`). Cada evento del puntero
dice dónde está, y las partes de un paso de la rueda se suman hasta hacer uno entero. `dwe_ui_create::pack_folder` es la
carpeta de assets del `addon.yaml` que pidió el backend (`ui/addons/modern`), o `ui` si lo eligió el juego: ahí lee el
backend sus archivos.

### Respuestas para un backend {#ui-answers}

`dwe_ui_host::game` también responde las consultas del contrato y lanza sus acciones, así que un backend las tiene sin
Lua y sin una segunda copia de la lógica. El módulo `ui_answers` corre los `ui/api/*.lua` del pack del juego, los mismos
scripts que cargan los documentos de la UI clásica, en una VM de scripts del host: su `ui.setting` lee los ajustes del
host, `ui.send` pone en cola un comando como lo haría el backend, y `text` es el catálogo del juego. `ui` solo conoce la
interfaz (`UiContractAnswers.hpp`); la app entrega quien la crea en `UiDesc::answers`, y sin ella las dos llamadas
fallan con un mensaje. La VM arranca la primera vez que un backend pide algo o, en uno sin la extensión de documentos,
cambia un ajuste, así que la UI clásica nunca la paga.

La `Ui` cierra el contrato antes de destruir el backend: las respuestas acaban y se sueltan las pantallas, así que una
consulta, una acción, un comando o un reporte mandados desde el `destroy` del backend dan 0 y una línea en el log. Un
ajuste se sigue leyendo, y también las demás tablas del host.

Una respuesta cruza como filas (`dwe_ui_field`). `key.entry` es el lugar del campo en los `result_fields` del contrato,
desde 1, o 0 para la respuesta misma, y `key.index` su lugar en cada lista que lo rodea, de fuera hacia dentro, desde 0
(el generador rechaza más de 3 listas una dentro de otra). Una lista va antes que sus elementos como una fila
`DWE_UI_V_TABLE` con cuántos son, y un registro como una con 1; un campo que falta no tiene fila, y `nil` ninguna. Una
consulta con más filas que el sitio de quien llama dice cuántas necesita. Una acción da 1 cuando se pidió al juego, o 0 y
el motivo. Una tabla donde el contrato dice un valor, o al revés, es un error que nombra el campo.

Los mismos scripts dicen qué ajustes son eventos (`event_source`), y el host los dispara en un backend sin documentos
cuando el ajuste cambia. Los tests del juego hacen cada consulta y acción por la tabla C, con los ajustes vacíos y
llenos y con valores simples y con tipo, y comparan cada una con lo que recibe el Lua de los documentos.

### Backends enlazados y bibliotecas {#ui-plugins}

La lista de CMake `DWE_UI_BACKENDS` (por defecto `rmlui`) nombra los backends que enlaza el juego; el primero es el
de serie. CMake escribe sus entradas estáticas en una tabla que el juego le pasa a `ui::chooseBackend`
(`UiBackendChoice.hpp`) con lo que pide el pack de UI: la clave `backend:` de su `addon.yaml`, o el nombre de un
backend enlazado o un archivo de biblioteca junto al `addon.yaml`. Una biblioteca solo se abre si el juego se compila
con `DWE_UI_PLUGINS` (apagado por defecto, porque la biblioteca de un pack corre código nativo), solo desde un pack en
disco, solo dentro de la carpeta del addon, y debe exportar `dwe_ui_backend_entry`. `checkBackendUiApi` rechaza un
backend de otra versión mayor de la ABI, uno cuyo rango `ui_api` deja fuera la versión del juego, o uno hecho para
otro contrato (`contract_hash` distinto de 0 o del del juego). Lo que no se puede cumplir nunca para el juego: una
línea en el log dice por qué y corre el de serie. Los tests del contrato cargan una biblioteca de prueba pequeña en
Linux y comprueban cada rechazo.

Un backend que vive en otro repositorio entra en la compilación con `DWE_UI_BACKEND_DIRS`, una lista de CMake y variable
de entorno de pares `nombre=carpeta`: el `CMakeLists.txt` de la carpeta hace el target `ui_backend_<nombre>` con la
entrada `dwe_ui_backend_entry_<nombre>`, y el nombre se suma a los enlazados después del de serie. `dev.sh` monta cada
carpeta en su misma ruta y solo para leer, así que las rutas deben ser absolutas.

`dwe_ui_plugin_smoke [biblioteca]` abre la biblioteca de un backend como lo hace el juego, por defecto el backend de
grabación (`recording_backend`) junto al programa, le manda un ajuste y espera el comando que vuelve. No necesita
ventana, contenido ni fuentes, así que el mismo programa comprueba el camino de los plugins en Windows: compila los dos
con `PRESET=windows-cross packages/tooling/dev.sh build --target dwe_ui_plugin_smoke`, cópialos a una carpeta y córrelo.
El programa enlaza todo el motor, así que un PC sin driver de Vulkan también necesita el `vulkan-1.dll` que la
compilación deja a su lado.

## Límites {#limits}

`packages/tooling/ci/arch_limits.py` mide el código C++, Lua, Rust, TypeScript y Python de `apps/` y `packages/` (las
medidas de funciones, anidación y clases, en C++ y Python); el código generado y los datos quedan fuera. Pasar un
límite de aviso es un aviso. Pasar un límite de error es un error en cualquier lugar: todo el árbol cumple los
límites y el CI corre `arch_limits.py --strict`, que falla en cualquier lugar que pase un límite de error. El lint exige
los mismos límites a los archivos que un cambio agrega, mueve o edita; sin `--strict` un archivo sin tocar fuera de
`packages/features`, `packages/engine/modules` y `packages/engine/routing` solo avisa, así una corrida local sobre
código viejo no hace ruido.

| Métrica | Aviso arriba de | Error arriba de |
|---|---|---|
| Líneas de un archivo | 300 | 500 |
| Líneas de una función | 40 | 80 |
| Anidación de bloques de control en una función | 3 | 3 |
| Complejidad cognitiva de una función | 15 | nunca |
| Miembros de una clase | 20 | 20 |
| Includes locales de un header | 10 | 10 |
| Variables globales y static mutables fuera de `platform` | 0 | 0 |
| Tablas literales de más de 20 filas | 0 | nunca |
| Archivos llamados `Manager`, `Helper`, `Util` o `Misc` | 0 | 0 |
| Archivos C++ sin PascalCase (nuevos o movidos) | 0 | 0 |
| Archivos bajo `include/dwe/` o bajo un `src/` dentro de `src/` | 0 | 0 |
| Headers públicos de un paquete | 12 | nunca |
| Nombres de header público que comparten dos paquetes | 0 | nunca |
| Paquetes sin el README de forma fija | 0 | 0 |
| Llamadas a `take*()` en `apps/game` y las features | 0 | nunca |
| Includes a archivos privados de otro paquete, includes de juego en `packages/engine` | 0 | 0 |

Algunas reglas son error en todos lados: en la raíz solo `apps/`, `packages/`, `vendors/` y archivos de
configuración, ningún ciclo de dependencias entre paquetes, ningún nombre de header público plano en dos paquetes,
ninguna llamada a `take*()` de una feature a otra (las features se hablan con eventos de dominio), ningún test que
pase sin comprobar nada y ningún módulo que la build solo-dwx del `CMakeLists.txt` raíz (`DWE_DWX_ONLY`, el job host
del release de Android) agregue antes de los módulos de los que depende. Un archivo que registra un reporter o listener de doctest puede guardar en un static el estado
que comparte con el `main` de los tests, porque doctest los construye él mismo. El reporte también cuenta, sin límite,
los archivos de producción de más de 500 líneas, los archivos C++ de cada carpeta y los archivos de `apps/game`.

### Código nuevo o movido {#new-or-moved-code}

Un archivo es nuevo o movido cuando el cambio agrega su ruta y no se va ningún archivo con el mismo nombre: un archivo
que sale de partir uno grande, o que se renombra en PascalCase cuando su módulo se muda (D8), es código nuevo; una
carpeta que solo cambia de lugar conserva los nombres de sus archivos y sigue siendo código viejo. Un paquete cuyo
archivo de build es nuevo es un paquete nuevo, y su README tiene que tener la forma fija.

## Tests que necesitan los assets del usuario {#tests-that-need-the-users-assets}

Un test que necesita el disco del usuario o el contenido extraído (`DWE_DISC`, `DWE_CONTENT`, `DWE_DECOMP`) toma la
ruta de `TestSupportUserAssets.hpp`. Sin ella, el caso queda marcado como omitido
(`dwe::test_support::skipCase`) y vuelve; un caso que no comprueba nada después de marcarse cuenta como omitido, y una
corrida en la que todos los casos se omitieron sale con 77, que ctest muestra como omitido (`SKIP_RETURN_CODE`). Nombra
ese caso «the user's disc…» para que tenga su propia entrada de ctest. Un test que vuelve antes sin marcarse es lo que
cuenta el límite «tests que pasan sin comprobar nada».

## Mapa de features {#feature-map}

`apps/docs/features.yaml` lista cada feature a la que llega el jugador, el módulo dueño, cómo llegar a ella y los tests que
la prueban. Un pull request que agrega o cambia una feature actualiza su entrada y muestra la evidencia que nombra.

```yaml
- id: coop.rejoin
  module: coop
  reach: "Play online → Join; cut the guest's network and join again"
  proof:
    unit: [apps/game/tests/CoopRejoinTests.cpp]
    e2e: []
  evidence: "the guest back in their seat"
```

`packages/tooling/ci/feature_map.py` revisa que cada entrada tenga todos los campos, un módulo que exista y archivos de prueba
que existan; una feature sin prueba es un hueco que cuenta como aviso.
