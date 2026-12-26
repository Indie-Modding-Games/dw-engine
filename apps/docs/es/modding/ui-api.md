# API de la interfaz

Lo que el juego ofrece a los documentos de la interfaz (`ui/<pantalla>/`) y lo que acepta de ellos, pantalla por
pantalla. Un aspecto o un mod que rehace una pantalla trabaja contra esta lista: lo que está aquí es estable dentro de
una versión mayor, lo que no está puede cambiar sin aviso. Cómo se cargan y se pintan los documentos está en
[UI](../architecture/ui.md); el estilo de cada pantalla, en [aspectos](skins.md).

## Ajustes, comandos, estados, opciones y argumentos

- Un **ajuste** es un valor que el juego publica y el documento lee con `ui.setting("nombre")`. Cuando cambia, el
  documento recibe `on_setting(document, nombre)`.
- Un **comando** es lo que el documento manda con `ui.send(commands.Nombre, valor)` y el juego atiende: abrir un menú,
  usar un objeto, guardar; una opción que cambia va como `ui.send(option_ids.Nombre, valor)`. Las dos tablas salen del
  contrato (`ui/api/commands.lua`), y los documentos del propio juego nunca mandan un nombre escrito como texto. Un
  comando que el juego no conoce queda en el log como aviso, no se pierde en silencio.
- Un **estado** es lo que el documento cuenta con `ui.report("nombre", valor)` y el juego lee cuando lo necesita:
  por ejemplo si una página enseña ahora un modelo en 3D. Vale el último valor; no es una petición que el juego
  atienda una vez como un comando.
- Una **opción** es un ajuste del jugador (los de «Opciones»): el documento lo lee como un ajuste y lo cambia
  mandando su nombre con el valor nuevo.
- Un **argumento** es un valor con el que otro documento muestra este: `ui.show("nombre", modal, {clave = valor})`
  lo pasa y el documento lo lee en `on_show(document, args)`. `args` siempre es una tabla (vacía si no hay
  argumentos) y solo lleva sí/no, números y textos. Así un menú le dice al siguiente dónde empezar sin pasar por un
  ajuste del juego.

En un nombre, `<n>` es un número desde 0 y `<id>` un identificador (minúsculas, cifras y `_`). Así,
`hud.meter.<n>.value` cubre `hud.meter.0.value`, `hud.meter.1.value`...

## Funciones del motor y ayuda en el editor

- Una **función** es parte de la API propia del motor, igual en todos los documentos: la tabla `ui`, `hooks`, `t`,
  `document_name`, los manejadores que el documento define (`on_show`, `on_tick`...) y los métodos de sus elementos
  (`Element:set_class`) y eventos. Sin firma es un campo de solo lectura. Un test comprueba que lo declarado es justo
  lo que el motor da.
- `packages/content/schemas/ui_api/ui_api.d.lua` tiene esas funciones y las de los espacios de la API con sus parámetros, para
  el servidor de Lua (LuaLS): añade la carpeta a `workspace.library` en tu `.luarc.json` y el editor completa nombres
  y tipos. Los tests lo generan junto con esta página.

## Espacios de la API: consultas, acciones y eventos

Además de los ajustes sueltos, la interfaz tiene espacios con nombre (`clock`, `field`, `partner`, `bag`, `player`,
`options`, `battle`, `versus`, `story`, `dialog`, `naming`) que cualquier documento usa igual, sea de la interfaz de
serie o de otra:

- Una **consulta** lee el juego y devuelve una tabla nueva: `partner.status()`, `bag.slot(3)`, `clock.now()`.
  Cambiar esa tabla no cambia nada del juego.
- Una **acción** pide algo al juego: `bag.use(3)`, `options.set("digital_time", false)`. Comprueba sus argumentos y
  devuelve `true`, o `false` y por qué; el juego vuelve a comprobarlo y responde con un evento.
- Un **evento** llega a las funciones que el documento registra con `hooks.on("bag.changed", función)`. La función
  recibe una tabla con `version` (la de la tabla del evento), `name` (el ajuste que cambió) y `value`, y el documento.
  `hooks.off` la quita; un documento registra como mucho 64. Los eventos llegan también a los documentos ocultos: una
  pantalla que solo dibuja mientras se ve lo comprueba con `ui.is_visible(document_name)`.

Los espacios viven en `ui/api/<espacio>.lua` del paquete del juego y se cargan una vez, antes que cualquier documento.
Lo que ocultan las «Mejoras» apagadas también lo ocultan aquí: `partner.extras()` da `nil` si el jugador tiene
apagados los extras del estado.

## Maquetación

Una pantalla que se maqueta de dos formas pregunta cuál quiere el aspecto con `ui.layout("opción")`, que da el valor
que el aspecto pone a esa opción en esa pantalla o `nil` (`skin.yaml`, `layout:`; ver [aspectos](skins.md)). Los
scripts no preguntan por el id del aspecto (`ui.setting("ui_skin")`) ni por sus clases para decidir la disposición.

## Ids y niveles {#ids-and-tiers}

Además de su nombre, cada entrada tiene un id numérico estable, para que una interfaz escrita en otro lenguaje, o una
hecha para una consola chica, hable con el juego sin textos. `packages/content/packs/ui/contract.ids` los guarda: una
línea por entrada con su id, pantalla, tipo y nombre. El archivo solo crece. Una entrada nueva recibe el id siguiente,
una que el contrato ya no tiene queda en el archivo marcada `retired`, y un id nunca pasa a otra entrada. Mover una
entrada a otra pantalla cuenta como una entrada nueva. Corre `python3 packages/tooling/codegen/ui_contract.py ids`
después de cambiar el contrato; el build falla mientras el archivo esté viejo, y el lint del CI falla cuando un cambio
borra una línea o le cambia el número.

A un backend se le dice qué pantalla abrir por su índice, que el mismo archivo guarda tras las entradas (`screen`,
índice, nombre) y que `dwe_ui_contract.h` y `ui_api.d.ts` también dan por nombre. Una pantalla cuyas entradas son de un
espacio de nombres que otras también usan (la caja del nombre lee `naming`) no tiene archivo propio: está en `screens:`
de `contract.yaml`, con lo que muestra y lo que usa. El juego puede conocer una pantalla por un nombre más viejo que el
del contrato (`UiDesc::screenAliases`).

`packages/tooling/ci/contract_names.py`, parte del lint, lee los nombres que publican las fuentes del juego y los que
leen o envían los scripts de las interfaces, y falla con cada uno que no tiene fila en el contrato: sin ella un ajuste
no tiene id y un backend que no sea el de los documentos no lo recibe. `contract_names.yaml`, a su lado, lista los
pocos nombres que quedan fuera, cada uno con su razón. Un marcador es una parte entera entre puntos.

El build escribe el contrato como datos de C junto a `CommandId.hpp`: `dwe_ui_contract.h` con un `EntryId` por entrada
(`EntryId.hpp` para C++), el tipo de la clave (una entrada y hasta tres índices de sus marcadores), un descriptor por
entrada (tipo, valor, cotas de los índices, ritmo, pantalla, niveles) y un hash de todo lo que un backend usa. Los
tipos de la clave y del descriptor son fijos en `packages/ui_backend/include/dwe_ui_types.h`, que el header incluye.
Una interfaz hecha para otro hash no debe arrancar. `ui_contract.py ts` escribe los mismos nombres, tipos de valor e ids
para TypeScript en `packages/content/schemas/ui_api/ui_api.d.ts`.

Una entrada puede decir más que su valor, y todo es opcional:

| Campo | Qué dice |
|---|---|
| `id` | fija el id que la entrada ya tiene en `contract.ids`; uno distinto falla |
| `index` | por marcador: el `<n>` más alto, un conjunto de ids o `any` (`index: [8, bar_field]`) |
| `number`, `unit`, `min`, `max` | un Number como `int`, `real` (el valor por defecto), punto fijo `q16` o `q8`, en una unidad como `px`, `seconds` o `world`, dentro de un rango |
| `text`, `set`, `max` | un Text como `key` de texto, un `enum` de un conjunto cerrado, un `asset`, o un `literal` (el valor por defecto) de hasta `max` bytes |
| `rate` | `frame`, `change` (el valor por defecto) o `demand` (el de consultas y acciones) |
| `tiers` | las plataformas que la responden: `T0` (retro, memoria fija), `T1` (móvil y portátil), `T2` (escritorio), `T3` (web) |
| `fields`, `max` | lo que devuelve una consulta o acción que da un Table (ver [resultados](#results)) |

Los conjuntos de ids están al principio de `contract.yaml` (`id_sets`): listas cerradas de valores, los nombres de un
tipo (`of: Option`), o conjuntos abiertos que el juego llena al arrancar con lugar para `max` (especies, interfaces).
Un archivo de pantalla puede fijar los `tiers` de todas sus entradas; si no, cada entrada está en los cuatro, salvo
consultas y acciones, que esperan en T0 hasta que el juego las responda ahí. El build de T0 guarda solo sus entradas,
empacadas en 8 bytes cada una y sin nombres: `ui_contract.py size` imprime el tamaño de la tabla en los dos perfiles.

## Resultados {#results}

Toda consulta o acción cuyo valor es `Table` dice qué trae la tabla, para que un editor la complete y una interfaz en
otro lenguaje la lea sin adivinar:

```yaml
  - kind: Query
    name: "partner.techniques"
    value: Table
    max: 3
    fields: [slot:int, name:key, mp:int, target?.x:real, target?.y:real, marks*4:bool]
```

Un campo es un nombre y un tipo: `bool`, `int`, `real`, `text`, `key` (una clave de texto), `asset`, `any` o un conjunto
cerrado de ids. Un punto entra en una tabla propia (`target.x`). Tras el nombre, `*4` es una lista de hasta 4, `*any`
una lista sin tope declarado y `*0-4` una lista cuyo primer índice es 0, y `?` dice que puede faltar. `max` en la
entrada hace del resultado una lista de filas. Un resultado que puede ser `nil` termina en `?` en su firma.

Las definiciones de Lua (`ui_api.d.lua`) reciben una clase por resultado, `ui_api.d.ts` una interface, y los datos de C
un `dwe_ui_result` con sus `dwe_ui_result_field`; ahí también cada evento tiene el suyo (`version`, `name`, `value`). Los nombres y los tipos entran en el hash del contrato. Un test le
hace todas las consultas a los adaptadores del juego, con los ajustes vacíos y llenos, y compara lo que devuelven.

## Versiones

La API de la interfaz lleva su propia versión, aparte de la [API de Lua](lua-api.md): una versión menor añade
nombres, una mayor quita alguno o cambia lo que significa. Mientras sea 0.x describe lo que las pantallas usan hoy y
puede moverse entre versiones del juego.

| Versión | Cambios |
|---|---|
| 0.68.0 | La opción `nature_volume` (0 a 10, 7 por defecto): el volumen del [ambiente de los mapas](../modules/game/ambience.md), e `island_nature` (activa por defecto): si los mapas del original también lo tienen |
| 0.67.0 | Las opciones `living_maps` y `camera_depth`: lo que se mueve en los mapas dibujados por capas y su profundidad al mover la cámara |
| 0.66.0 | El constructor de mazos de los duelos de cartas: la pantalla `card_deck` con sus ajustes (`card_deck.*`) y su orden `card_deck_action`. La tienda de sobres pone una carta en el mazo: `card_market.deck`, `card_market.card.<n>.in_deck`, la acción `deck` y el aviso `in_deck` |
| 0.65.0 | La caja de pausa tiene entradas propias: su argumento `options`, si las opciones se pueden abrir desde esta pausa (no en un combate, un guion o una escena). `options.list()` ya no da las 26 opciones que todos tienen puestas; `options.list("developer")` sí, para el menú de desarrollo. La zona segura de un teléfono: `safe_area.left`, `safe_area.top`, `safe_area.right` y `safe_area.bottom`, en píxeles |
| 0.64.0 | El mapa del mundo: los ajustes de la pantalla nueva (`world_map.level`, `label.<n>`, `badge.<n>`, `plate`, `card`, `way.<n>`, `route`, `filter.<n>`, `search_*`...), seis comandos (`world_map_tool`, `world_map_level`, `world_map_filter`, `world_map_way`, `world_map_result`, `world_map_player`) y tres informes con los que una piel dice al juego sus colores, lo que miden sus nombres y dónde están sus paneles ([cómo funciona](../modules/apps/game.md#mapa-del-mundo)). Sigue todo lo que el mapa publicaba antes. `Element:text_width` mide un texto en su fuente |
| 0.63.0 | Clásico o Retail: `options.style()` y `options.set_style(style)` sobre el grupo de estilo, cuyas opciones tienen un valor `classic` y otro `retail` en `options.list()`; `options.follows_host(name)`: si la opción la pone el anfitrión del cooperativo (`options.host.<name>`); las opciones `map_art` e `item_art`; el aviso `styles` de `software_notice` |
| 0.62.0 | La tienda de sobres de cartas (`card_market.*`), con una fila y un id por ajuste, y su orden `card_market_action`; la opción `card_shop`; `options.available(name)`: si está instalado el contenido que cambia una opción (`options.available.<name>`) |
| 0.61.0 | `ui.frames()`: los fotogramas dibujados hasta ahora, para que una página con tiempo cuente solo lo que estuvo en pantalla; la mesa de cartas (`card_duel.*`), con una fila y un id por ajuste |
| 0.60.0 | `title.hour`: la hora del ordenador del jugador al mostrarse la portada (0 a 23), para una primera pantalla que sigue el momento del día |
| 0.59.0 | Cada pantalla que muestra el juego tiene la suya en el contrato, con su índice en `contract.ids`: también las 12 cuyas entradas son de un espacio de nombres (`story_textbox`, `naming_box`, `pause_box`, `panel_home`, `care_hud`, `care_achievements`, `bug_report` y las cinco en línea). `save_slots` declara su argumento `fresh`. `options.value_of` también acepta el nombre de una opción. Un backend del header C recibe los argumentos de pantalla, los campos de los eventos, las respuestas de las consultas y las acciones por las claves del contrato, y las claves de texto, los enums, los assets y los números enteros como tales si los pide ([respuestas](../architecture/modules.md#ui-answers)) |
| 0.57.0 | Los ajustes que la interfaz clásica ya leía sin fila están en el contrato, cada uno con su id: las tiendas, los intercambios, la sala cooperativa, las ranuras y la máquina de guardado, el título y la partida nueva, el guardaobjetos, la caja de descartar, la rocola, las filas de las colecciones, el mapa del mundo, las cajas del entrenamiento, el curling, la inscripción a la copa y su cuadro, la pesca, la caja de huevos, los números del campo y el menú de desarrollo |
| 0.56.0 | Cada consulta que da una tabla dice sus campos en el contrato ([resultados](#results)), con una clase por cada una en las definiciones de Lua y una interface en TypeScript; `bag.slot()` da `care`, como ya decía el contrato |
| 0.55.0 | Las casillas de herramientas de la página del jugador como datos: `player.tools()` (id, owned, sprite, icon, icon_rect, gauge, gauge_full) a partir de los ajustes `player.tool.count` y `player.tool.<n>.<id>`; con más de cuatro herramientas se pasan de cuatro en cuatro; la pista de campo del kit de cacas en `carer.state()` (`hint`, `hint_x`, `hint_y`, `hint_angle`; ajustes `poop_care.hint*`) y el glifo de la acción `scoop` para `set_prompt`; la entrada Cuidador de `pause_menu` (clase `has-top-row` del panel en la rejilla del original) que abre `care_achievements` en su nueva sección `carer` (nivel, siguiente premio, racha limpia y medalla de cuidador maestro), con `carer.next_reward()`, `streak` y `streak_next` en `carer.state()` (ajustes `poop_care.streak*` y `poop_care.next_reward.*`); la recompensa de cada logro en `carer.achievements()` (`reward`; ajustes `poop_care.achievement.<n>.reward.*`); y `field.panels_shown()`, si se ven los paneles de estado del campo (ajuste `hud.shown`) |
| 0.54.0 | `Element:pixel_ratio()`: los píxeles de la ventana en un dp, para que un script ponga una caja en píxeles enteros (la burbuja de necesidades del HUD no se deforma mientras el compañero anda) |
| 0.53.0 | El tamaño y la opacidad de los botones táctiles y la frecuencia de actualización de la pantalla: las opciones `touch_scale`, `touch_opacity` y `refresh_rate`, y los ajustes `touch.available` y `refresh_rate.available` que dicen si la ejecución tiene botones táctiles o una frecuencia que pedir |
| 0.52.0 | `ui.upper` y `ui.lower` aceptan un idioma opcional y escriben las mayúsculas como él (İ e ı del turco, mayúsculas griegas sin tildes), y conocen las letras del vietnamita |
| 0.49.0 | El espacio de nombres `weather`: `weather.battle()` da el clima del campo en el combate en curso (`kind`, y las especialidades que favorece, `up`, y frena, `down`, como claves de texto), de los ajustes `battle.weather.kind`, `battle.weather.up.<n>.name` y `battle.weather.down.<n>.name`; la opción `weather_effects` |
| 0.50.0 | Los ajustes `partner.weather.likes` y `partner.weather.dislikes`: el clima que le gusta y el que no a la especie del compañero, para la página de estado (la opción `weather_effects`) |
| 0.48.0 | La página `traits` del menú del compañero: los ajustes `partner.traits.on` (el conjunto de reglas tiene rasgos) y la lista `partner.trait.<n>` con `id`, `name` y `description` (las claves de texto `trait_names.<id>` y `trait_descs.<id>`) y `species` (la forma de la que viene); la pestaña `perks` de la página del jugador: los ajustes `player.perks.on` (el conjunto de reglas tiene ventajas por nivel del jugador) y `player.perks.level.<n>` para los niveles 1 a 10, cada uno una lista `clave=valor` de las ventajas que fija ese nivel (claves de texto `pause_menu.perk.<clave>`) |
| 0.51.0 | `partner.profile.level`, la etapa del compañero (1 Bebé I a 6 Mega), y `evolution_notice.stage`, la etapa de la nueva forma cuando la escena de evolución la dibuja, para sus insignias de etapa, coloreadas con la tabla de colores de etapa de la skin (clases `.stage-<etapa>`, ver [skins](skins.md#colores-de-etapa)) |
| 0.47.0 | `carer.achievements()` da a cada logro que cuenta algo su `progress` y su `goal` (nil para uno sin contador), de los ajustes `poop_care.achievement.<n>.progress` y `poop_care.achievement.<n>.goal` (-1 si no tiene); la pantalla `care_achievements` pasa a ser una lista con una ficha de detalle y secciones |
| 0.46.0 | La pantalla `collections` entra en el contrato: sus ajustes `collections.medals.*` y `collections.cups.*`, el argumento `page` y el informe `collections.cup_filter`. Abierta desde el mostrador de la arena (argumento `counter`), confirmar envía `collections_enter_cup` con el id de la copa (`collections.cup.<n>.id`) y el rechazo del mostrador vuelve como la clave de texto `collections.notice`, subiendo `collections.notice_count` cada vez. El informe `collections.medal` nombra la medalla base conseguida que el juego gira en 3D en la ficha |
| 0.45.0 | Flechas de daño: `battle.numbers()` da a cada número un `advantage` (2 y 1 para una ventaja, -1 y -2 para una desventaja, 0 si no hay o con la nueva opción `damage_arrows` apagada), desde `battle.damage.advantages`. La opción `wild_evolution` ([combate](../modules/game/battle.md#extras-del-ruleset)). Los iconos de especialidades añadidas en la tira de versus: `versus.f.<n>.menu.<n>.icon_image` e `icon_images` en `versus.fighters()` |
| 0.44.0 | Las técnicas que añaden los paquetes: `partner.technique.pages` (las páginas de 56 celdas de la rejilla; de la celda 56 en adelante están ellas), `partner.technique.row.<n>.special` (la especialidad de cada fila pasada la primera página) y `partner.specialty.<n>.name` / `icon` (las especialidades añadidas de un ruleset); `battle.menu.<n>.icon_image` e `icon_image` en `battle.commands()`: el icono de una especialidad añadida |
| 0.43.0 | `player.city.ids`: los habitantes de la pestaña Ciudad por id de especie, para que una especie de un pack de la lista encuentre su casilla del gráfico por id |
| 0.42.0 | `options.value_of(option, value)`: el valor que toma una opción para un valor publicado, según sus reglas tal como las da `options.list()`, las que aplica `options.get`; una pantalla que lista filas propias junto a las opciones del juego las lee igual |
| 0.41.0 | Todos los comandos que envían las pantallas del juego entran al contrato, cada uno en su pantalla: el título (`main_menu`: `play`, `continue`, `erase`, `versus`, `title_options`, `title_skin_picker`, `title_landing`; `save_slots`, `new_game_mode`, `new_game_rules`, `new_game_randomizer`), las cajas del campo (`sleep_menu`, `save_machine`, `egg_box`, `destination_choice`, `fishing_bait`, `world_map`), las tiendas (`shop_menu`, `shop_haggle`, `shop_job_rules`, `card_shop`, `merit_shop`, `item_keeper`, `jukebox`, `trade_menu`, `discard_menu`, `tournament_schedule`), el `ds_settings` de la consola táctil y el `dev_menu` oculto (`dev_menu_run`, `dev_menu_close` y los interruptores `dev_tools` y `free_exploration`); `coop_open`, `coop_connect` y `coop_close` del lobby cooperativo, `battle_throw` del combate y la opción antigua `minimap_visible`. El `ui.send` de un addon ahora también los deja pasar. `ui/api/commands.lua` nombra además cada opción por su id en la tabla `option_ids`: `ui.send(option_ids.Vsync, true)` |
| 0.40.0 | La pantalla `bird_transport` entra al contrato: sus ajustes `bird.*` y el comando `bird_action`. La tabla `commands` (`ui/api/commands.lua`, generada) nombra cada comando por su id: `ui.send(commands.BirdAction, "up")` |
| 0.39.0 | `set_prompt` acepta `key:<nombre>` (`key:enter`, `key:backspace`): esa misma tecla, solo en el teclado; `help_prompt` en `options.list()`: la acción cuyo control nombra `{key}` en la ayuda de la opción |
| 0.38.0 | `free_exploration` y `dev_tools` dejan las opciones de `pause_menu`: son interruptores de desarrollo, en el menú de desarrollo oculto (Ctrl+Shift+F9); la pantalla `coop_duel` de los duelos amistosos entre jugadores en cooperativo, con sus ajustes `coop_duel.*` y los comandos `coop_duel_challenge`, `coop_duel_answer` y `coop_duel_cancel`; el espacio `carer`: la bolsita, el aviso de la tecla y la puntuación de cuidador de la recogida de cacas en `carer.state()` con `prompt_x` y `prompt_y` (ajustes `poop_care.prompt_x` y `poop_care.prompt_y`: dónde está en la ventana la caca o la papelera del aviso), sus avisos en `carer.notice()`, `carer.achievements()` y `carer.legacy()`, los eventos `carer.changed` y `carer.notice`, y las pantallas `care_hud` y `care_achievements`; los avisos de la evolución: el documento `evolution_notice` con `evolution_notice.cancel`, `evolution_notice.fill` y `evolution_notice.life`; `partner.evolution.hours_left` y `partner.life_short` en la página del compañero; `evoreq.random` para la evolución elegible al azar; las opciones `hold_to_cancel_evolution`, `evolution_timer_info` y `random_eligible_evolution`; `hard` como valor de la opción `difficulty`; el ajuste `battle_start_stance` (la opción Postura inicial de la pestaña Juego), y `battle.command` aceptando una postura durante la entrada de un combate Folder; se quitan las opciones `choice_cancel_closes`, `fair_sickness_chance`, `fair_evolution_average`, `fair_move_forgetting`, `fair_card_stock` y `art_fixes`: esos fallos del original se corrigen siempre |
| 0.37.0 | `helper` en `battle.state()`: un invitado en cooperativo cuyo compañero no está en el combate, cuya tira indica su tecla de ánimo |
| 0.36.0 | Cómo acabó el combate del anfitrión en el cuadro final de un invitado en cooperativo: `coop_battle.outcome` (victory, fled o defeat), que el titular de `coop_battle` nombra en vez de la invitación del combate |
| 0.35.0 | El aliado al que vuela el próximo objeto de un invitado en cooperativo: `battle.ally.<n>.throw_target` y `throw_target` en `battle.allies()` (las skins iluminan su tarjeta con la clase `throw-target`), y `bag.throw_pick`, activo mientras la bolsa es la de combate de un invitado, cuyas Q y E lo eligen (la bolsa enseña esa pista) |
| 0.34.0 | La razón del aviso gráfico: `software_notice.kind`, `software_notice.reason` y sus valores `software_notice.<valor>` ([diagnóstico gráfico](../architecture/graphics-diagnosis.md)) |
| 0.33.0 | El panel de órdenes del combate Folder: `battle.folder()` y sus ajustes `battle.folder.*` (la orden activa, su fase, las órdenes en espera, el objetivo, el enemigo de cada orden en espera, la barra de defensa y la ruptura, la postura, el punto de compromiso, las letras de los enemigos y a qué enemigos apuntan las órdenes, la técnica que reemplazó una orden), la opción `battle_system` y la opción de layout `strip` de las skins ([Combate Folder](../architecture/folder-battle.md)); la orden en curso de cada aliado en cooperativo (`order_key` en `battle.allies()`) |
| 0.32.0 | Modo software ([modo software](../architecture/software-mode.md)): las opciones `auto_quality`, `render_scale` y `frame_limit`, y el aviso `software_notice` con el ajuste `software_mode` |
| 0.31.0 | El menú del compañero marca su técnica potenciada (`partner.technique.<n>.boosted`, `partner.technique.choice.<n>.boosted`: su poder y su MP ya son los potenciados), y llega la opción `boosted_techniques` ([combate](../modules/game/battle.md#técnicas-potenciadas)) |
| 0.30.0 | Los medidores de necesidades y el aviso de peligro del campo: `partner.gauges()` (el hambre, el baño y el cansancio según se acumulan: `hud.gauge.<n>.label`, `need`, `value`, `max` y `fill`), `field.dangers()` y su evento `field.danger` (las marcas sobre los monstruos salvajes que aplastarían al compañero: `hud.danger.<n>.visible`, `x`, `y` y `hud.danger.revision`), y las opciones `need_meters` y `danger_alert` |
| 0.29.0 | La pantalla `coop_battle` dice a quien no puede cerrar el cuadro final a quién espera (`coop_battle.waiting`, y `coop_battle.starter.name`, `name_key` y `number` de quien la empezó) |
| 0.28.0 | Variantes de juego: `options.variant()` nombra la variante de la partida en juego (la clave del nombre de su modo, nil en el título) y `options.locked(name)` dice si esa variante fija una opción (ajustes `options.variant` y `options.locked.<name>`); `options.set` rechaza una opción fija ([variantes de juego](../architecture/game-variants.md)) |
| 0.27.0 | La sala muestra la dificultad cooperativa del anfitrión antes de que un invitado se marque listo (`online.current.coop_difficulty`, `coop_difficulty` y `coop_difficulty_key` de `online.room()`), y llega la opción `coop_open_to_join`: si una partida cooperativa que aloja el jugador admite jugadores nuevos con la partida en marcha, aplicada al momento a la sala que aloja |
| 0.26.0 | Nueve idiomas: el cuadro de nombre pasa páginas de letras (`naming_box.pages`, `naming_box.page`, `naming_box.page_name`, `page` en `naming.state()`), y `ui.upper` y `ui.lower` conocen las letras acentuadas, griegas y cirílicas |
| 0.25.0 | La etiqueta cooperativa dice cuándo un jugador entrena en el gimnasio (`coop_hud.tag.training`, `coop_hud.tag.<n>.training`) |
| 0.24.0 | Una partida en curso admite jugadores: la lista de salas muestra una partida en marcha con plaza libre como `in_progress` (las salas de `online.list()` ganan `in_progress`), la sala dice si su partida está en marcha y si admite jugadores nuevos (`online.current.in_progress`, `online.current.open_to_join`, `in_progress` y `open_to_join` de `online.room()`), y el anfitrión la abre o la cierra a jugadores nuevos (`online.set_open_to_join`, `online_open_to_join`) |
| 0.23.0 | Todos los compañeros luchan en un combate cooperativo: la tarjeta de un aliado cuenta atrás hasta que se levanta (`battle.ally.<n>.revive_seconds`, `revive_seconds` en `battle.allies()`), y la pantalla `coop_battle` enseña la cuenta atrás de cada compañero caído (`coop_battle.fighter.<n>.revive_seconds`) y deja elegir a qué compañero van los objetos del jugador (`coop_battle.target`, el comando `coop_battle_target`). Llega la opción `coop_difficulty` (off, standard o hard) |
| 0.22.0 | La pantalla `coop_trade` intercambia objetos entre dos jugadores cooperativos: la fase (`coop_trade.phase`), el otro jugador (`coop_trade.other.*`), la bolsa de este jugador (`coop_trade.bag.<n>.*`), las dos ofertas (`coop_trade.own.<n>.*`, `coop_trade.their.<n>.*`) y las dos marcas de listo, con los comandos `coop_trade_answer`, `coop_trade_add`, `coop_trade_take`, `coop_trade_confirm` y `coop_trade_cancel`. La etiqueta de `coop_hud` dice cuándo se le puede pedir al otro jugador (`coop_hud.tag.trade`) |
| 0.21.0 | Salas de hasta cuatro jugadores: cada miembro dice cuándo su plaza está ocupada mientras su conexión aún se establece (`online.member.<n>.arriving`), y el HUD cooperativo muestra una etiqueta sobre cada uno de los otros jugadores (`coop_hud.tag.<n>.*` para el segundo y el tercero) |
| 0.20.0 | Los dos compañeros luchan en un combate cooperativo: la pantalla de combate lista los compañeros de los otros jugadores que luchan junto al de este (`battle.ally.<n>.*`, `battle.allies()`), y su compañero, su tira, su remate y su bolsa son los de este jugador. La pantalla `coop_battle` gana el papel `ally`, el MP de los luchadores, su bando y si uno es el de este jugador (`coop_battle.fighter.<n>.mp`, `.max_mp`, `.side`, `.mine`); las órdenes y los objetos van a su propio compañero |
| 0.19.0 | La pantalla `coop_battle` enseña el combate del anfitrión en la pantalla del invitado cooperativo: su papel (`coop_battle.role`), la fase, la vida de los luchadores (`coop_battle.fighter.<n>.*`), las órdenes del que empezó (`coop_battle.order.<n>.*`) y los objetos de su propia bolsa que puede lanzar (`coop_battle.item.<n>.*`), con los comandos `coop_battle_order`, `coop_battle_cheer`, `coop_battle_item` y `coop_battle_close` |
| 0.18.0 | Las salas enseñan datos reales: `online.room()` sigue la fase de la sala tal como la lleva la red (abierta, conectada, lista, jugando, cerrada) y el invitado ve el nombre del anfitrión. Las salas de la lista traen el nombre del anfitrión y el modo, las que ya juegan salen de la lista y la lista puede decir que se actualizó demasiadas veces (`list_limit`). El «solo por relevo» del perfil en línea (`online.profile().relay_only`, `online.set_relay_only(on)`, comando `online_profile_relay`) conecta las salas por el relé del servidor, así el otro jugador nunca sabe la dirección de esta máquina. Errores nuevos: `server_refused`, `no_relay`, `list_limit` (en línea) y `versus.error.refused`, `versus.error.no_relay` |
| 0.17.0 | Llega el espacio `online`: la lista de salas públicas (`online.list()`), la sala en la que está el jugador (`online.room()`), los modos (`online.modes()`) y el estado de las pantallas (`online.state()`), con sus pasos (`online.host`, `online.join`, `online.join_by_code`, `online.quick_match`, `online.set_ready`, `online.start`, `online.leave`...) y el evento `online.changed`. Los pasos de la sala son los comandos del lobby cooperativo (`coop_host`, `coop_join` con código, `coop_ready`, `coop_start`). El perfil en línea del jugador (`online.profile()`, `online.icons()`, `online.save_name`, `online.set_icon`) y `online.retry` tras un fallo. Las pantallas nuevas `online_hub`, `online_profile`, `online_status`, `online_rooms` y `online_room` solo leen por él. La pantalla `coop_hud` enseña la etiqueta sobre el otro jugador de la partida cooperativa (`coop_hud.tag.*`) y sus avisos (`coop_hud.notice.*`) |
| 0.16.0 | El trabajo en la tienda mejorado: la barra gana `shop_job.top`, `shop_job.bonus`, `shop_job.bonus_icon`, `shop_job.bonus_icon_rect`, `shop_job.tier` y `shop_job.improved` (también en `field.shop_job()`), y el comando `shop_job_rules` (el botón ? que abre el panel de reglas). Llega la opción `shop_job_mode`. Las pantallas nuevas `shop_haggle` y `shop_job_rules` se describen en la [referencia del trabajo](../reference/shop-job.md#interfaz) |
| 0.15.0 | Llegan los espacios `story` (el cuadro de texto de la historia: `story.textbox()`, `story.choice()`, `story.input()`; las acciones `story.advance`, `story.choose` y `story.cancel`; los eventos `story.changed`, `story.text` y `story.input`), `dialog` (el diálogo de guardar: `dialog.state()`, `dialog.options()`, `dialog.answer`, `dialog.cancel`, el evento `dialog.changed`) y `naming` (la caja del nombre: `naming.state()`, `naming.cell`, `naming.write`, `naming.erase`, `naming.accept`, el evento `naming.changed`). Nuevos ajustes `story_textbox.speaker`, `speaker_kind`, `options`, `first_option`, `input` y `page`, y los comandos `story_advance`, `story_choose`, `story_cancel`, `naming_write`, `naming_erase` y `naming_accept`. Las pantallas `story_textbox`, `dialog` y `naming_box` solo leen por ellos. Un addon solo los manda mientras su cuadro espera al jugador |
| 0.14.0 | Llega el espacio `battle`: el estado del combate, los luchadores, la tira de órdenes, el golpe final, la apertura, los números, las barras de los enemigos, el grito, la caja del final y lo que enseña un combate de copa (`battle.match()`), con sus acciones (`battle.command`, `battle.charge`, `battle.open_bag`, `battle.close_bag`, `battle.close`, `battle.end_count`, `battle.end_counted`) y eventos (`battle.started`, `battle.ended`, `battle.phase`, `battle.changed`...). Las pantallas `battle` y `tournament_match` solo leen por él. Llega el espacio `versus`: cada vista del versus en línea (`versus.state()`, `versus.setup()`, `versus.lineup()`, `versus.fighters()`, `versus.score()`...), sus pasos (`versus.step`, `versus.pick`) y su evento (`versus.changed`); la pantalla `versus` solo lee por él y por `battle.intro()`. Un addon solo manda las órdenes del combate en su momento: las del combate en la fase `fight`, cerrar la bolsa con la bolsa abierta y las de la caja del final en la fase `end` |
| 0.13.0 | Llega la pantalla `battle` con la tira de órdenes (`battle.menu.<n>.*`, con `mp_cost`, los PM que cuesta cada técnica), las barras de los luchadores y lo que el combate manda de vuelta |
| 0.12.0 | Los avisos entran en el contrato: `pause_box`, `field_item_notice`, `award_notice`, `fishing_notice`, `save_indicator`, `money_box`, `lives_box` y `ui_notice`, con sus ajustes y comandos |
| 0.11.0 | Complementos (addons de tipo `plugin`, [interfaces](ui-addons.md)): documentos sobre cualquier interfaz. Opción `ui_plugins` y ajuste `ui_plugins.count` |
| 0.10.0 | Addons de interfaz ([interfaces](ui-addons.md)): `ui_addon`, `ui_addons`, `ui_addon.name.<id>`, `ui_addon.safe`, `ui_addon.problem` y `ui_addon_reload`; el aviso `ui_notice`. El `ui.send` de un addon solo deja pasar los comandos y opciones del contrato |
| 0.9.0 | La API propia del motor (`ui`, `hooks`, `t`, `document_name`, los manejadores `on_*` y los métodos de elementos y eventos) entra en el contrato como funciones. Se generan definiciones para el servidor de Lua en `packages/content/schemas/ui_api/ui_api.d.lua` |
| 0.8.0 | Pantallas: el juego pide una pantalla y la interfaz activa decide qué documento la enseña. La interfaz por defecto se describe en `ui/addon.yaml` del paquete del juego |
| 0.7.0 | Llegan los estados (`ui.report`): los menús cuentan al juego qué retrato en 3D dibujar (`pause_menu.portrait`, `pause_menu.medal`, `partner_menu.portrait`) en vez de que el juego lea sus clases |
| 0.6.0 | Llegan los espacios `clock`, `field`, `partner`, `bag`, `player` y `options` con sus consultas, acciones y eventos, y `hooks.on`/`hooks.off`. El HUD y las opciones de los menús ya leen por ellos |
| 0.5.0 | El HUD lee del juego sus reglas: `hud.clock.night`, `hud.clock.phase` y `hud.meter.<n>.mood`. Su script se parte en `presenter.lua` (qué enseña) y `view.lua` (cómo lo dibuja) |
| 0.4.0 | Llega la pantalla `skin_picker`, la caja del primer arranque que pregunta el aspecto: `ui_skin`, `ui_skin_preview` y `skin_picker_done` |
| 0.3.0 | Llegan los argumentos de `ui.show` y `on_show(document, args)`. Se va `pause_menu.start_entry`: el menú del compañero le pasa `entry` al menú de pausa al volver |
| 0.2.0 | Llega `ui.layout`. Se van `pause_menu.evolutions` y `open_evolutions`, la pestaña de evoluciones del menú del compañero que ya no usa ningún aspecto, y la opción `ui_skin` del menú del compañero, que ahora pregunta por su maquetación |
| 0.1.0 | La lista de lo que usan hoy el HUD, el menú de pausa y el menú del compañero |

La lista sale de `packages/content/packs/ui/contract.yaml` y sus archivos por pantalla, de los que `packages/tooling/codegen/ui_contract.py` genera la tabla del juego, sus ids de comando y `ui/api/commands.lua`. Un test la compara con esta página, con
`packages/content/schemas/ui_api/ui_api.json` (la misma lista para herramientas y editores) y con lo que leen y mandan los
scripts de cada pantalla; `DWE_WRITE_API_DOC=1` al correr los tests del juego reescribe las dos. De momento cubre el
HUD, el menú de pausa, el menú del compañero, la caja del aspecto del arranque, los avisos, el combate (con lo
que enseña un combate de copa), el versus en línea, las salas en línea, la etiqueta y los avisos de la partida cooperativa y las cajas de la historia (el cuadro de texto, el diálogo de
guardar y la caja del nombre); el resto de pantallas llega después.

## Referencia

<!-- ui-api:generated -->
Versión de la API de la interfaz: **0.68.0**.

### `ui`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `ui.setting(name: string): any` | función | número o texto | El valor de un ajuste que el juego publica; nil si no lo publica. |
| `ui.send(name: string, value: any?)` | función | — | Manda un comando al juego, que lo atiende una vez. |
| `ui.report(name: string, value: any?)` | función | — | Cuenta un estado al juego, que lee el último valor cuando lo necesita. |
| `ui.show(screen: string, modal: boolean?, args: table?)` | función | — | Enseña una pantalla; modal toma la navegación. args llega a su on_show. |
| `ui.hide(screen: string)` | función | — | Esconde una pantalla. |
| `ui.is_visible(screen: string): boolean` | función | sí/no | Si una pantalla se ve. |
| `ui.layout(option: string): string?` | función | texto | El valor que el aspecto da a una opción de disposición en esta pantalla; nil sin él. |
| `ui.prompt(action: string): string` | función | texto | El nombre del control que hace una acción en el dispositivo en uso. |
| `ui.device(): string` | función | texto | El dispositivo en uso: keyboard_mouse o gamepad. |
| `ui.gamepad_family(): string` | función | texto | La familia del mando en uso. |
| `ui.frames(): number` | función | número | Los fotogramas dibujados hasta ahora: tras uno lento, `on_tick` corre muchas veces antes del siguiente. |
| `ui.languages(): string[]` | función | tabla | Los idiomas que el jugador puede elegir. |
| `ui.upper(text: string): string` | función | texto | El texto en mayúsculas, también las letras con tilde, griegas y cirílicas (`string.upper` solo conoce ASCII). |
| `ui.lower(text: string): string` | función | texto | El texto en minúsculas, en los mismos alfabetos. |
| `ui.skins(): string[]` | función | tabla | Los aspectos que el jugador puede elegir. |
| `ui.skin_name_key(id: string): string` | función | texto | La clave de texto del nombre de un aspecto; vacía si no existe. |
| `ui.cue(name: string): boolean` | función | sí/no | Suena box_open, box_close o confirm; false con otro nombre. |
| `t(key: string, args: table?): string` | función | texto | El texto de una clave en el idioma del jugador, con sus huecos rellenos. |
| `document_name` | función | texto | El nombre con el que la interfaz cargó el documento. |

### `hooks`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `hooks.on(event: string, handler: fun(event: table, document: Element))` | función | — | Llama a handler cada vez que llega el evento; hasta 64 por documento. |
| `hooks.off(event: string, handler: function)` | función | — | Deja de llamar a handler con ese evento. |

### `document`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `on_show(document: Element, args: table)` | función | — | Lo llama la interfaz al enseñar el documento. |
| `on_hide(document: Element)` | función | — | Lo llama la interfaz al esconder el documento. |
| `on_setting(document: Element, name: string)` | función | — | Lo llama la interfaz cuando cambia un ajuste, con el documento a la vista. |
| `on_action(document: Element, action: string): boolean?` | función | sí/no | Una acción de navegación (confirm, cancel, menu...); true si el documento la atiende. |
| `on_tick(document: Element, seconds: number)` | función | — | Cada frame con el documento a la vista. |
| `on_device(document: Element)` | función | — | Cambió el dispositivo en uso. |
| `on_language(document: Element)` | función | — | Cambió el idioma. |

### `Element`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `Element:valid(): boolean` | función | sí/no | Si el elemento existe. |
| `Element.id` | función | texto | Su id (campo de solo lectura). |
| `Element:get(id: string): Element` | función | tabla | El elemento con ese id dentro de este. |
| `Element:set_text(text: string)` | función | — | Pone su texto. |
| `Element:set_prompt(action: string, icon: boolean?)` | función | — | Lo convierte en el dibujo del control que hace la acción; `key:<name>` (`key:enter`, `key:backspace`) es esa misma tecla, solo en el teclado. |
| `Element:set_prompt_text(text: string, original: boolean?)` | función | — | Pone un texto con sus marcas {prompt:action} dibujadas como controles. |
| `Element:text(): string` | función | texto | Su contenido. |
| `Element:set_class(name: string, on: boolean)` | función | — | Pone o quita una clase. |
| `Element:has_class(name: string): boolean` | función | sí/no | Si tiene una clase. |
| `Element:attribute(name: string): string?` | función | texto | El valor de un atributo; nil sin él. |
| `Element:set_attribute(name: string, value: string)` | función | — | Pone un atributo; no uno de evento (on...). |
| `Element:set_property(name: string, value: string)` | función | — | Pone una propiedad de estilo. |
| `Element:remove_property(name: string)` | función | — | Quita una propiedad que puso set_property. |
| `Element:rect(): number, number, number, number` | función | número | Su caja en dp desde la esquina de la ventana: izquierda, arriba, ancho y alto. |
| `Element:pixel_ratio(): number` | función | número | Los píxeles de la ventana en un dp, para poner una caja en píxeles enteros. |
| `Element:text_width(text: string): number` | función | número | Lo que mediría un texto en su fuente, en tamaños de letra (em). |
| `Element:focus()` | función | — | Le da el foco. |
| `Element:has_focus(): boolean` | función | sí/no | Si tiene el foco. |
| `Element:click()` | función | — | Lo pulsa. |
| `Element:scroll_to_top()` | función | — | Vuelve una lista arriba. |

### `Event`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `Event.type` | función | texto | El tipo del evento (campo de solo lectura). |
| `Event.wheel` | función | número | Cuánto giró la rueda, positivo hacia abajo (campo de solo lectura). |
| `Event:stop()` | función | — | No deja que el evento siga subiendo. |

### `hud`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `hud.revision` | ajuste | número | Sube cada vez que cambia el estado del campo de abajo. |
| `hud.shown` | ajuste | sí/no | Si se ven los paneles de estado del campo. |
| `hud.clock.year` | ajuste | número | El año del reloj del juego. |
| `hud.clock.day` | ajuste | número | El día del año del reloj del juego. |
| `hud.clock.hour` | ajuste | número | La hora del reloj del juego, de 0 a 23. |
| `hud.clock.minute` | ajuste | número | El minuto del reloj del juego. |
| `hud.clock.night` | ajuste | sí/no | Si es de noche: antes de las 6:00 y desde las 17:00, cuando el reloj del original enseña la luna. |
| `hud.clock.phase` | ajuste | texto | La parte del día: morning, day, late o night (la regla del juego, no la de la interfaz). |
| `hud.meter.<n>.label` | ajuste | texto | La clave de texto de un medidor del compañero (felicidad, disciplina). |
| `hud.meter.<n>.value` | ajuste | número | El valor de un medidor del compañero. |
| `hud.meter.<n>.min` | ajuste | número | El valor más bajo de un medidor del compañero. |
| `hud.meter.<n>.max` | ajuste | número | El valor más alto de un medidor del compañero. |
| `hud.meter.<n>.mood` | ajuste | texto | low por debajo de la mitad de su rango, donde el original cambia el icono de la barra; si no, high. |
| `hud.meter.<n>.two_tone` | ajuste | sí/no | Si el medidor se llena hacia los dos lados desde su centro. |
| `hud.pool.<n>.label` | ajuste | texto | La clave de texto de los PV o los PM. |
| `hud.pool.<n>.value` | ajuste | número | Los PV o los PM del compañero ahora. |
| `hud.pool.<n>.max` | ajuste | número | Los PV o los PM máximos del compañero. |
| `hud.need.<n>.label` | ajuste | texto | La clave de texto de una necesidad (hambre, sueño, baño...). |
| `hud.need.<n>.active` | ajuste | sí/no | Si el compañero tiene esa necesidad ahora. |
| `hud.need.<n>.urgency` | ajuste | número | Su puesto entre las necesidades activas; 1 es la más urgente. |
| `hud.gauge.<n>.label` | ajuste | texto | La clave de texto de la necesidad de un medidor (hambre, baño, cansancio). |
| `hud.gauge.<n>.need` | ajuste | número | El puesto en la lista hud.need de la necesidad del medidor. |
| `hud.gauge.<n>.value` | ajuste | número | Cuánto se ha acumulado la necesidad: 0 recién atendida, max cuando toca. |
| `hud.gauge.<n>.max` | ajuste | número | El valor en el que la necesidad toca. |
| `hud.gauge.<n>.fill` | ajuste | número | La barra del medidor en porcentaje entero, de 0 a 100. |
| `hud.danger.revision` | ajuste | número | Sube cada vez que cambia una de las marcas de peligro de abajo. |
| `hud.danger.<n>.visible` | ajuste | sí/no | Si el monstruo salvaje de ese hueco del mapa lleva la marca de peligro. |
| `hud.danger.<n>.x` | ajuste | número | Dónde cuelga la marca, en porcentaje del ancho de la ventana. |
| `hud.danger.<n>.y` | ajuste | número | Dónde cuelga la marca, en porcentaje del alto de la ventana. |
| `hud.partner.area` | ajuste | número | 1 si al compañero le gusta la zona, 2 si no le gusta, 0 si ninguna de las dos. |
| `hud.partner.revision` | ajuste | número | Sube cada vez que cambia la posición del compañero de abajo. |
| `hud.partner.x` | ajuste | número | La posición del compañero en la ventana, en porcentaje de su ancho. |
| `hud.partner.y` | ajuste | número | La posición del compañero en la ventana, en porcentaje de su alto. |
| `hud.partner.visible` | ajuste | sí/no | Si el compañero está en la ventana. |
| `hud.partner.evolving` | ajuste | sí/no | Si el compañero está evolucionando. |
| `hud.minimap_allowed` | ajuste | sí/no | Falso mientras el minimapa no va en pantalla (combates, escenas). |
| `hud.minimap_covered` | ajuste | sí/no | Verdadero mientras una ventana tapa el minimapa. |
| `battle.active` | ajuste | sí/no | Si hay un combate en curso. |
| `screen_fade` | ajuste | número | Cuánto oscurece el fundido de pantalla, de 0 a 1. |
| `map_title_key` | ajuste | texto | La clave de texto del título del mapa que se muestra al llegar; vacía si no hay. |
| `shop_job.shown` | ajuste | sí/no | Si se ve la barra del trabajo en la tienda. |
| `shop_job.tally` | ajuste | número | La cuenta del trabajo en la tienda hasta ahora. |
| `shop_job.goal` | ajuste | número | La cuenta a partir de la cual el tendero se une. |
| `shop_job.better_pay` | ajuste | número | La cuenta a partir de la cual la paga es mejor. |
| `shop_job.customers` | ajuste | número | Los clientes atendidos. |
| `shop_job.customer` | ajuste | número | El cliente que se está atendiendo. |
| `shop_job.top` | ajuste | número | El final de la barra: la puntuación perfecta de la fila en el trabajo mejorado, la de unirse en el original. |
| `shop_job.bonus` | ajuste | número | La cuenta a partir de la cual el trabajo mejorado da el premio; 0 si la barra no lo alcanza. |
| `shop_job.bonus_icon` | ajuste | texto | La imagen del icono del premio; vacía si no hay. |
| `shop_job.bonus_icon_rect` | ajuste | texto | La parte de esa imagen. |
| `shop_job.tier` | ajuste | texto | La paga alcanzada: lowest, better, joins o bonus. |
| `shop_job.improved` | ajuste | sí/no | Si se juega el trabajo mejorado. |
| `shop_job.revision` | ajuste | número | Sube cada vez que cambia algo del trabajo en la tienda. |
| `minimap` | opción | texto | El minimapa: on u off. |
| `minimap_size` | opción | texto | El tamaño del minimapa. |
| `digital_time` | opción | sí/no | La hora en cifras. |
| `need_bubble_stack` | opción | sí/no | Todas las necesidades activas sobre el compañero, no solo la primera. |
| `need_bubble_style` | opción | texto | Cómo dibuja sus necesidades el globo sobre el compañero: classic, tidy_pill, balloon_chips o thought_cloud. |
| `need_meters` | opción | sí/no | Los medidores de necesidades en el campo. |
| `danger_alert` | opción | sí/no | La marca sobre los monstruos salvajes que aplastarían al compañero. |
| `open_menu` | comando | — | Abre el menú de pausa (el botón de menú del HUD). |
| `shop_job_rules` | comando | — | Abre el panel de reglas del trabajo en la tienda (el botón ? de su barra). |
| `minimap_visible` | opción | sí/no | El interruptor antiguo que reemplaza minimap: true lo enciende, false lo apaga. |

### `pause_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `pause_menu.at_title` | ajuste | sí/no | El menú se abre sobre la portada: solo las opciones. |
| `pause_menu.start_page` | ajuste | texto | options cuando Esc o Select abrieron el menú en su página de opciones. |
| `pause_menu.preview_player` | ajuste | sí/no | Abre directamente la página del jugador (vistas previas). |
| `pause_menu.sleep_enabled` | ajuste | sí/no | Si el compañero puede irse a dormir ahora. |
| `pause_menu.praise_enabled` | ajuste | sí/no | Falso mientras el compañero no admite que lo feliciten ni lo regañen (una especie sin cuidados); sin valor cuenta como verdadero. |
| `pause_menu.fishing` | ajuste | número | 0 sin caña, 1 con caña pero sin agua, 2 el jugador puede pescar. |
| `hud.clock.year` | ajuste | número | El año del reloj del juego, para la cabecera de la fecha. |
| `hud.clock.day` | ajuste | número | El día del reloj del juego, para la cabecera de la fecha. |
| `field.player_x` | ajuste | número | La posición del jugador en la ventana en porcentaje, desde donde crece la caja del menú. |
| `field.player_y` | ajuste | número | La posición del jugador en la ventana en porcentaje, desde donde crece la caja del menú. |
| `season` | ajuste | texto | La estación actual, cuando las estaciones están activas. |
| `player.name` | ajuste | texto | El nombre del jugador. |
| `player.level` | ajuste | número | El nivel del jugador. |
| `player.bits` | ajuste | número | El dinero del jugador. |
| `player.seconds` | ajuste | número | El tiempo jugado, en segundos. |
| `player.raised` | ajuste | número | Los compañeros criados. |
| `player.medals` | ajuste | número | Las medallas conseguidas. |
| `player.medals.held` | ajuste | texto | Cada medalla, 1 si se tiene o 0, como lista de números. |
| `player.medal.<n>.name` | ajuste | texto | La clave de texto de una medalla. |
| `player.medal.<n>.line.<n>` | ajuste | texto | Una línea de la descripción de una medalla, como clave de texto. |
| `player.items.held` | ajuste | texto | Los objetos clave que se tienen, como lista de números. |
| `player.tool.count` | ajuste | número | Cuántas casillas de herramientas muestra la página del jugador (con más de cuatro hay páginas). |
| `player.tool.<n>.<id>` | ajuste | número o texto | Una casilla de herramienta: id, owned, sprite (un sprite de la skin), icon, icon_rect, gauge ("3/5" o vacío), gauge_full. |
| `player.cards.copies` | ajuste | texto | Las copias de cada carta, como lista de números. |
| `player.card.<n>.palette` | ajuste | número | La paleta con la que se dibuja la imagen de una carta. |
| `player.chart.count` | ajuste | número | Las casillas de la tabla de evoluciones. |
| `player.chart.<n>.id` | ajuste | texto | La especie de una casilla de la tabla. |
| `player.chart.<n>.name` | ajuste | texto | El nombre de una casilla de la tabla. |
| `player.chart.<n>.level` | ajuste | número | El nivel de una casilla de la tabla. |
| `player.chart.<n>.source` | ajuste | texto | La imagen de una casilla de la tabla. |
| `player.chart.<n>.<id>` | ajuste | número | La posición de una casilla de la tabla, y el rectángulo y la paleta de su imagen (index, x, y, u, v, palette). |
| `player.chart.<n>.from.<n>` | ajuste | número | Una casilla de la que evoluciona una casilla de la tabla; -1 si ninguna. |
| `player.chart.<n>.to.<n>` | ajuste | número | Una casilla a la que evoluciona una casilla de la tabla; -1 si ninguna. |
| `player.chart.detail.<id>.<n>.<n>` | ajuste | número | Las tablas de la vista de detalle (líneas, colores, sprites, márgenes). |
| `player.chart.detail.layout_ready` | ajuste | sí/no | Las tablas de la vista de detalle están publicadas. |
| `player.chart.detail.paths_ready` | ajuste | sí/no | Las listas from y to de las casillas están publicadas. |
| `player.chart.raised` | ajuste | texto | Las casillas criadas hasta ahora, como lista de números. |
| `player.chart.mega` | ajuste | texto | Las especies del paso Mega, separadas por comas. |
| `player.chart.partner` | ajuste | número | El número de especie del compañero, -1 si no hay. |
| `player.chart.partner_name` | ajuste | texto | El nombre de la especie del compañero. |
| `player.chart.preview` | ajuste | sí/no | Abre la página del jugador en la tabla (vistas previas). |
| `player.city.species` | ajuste | texto | Los habitantes de la ciudad, como lista. |
| `player.city.levels` | ajuste | texto | Los niveles de los habitantes, como lista. |
| `player.city.points` | ajuste | texto | Los puntos de prosperidad que aporta cada habitante, como lista. |
| `player.city.recruited` | ajuste | texto | Qué habitantes se han reclutado, como lista. |
| `player.city.ids` | ajuste | texto | Los ids de especie de los habitantes, como lista; vacío donde las reglas dan un número. |
| `player.city.residents` | ajuste | número | Los habitantes reclutados. |
| `player.city.total` | ajuste | número | Los habitantes que hay. |
| `player.city.prosperity` | ajuste | número | La prosperidad de la ciudad. |
| `evoreq.version` | ajuste | número | Sube cada vez que cambian los requisitos de evolución de abajo. |
| `evoreq.ready` | ajuste | sí/no | Los requisitos de evolución están publicados. |
| `evoreq.random` | ajuste | sí/no | La evolución natural sortea entre todos los destinos que cumplen. |
| `evoreq.hours` | ajuste | texto | Las horas de cada paso de evolución. |
| `evoreq.partner` | ajuste | texto | Cómo va el compañero respecto a sus evoluciones. |
| `evoreq.partner.<id>` | ajuste | texto | Cómo cumple el compañero los requisitos de una evolución. |
| `evoreq.req.<id>` | ajuste | texto | Los requisitos de evolución de una especie, como rangos. |
| `open_partner_menu` | comando | texto | Abre el menú del compañero en una página: items o status; shortcut:items o shortcut:status vuelve al campo al cancelar. |
| `pause_menu.portrait` | estado | sí/no | Si el juego dibuja en 3D al jugador sobre su página (una mejora). |
| `pause_menu.medal` | estado | número | La medalla que el juego dibuja en 3D sobre la página de medallas, de 0 a 14; -1 ninguna. |
| `praise` | comando | — | Felicita al compañero. |
| `scold` | comando | — | Regaña al compañero. |
| `sleep` | comando | — | Cierra el menú y manda al compañero a dormir. |
| `fish` | comando | — | Cierra el menú y saca la caña. |
| `quick_save` | comando | — | Guarda la partida. |
| `to_title` | comando | — | Vuelve a la portada. |
| `quit` | comando | — | Sale del juego. |
| `title_options_back` | comando | — | Cierra las opciones abiertas sobre la portada. |
| `language` | opción | texto | El idioma. |
| `fullscreen` | opción | sí/no | Pantalla completa o ventana. |
| `vsync` | opción | sí/no | Sincronización vertical. |
| `ui_scale` | opción | número | La escala de la interfaz; 1 es la normal. |
| `ui_skin` | opción | texto | El aspecto de la interfaz. |
| `ui_addon` | opción | texto | La interfaz entera: default (la del juego) o el id de una de ui/addons; se aplica al cerrar el menú. |
| `ui_addons` | ajuste | texto | Las interfaces que se ofrecen, ids separados por espacios, default la primera. |
| `ui_addon.name.<id>` | ajuste | texto | El nombre de una interfaz, de su addon.yaml. |
| `ui_addon.safe` | ajuste | sí/no | Modo seguro (--safe-ui o Mayús al arrancar): solo la interfaz del juego. |
| `ui_plugins` | opción | sí/no | Los complementos de ui/addons (addons de tipo plugin), todos encendidos o apagados. |
| `ui_plugins.count` | ajuste | número | Cuántos complementos se ofrecen. |
| `ui_addon_reload` | comando | — | Vuelve a leer de sus archivos la interfaz puesta y los complementos. |
| `text_font` | opción | texto | La fuente del texto con aspecto original: modern, original (la proporcional) o classic (la del juego original). |
| `walk_control` | opción | texto | Caminar con el teclado o con el ratón: keys o mouse. |
| `autosave` | opción | sí/no | Guardado automático. |
| `world_map` | opción | sí/no | El mapa de la isla. |
| `minimap` | opción | texto | El minimapa: on u off. |
| `minimap_size` | opción | texto | El tamaño del minimapa. |
| `minimap_items` | opción | sí/no | Objetos en el minimapa. |
| `minimap_enemies` | opción | sí/no | Enemigos en el minimapa. |
| `bulk_trades` | opción | sí/no | Intercambios por lotes. |
| `long_names` | opción | sí/no | Nombres largos. |
| `optional_partner_name` | opción | sí/no | El compañero puede quedarse con el nombre de su especie. |
| `evolution_requirements` | opción | sí/no | Los requisitos de evolución en la tabla. |
| `canonical_stages` | opción | sí/no | Nombres canónicos de las etapas. |
| `status_extras` | opción | sí/no | Los extras de la página del compañero. |
| `rare_items` | opción | sí/no | Objetos raros. |
| `battle_speed` | opción | texto | Velocidad de combate: normal, key o fast. |
| `enemy_hp_bars` | opción | sí/no | Barras de PV de los enemigos. |
| `gym_sessions` | opción | número | Sesiones de gimnasio seguidas. |
| `quick_battle_start` | opción | sí/no | Inicio rápido de combate. |
| `difficulty` | opción | texto | Dificultad: normal, easy o hard. |
| `shop_job_mode` | opción | texto | Trabajo en la tienda del cañón: improved (mejorado) u original. |
| `battle_system` | opción | texto | El sistema de combate del juego, clásico o folder; el próximo combate lo juega. Fijo salvo que el modo del juego ofrezca los dos. |
| `battle_start_stance` | opción | texto | La postura con la que el compañero empieza una batalla Folder: aggressive (agresiva), hold (mantener), distance (distancia) o guard (protegerse). |
| `coop_difficulty` | opción | texto | Cómo escalan los enemigos en los combates cooperativos: off (desactivada), standard (estándar) o hard (difícil). |
| `coop_open_to_join` | opción | sí/no | Si una partida cooperativa que aloja este jugador admite jugadores nuevos una vez en marcha. |
| `coop_roam` | opción | texto | Adónde pueden ir los jugadores de una sala cooperativa que aloja este jugador: juntos o libres. |
| `roaming_rare_chance` | opción | texto | Cada cuánto salen los raros errantes: original, percent_5, percent_10, percent_25 o percent_50. |
| `skip_evolution` | opción | sí/no | Saltar la escena de evolución. |
| `fast_tallies` | opción | sí/no | Los recuentos tras entrenar y combatir van más rápido. |
| `frame_tall_partner` | opción | sí/no | La cámara del campo encuadra a un compañero grande. |
| `hold_to_cancel_evolution` | opción | sí/no | Mantener cancelar detiene una evolución que decidieron las horas. |
| `evolution_timer_info` | opción | sí/no | Las horas que quedan para la comprobación de evolución y el aviso de vida corta. |
| `random_eligible_evolution` | opción | sí/no | Una evolución natural sortea entre todos los destinos que cumplen. |
| `choose_egg_after_lives_lost` | opción | sí/no | Elegir el huevo al perder las vidas. |
| `generous_talk` | opción | sí/no | Conversación generosa. |
| `extra_toilets` | opción | sí/no | Baños extra. |
| `poop_cleanup` | opción | sí/no | La bolsa y la pala, los cubos y la puntuación del cuidador. |
| `angemon_event_zone` | opción | sí/no | Zona del evento de Angemon. |
| `whamon_in_water` | opción | sí/no | Whamon en el agua. |
| `boosted_techniques` | opción | sí/no | Técnicas potenciadas. |
| `island_nature` | opción | sí/no | Sonido de la naturaleza en los mapas del original. |
| `wild_evolution` | opción | sí/no | Evolución salvaje: con un paquete que la permita, un enemigo salvaje más débil puede evolucionar a mitad de combate. |
| `auto_quality` | opción | sí/no | Calidad automática: el juego ajusta los gráficos al tiempo de cada fotograma. |
| `graphics_preset` | opción | texto | Preajuste gráfico: rendimiento, equilibrado o calidad (el aspecto por defecto); personalizado cuando las opciones no coinciden con ninguno. |
| `graphics.mode` | ajuste | texto | Cómo dibuja el juego: tarjeta, compatible (la vía de Vulkan 1.2) o procesador. |
| `graphics.gpu` | ajuste | texto | El nombre del dispositivo gráfico. |
| `graphics.auto_reason` | ajuste | texto | Por qué la calidad automática eligió el aspecto: software, integrada, compatible o lenta; vacío cuando no elige. |
| `render_scale` | opción | texto | Escala de renderizado: 100, 75 o 50 (por ciento). |
| `frame_limit` | opción | texto | Límite de fotogramas: off, 60 o 30. |
| `smooth_motion` | opción | sí/no | Movimiento suave. |
| `hd_scenery` | opción | sí/no | Escenarios HD. |
| `living_maps` | opción | sí/no | Mapas con vida: lo que se mueve en los mapas dibujados por capas. |
| `camera_depth` | opción | sí/no | Profundidad al mover la cámara, en los mapas dibujados por capas. |
| `scenery_quality` | opción | texto | Calidad de los escenarios: upscaled o smooth. |
| `antialiasing` | opción | sí/no | Antialiasing. |
| `texture_filter` | opción | texto | Filtro de texturas: upscaled, smooth o nearest. |
| `model_characters` | opción | sí/no | Personajes como modelos. |
| `widescreen_pictures` | opción | sí/no | Imágenes panorámicas. |
| `enhanced_lighting` | opción | sí/no | Iluminación mejorada. |
| `vivid_colors` | opción | sí/no | Colores vivos. |
| `shadows` | opción | texto | Sombras: sun, round u off. |
| `chibi_style` | opción | texto | Estilo chibi: off o external. |
| `weather` | opción | sí/no | Clima. |
| `seasons` | opción | sí/no | Estaciones. |
| `music_volume` | opción | número | Volumen de la música. |
| `effects_volume` | opción | número | Volumen de los efectos. |
| `nature_volume` | opción | número | Volumen de la naturaleza. |
| `continuous_music` | opción | sí/no | Música continua. |
| `reverb` | opción | sí/no | Reverberación. |
| `translated_signs` | opción | sí/no | Carteles traducidos. |
| `digital_time` | opción | sí/no | La hora en cifras. |
| `save_notice` | opción | sí/no | El aviso de guardado. |
| `need_bubble_stack` | opción | sí/no | Todas las necesidades activas sobre el compañero. |
| `need_bubble_style` | opción | texto | El estilo del globo de necesidades. |
| `need_meters` | opción | sí/no | Los medidores de necesidades. |
| `danger_alert` | opción | sí/no | El aviso de peligro. |
| `damage_arrows` | opción | sí/no | Flechas de daño: arriba o abajo junto al número de un golpe según cómo le va a su especialidad. |
| `shop_job_bar` | opción | sí/no | La barra del trabajo en la tienda. |
| `name_spacing` | opción | sí/no | Espaciado de los nombres. |
| `shop_extras` | opción | sí/no | Extras de las tiendas. |
| `remember_chart_place` | opción | sí/no | La tabla se abre donde se dejó. |
| `animated_icons` | opción | sí/no | Los iconos de la tabla y de la Ciudad se mueven. |
| `favorite_food` | opción | sí/no | La comida favorita del compañero. |
| `entry` | argumento | texto | Al volver del menú del compañero: items o partner, la entrada que recibe el foco en la maquetación original. |

### `pause_box`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `options` | argumento | sí/no | Si las opciones se pueden abrir desde esta pausa: no en un combate, un guion o una escena. |

### `ui_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `ui_addon.problem` | ajuste | texto | Por qué no se pudo usar la interfaz elegida; vacío si se pudo. |

### `software_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `software_mode` | ajuste | sí/no | Si el juego dibuja sin tarjeta gráfica (modo software); el aviso sale una vez por partida. |
| `software_notice.kind` | ajuste | texto | software (sin tarjeta gráfica) o compatible (la tarjeta en el modo Vulkan 1.2); styles para el único aviso de los dos estilos (options.style). |
| `software_notice.reason` | ajuste | texto | Por qué, como código de razón de apps/docs/architecture/graphics-diagnosis.md; vacío si se desconoce. |
| `software_notice.<value>` | ajuste | texto | Los valores de la razón: gpu, adapter, dedicated, driver, minimum y api. |

### `field_item_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `field_item_notice.text` | ajuste | texto | La clave del texto del aviso de un objeto en el suelo o en un cofre. |
| `field_item_notice.item` | ajuste | texto | La clave del nombre del objeto; vacía para un cofre vacío. |
| `field_item_notice.answer` | ajuste | texto | Si el aviso acepta confirmar ahora: sound, quiet (sin sonido) o vacío (todavía no). |
| `field_item_notice.phase` | ajuste | texto | open mientras se ve; closing cuando el jugador ya contestó y el aviso se cierra. |
| `field.player_x` | ajuste | número | Dónde está el jugador en la pantalla, de 0 a 1 en horizontal (el cuadro crece desde ahí). |
| `field.player_y` | ajuste | número | Dónde está el jugador en la pantalla, de 0 a 1 en vertical. |
| `field_item_notice_ok` | comando | — | El jugador confirma el aviso. |
| `field_item_notice_closed` | comando | — | El cuadro terminó de cerrarse (tras closing). |

### `award_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `award_notice.lines` | ajuste | texto | La clave del texto del aviso de un premio o de un cambio del compañero. |
| `award_notice.color` | ajuste | número | El color del nombre, como número. |
| `award_notice.name` | ajuste | texto | El nombre que muestra el aviso. |
| `award_notice_ok` | comando | — | El jugador confirma el aviso. |

### `fishing_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `fishing_notice.text` | ajuste | texto | La clave del texto de lo pescado. |
| `fishing_notice.item` | ajuste | texto | La clave del nombre de lo pescado. |
| `fishing_notice.size` | ajuste | número | El tamaño de lo pescado. |
| `fishing_notice_ok` | comando | — | El jugador confirma el aviso. |

### `save_indicator`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `save_indicator.text` | ajuste | texto | Lo que dice el indicador de guardado (guardando, cargando...). |
| `save_indicator.opacity` | ajuste | número | Cuánto se ve el indicador, de 0 a 1. |
| `save_indicator.lift` | ajuste | número | Cuánto ha subido el indicador al aparecer, de 0 a 1. |
| `save_indicator.figure` | ajuste | sí/no | Si el indicador enseña la figura que gira. |

### `evolution_notice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `evolution_notice.cancel` | ajuste | sí/no | Si se ve el aviso para mantener cancelar y detener la evolución. |
| `evolution_notice.fill` | ajuste | número | Cuánto se ha llenado la pulsación de cancelar, de 0 a 1. |
| `evolution_notice.life` | ajuste | sí/no | Si se ve el aviso de una vez al día de que al compañero le queda poca vida. |

### `coop_hud`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `coop_hud.tag.visible` | ajuste | sí/no | Si el nombre del otro jugador cooperativo se ve sobre su cabeza (está en la ventana y el campo corre). |
| `coop_hud.tag.x` | ajuste | número | Dónde está el punto sobre la cabeza del otro jugador, en porcentaje del ancho de la ventana. |
| `coop_hud.tag.y` | ajuste | número | Dónde está el punto sobre la cabeza del otro jugador, en porcentaje del alto de la ventana. |
| `coop_hud.tag.name` | ajuste | texto | El nombre propio del otro jugador; vacío cuando lo nombra una clave de texto. |
| `coop_hud.tag.name_key` | ajuste | texto | La clave de texto que nombra al otro jugador sin nombre propio (el anfitrión, o un invitado por número). |
| `coop_hud.tag.number` | ajuste | número | El número que rellena {number} en la clave de texto del nombre. |
| `coop_hud.tag.revision` | ajuste | número | Sube cada vez que cambian los valores de la etiqueta: la etiqueta se vuelve a dibujar. |
| `coop_hud.tag.trade` | ajuste | sí/no | Si al otro jugador se le puede pedir un intercambio ahora (la pista de la tecla de intercambio bajo el nombre). |
| `coop_hud.tag.training` | ajuste | sí/no | Si el compañero del otro jugador entrena ahora en el gimnasio (una línea bajo el nombre). |
| `coop_hud.tag.<n>.visible` | ajuste | sí/no | En una sala de más de dos, si se ve la etiqueta sobre otro jugador (n 2 y 3; coop_hud.tag.revision también las redibuja). |
| `coop_hud.tag.<n>.x` | ajuste | número | Dónde está el ancla de esa etiqueta a lo ancho de la ventana, en porcentaje. |
| `coop_hud.tag.<n>.y` | ajuste | número | Dónde está el ancla de esa etiqueta a lo alto de la ventana, en porcentaje. |
| `coop_hud.tag.<n>.name` | ajuste | texto | El nombre propio de ese jugador, o vacío. |
| `coop_hud.tag.<n>.name_key` | ajuste | texto | La clave de texto que nombra a ese jugador cuando no tiene nombre propio. |
| `coop_hud.tag.<n>.number` | ajuste | número | El número que rellena {number} en la clave de texto de ese nombre. |
| `coop_hud.tag.<n>.trade` | ajuste | sí/no | Si a ese jugador se le puede pedir un intercambio ahora (la pista de la tecla de intercambio bajo el nombre). |
| `coop_hud.tag.<n>.training` | ajuste | sí/no | Si el compañero de ese jugador entrena ahora en el gimnasio. |
| `coop_hud.notice.shown` | ajuste | sí/no | Si se ve un aviso cooperativo (unos segundos cada uno). |
| `coop_hud.notice.text` | ajuste | texto | La clave de texto del aviso; {name} en ella es el jugador del que habla. |
| `coop_hud.notice.name` | ajuste | texto | El nombre propio del jugador del que habla el aviso; vacío cuando lo nombra una clave de texto. |
| `coop_hud.notice.name_key` | ajuste | texto | La clave de texto que nombra al jugador del que habla el aviso, si no tiene nombre. |
| `coop_hud.notice.number` | ajuste | número | El número que rellena {number} en esa clave de texto. |
| `coop_hud.notice.revision` | ajuste | número | Sube con cada aviso y cuando se va: el aviso se vuelve a dibujar. |
| `coop_hud.notice.zone_key` | ajuste | texto | La clave de texto de la zona que representa {zone} en el aviso, o vacía. |
| `coop_hud.away.<n>.visible` | ajuste | sí/no | En exploración libre, si se ve la fila n (1 a 3) de los jugadores que están en otros mapas. |
| `coop_hud.away.<n>.name` | ajuste | texto | El nombre propio de ese jugador, o vacío. |
| `coop_hud.away.<n>.name_key` | ajuste | texto | La clave de texto que nombra a ese jugador cuando no tiene nombre propio. |
| `coop_hud.away.<n>.number` | ajuste | número | El número que rellena {number} en la clave de texto de ese nombre. |
| `coop_hud.away.<n>.zone_key` | ajuste | texto | La clave de texto del nombre del mapa en el que está ese jugador. |
| `coop_hud.away.revision` | ajuste | número | Sube cada vez que cambia la lista de jugadores en otros mapas. |

### `coop_battle`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `coop_battle.shown` | ajuste | sí/no | Si el combate del anfitrión se ve en la pantalla de este invitado cooperativo. |
| `coop_battle.role` | ajuste | texto | La parte de este jugador en él: starter (su compañero lucha y recibe sus órdenes), ally (su compañero lucha junto al del que empezó y recibe sus órdenes) o helper (ayuda con objetos y ánimos). |
| `coop_battle.phase` | ajuste | texto | En qué punto está el combate: intro, fight, victory, end (el cuadro final) o closing. |
| `coop_battle.command` | ajuste | número | La orden que sigue ahora el compañero de este jugador (el que lucha, para un ayudante; el número de un comando). |
| `coop_battle.bag` | ajuste | sí/no | Si se puede lanzar un objeto ahora. |
| `coop_battle.fighter_count` | ajuste | número | Cuántos luchadores hay: primero el compañero, luego los enemigos y después los aliados. |
| `coop_battle.fighter.<n>.name_key` | ajuste | texto | La clave de texto del nombre de especie de un luchador. |
| `coop_battle.fighter.<n>.hp` | ajuste | número | Los PV de un luchador ahora. |
| `coop_battle.fighter.<n>.max_hp` | ajuste | número | Los PV máximos de un luchador. |
| `coop_battle.fighter.<n>.down` | ajuste | sí/no | Si un luchador está derrotado. |
| `coop_battle.fighter.<n>.mp` | ajuste | número | Los PM de un luchador ahora. |
| `coop_battle.fighter.<n>.max_mp` | ajuste | número | Los PM máximos de un luchador. |
| `coop_battle.fighter.<n>.side` | ajuste | texto | De qué bando es un luchador: partner (el compañero de un jugador) o enemy. |
| `coop_battle.fighter.<n>.mine` | ajuste | sí/no | Si un luchador es el compañero propio de este jugador. |
| `coop_battle.fighter.<n>.revive_seconds` | ajuste | número | La cuenta atrás de revivir de un compañero caído, en segundos; -1 si no la tiene. |
| `coop_battle.target` | ajuste | número | El luchador al que vuelan los objetos de este jugador (el número de un compañero, elegido con coop_battle_target); -1 para su propio compañero (el que lucha, para un ayudante). |
| `coop_battle.order_count` | ajuste | número | Cuántas órdenes puede dar ahora este jugador a su compañero (ninguna para el ayudante). |
| `coop_battle.order.<n>.command` | ajuste | número | El número de comando de una orden, que se manda con coop_battle_order. |
| `coop_battle.order.<n>.label_key` | ajuste | texto | La clave de texto del nombre de una orden. |
| `coop_battle.item_count` | ajuste | número | Cuántas clases de objetos de la bolsa de este jugador se pueden lanzar en un combate. |
| `coop_battle.item.<n>.id` | ajuste | texto | El id de un objeto, que se manda con coop_battle_item. |
| `coop_battle.item.<n>.name_key` | ajuste | texto | La clave de texto del nombre de un objeto. |
| `coop_battle.item.<n>.count` | ajuste | número | Cuántos de un objeto tiene este jugador. |
| `coop_battle.waiting` | ajuste | sí/no | Si el cuadro final está abierto y este jugador espera a que el que empezó lo cierre. |
| `coop_battle.outcome` | ajuste | texto | Cómo acabó el combate, para el cuadro final: victory, fled o defeat; vacío antes de que acabe. |
| `coop_battle.starter.name` | ajuste | texto | El nombre del jugador que empezó el combate; vacío si no tiene. |
| `coop_battle.starter.name_key` | ajuste | texto | Sin nombre, la clave de texto que nombra al que empezó (Host, Guest {number}). |
| `coop_battle.starter.number` | ajuste | número | El número del texto name_key del que empezó. |
| `coop_battle.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba: la pantalla se vuelve a dibujar. |
| `coop_battle_order` | comando | número | La orden de este jugador para su propio compañero (el número de un comando). |
| `coop_battle_cheer` | comando | — | Un ánimo: carga el remate como lo hacen los botones de carga del combate. |
| `coop_battle_item` | comando | texto | Lanza uno de un objeto (su id) de la bolsa de este jugador al compañero que nombra coop_battle.target, y si no a su propio compañero (el que lucha, para un ayudante). |
| `coop_battle_target` | comando | número | Elige el compañero al que vuelan los objetos de este jugador (el número de un luchador); repetirlo no elige ninguno. |
| `coop_battle_close` | comando | — | El que empezó cierra el cuadro final. |

### `coop_trade`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `coop_trade.shown` | ajuste | sí/no | Si se ve un intercambio de objetos con otro jugador cooperativo (una petición o el intercambio mismo). |
| `coop_trade.phase` | ajuste | texto | En qué punto está el intercambio: asking (este jugador espera la respuesta), invited (el otro jugador se lo pide a este), open (los dos eligen) o executing (los dos están listos: los objetos cambian de manos). |
| `coop_trade.other.name` | ajuste | texto | El nombre propio del otro jugador; vacío cuando lo nombra una clave de texto. |
| `coop_trade.other.name_key` | ajuste | texto | La clave de texto que nombra al otro jugador sin nombre propio. |
| `coop_trade.other.number` | ajuste | número | El número que rellena {number} en esa clave de texto. |
| `coop_trade.bag_count` | ajuste | número | Cuántas clases de objetos tiene la bolsa de este jugador. |
| `coop_trade.bag.<n>.id` | ajuste | texto | El id de un objeto de la bolsa, que se manda con coop_trade_add. |
| `coop_trade.bag.<n>.name_key` | ajuste | texto | La clave de texto del nombre de un objeto de la bolsa. |
| `coop_trade.bag.<n>.count` | ajuste | número | Cuántos de un objeto de la bolsa quedan fuera de la oferta. |
| `coop_trade.bag.<n>.offered` | ajuste | número | Cuántos de un objeto de la bolsa ofrece este jugador. |
| `coop_trade.bag.<n>.tradeable` | ajuste | sí/no | Si un objeto de la bolsa se puede dar (lo que se puede tirar). |
| `coop_trade.bag.<n>.item_color` | ajuste | número | El uso de un objeto de la bolsa: 0 campo, 1 combate, 2 ambos, 255 ninguno. |
| `coop_trade.bag.<n>.icon` | ajuste | texto | La imagen del icono de un objeto de la bolsa. |
| `coop_trade.bag.<n>.icon_rect` | ajuste | texto | La parte de esa imagen que ocupa el icono. |
| `coop_trade.own_count` | ajuste | número | Cuántas clases de objetos ofrece este jugador. |
| `coop_trade.own.<n>.id` | ajuste | texto | El id de un objeto ofrecido, que se manda con coop_trade_take. |
| `coop_trade.own.<n>.name_key` | ajuste | texto | La clave de texto del nombre de un objeto ofrecido. |
| `coop_trade.own.<n>.count` | ajuste | número | Cuántos de un objeto ofrece este jugador. |
| `coop_trade.own.<n>.item_color` | ajuste | número | El uso de un objeto ofrecido: 0 campo, 1 combate, 2 ambos, 255 ninguno. |
| `coop_trade.own.<n>.icon` | ajuste | texto | La imagen del icono de un objeto ofrecido. |
| `coop_trade.own.<n>.icon_rect` | ajuste | texto | La parte de esa imagen que ocupa el icono. |
| `coop_trade.their_count` | ajuste | número | Cuántas clases de objetos ofrece el otro jugador. |
| `coop_trade.their.<n>.id` | ajuste | texto | Un objeto que ofrece el otro jugador: su id. |
| `coop_trade.their.<n>.name_key` | ajuste | texto | La clave de texto del nombre de ese objeto. |
| `coop_trade.their.<n>.count` | ajuste | número | Cuántos de él ofrece el otro jugador. |
| `coop_trade.their.<n>.item_color` | ajuste | número | El uso de ese objeto: 0 campo, 1 combate, 2 ambos, 255 ninguno. |
| `coop_trade.their.<n>.icon` | ajuste | texto | La imagen del icono de ese objeto. |
| `coop_trade.their.<n>.icon_rect` | ajuste | texto | La parte de esa imagen que ocupa el icono. |
| `coop_trade.own_confirmed` | ajuste | sí/no | Si este jugador está listo para intercambiar lo que hay sobre la mesa. |
| `coop_trade.their_confirmed` | ajuste | sí/no | Si el otro jugador está listo; cualquier cambio de una oferta hace que los dos se echen atrás. |
| `coop_trade.can_confirm` | ajuste | sí/no | Si este jugador puede decir ya que está listo (hay algo sobre la mesa y su último cambio llegó al anfitrión). |
| `coop_trade.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba: la pantalla se vuelve a dibujar. |
| `coop_trade_answer` | comando | sí/no | La respuesta a una petición de intercambio: true la acepta. |
| `coop_trade_add` | comando | texto | Pone un objeto más de la bolsa (su id) sobre la mesa. |
| `coop_trade_take` | comando | texto | Retira uno de un objeto ofrecido (su id). |
| `coop_trade_confirm` | comando | sí/no | Dice que está listo (true) o se echa atrás (false). |
| `coop_trade_cancel` | comando | — | Cancela el intercambio (o la petición de este jugador). |

### `coop_duel`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `coop_duel.shown` | ajuste | sí/no | Si se ve la caja de un duelo amistoso o el cartel del duelo. |
| `coop_duel.phase` | ajuste | texto | Qué se ve: menu (el menú junto a otro jugador), asking (este jugador espera la respuesta), invited (otro jugador reta a este) o watching (el anfitrión mira un duelo entre dos invitados). |
| `coop_duel.other.name` | ajuste | texto | El nombre propio del otro jugador; vacío cuando lo nombra una clave de texto. |
| `coop_duel.other.name_key` | ajuste | texto | La clave de texto que nombra al otro jugador sin nombre propio. |
| `coop_duel.other.number` | ajuste | número | El número que rellena {number} en esa clave de texto. |
| `coop_duel.seconds` | ajuste | número | Los segundos que quedan para responder a un reto antes de que se rechace solo. |
| `coop_duel.first.name` | ajuste | texto | Mientras se mira: el nombre propio del primer duelista; vacío cuando lo nombra una clave de texto. |
| `coop_duel.first.name_key` | ajuste | texto | La clave de texto que nombra al primer duelista sin nombre propio. |
| `coop_duel.first.number` | ajuste | número | El número que rellena {number} en esa clave de texto. |
| `coop_duel.second.name` | ajuste | texto | Mientras se mira: el nombre propio del segundo duelista; vacío cuando lo nombra una clave de texto. |
| `coop_duel.second.name_key` | ajuste | texto | La clave de texto que nombra al segundo duelista sin nombre propio. |
| `coop_duel.second.number` | ajuste | número | El número que rellena {number} en esa clave de texto. |
| `coop_duel.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba: la caja se vuelve a dibujar. |
| `coop_duel_challenge` | comando | — | Reta a un duelo al jugador del menú. |
| `coop_duel_answer` | comando | sí/no | La respuesta a un reto: true lo acepta. |
| `coop_duel_cancel` | comando | — | Cierra el menú o cancela el reto de este jugador. |

### `money_box`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `money_box.money` | ajuste | número | El dinero del jugador. |
| `money_box.bits_key` | ajuste | texto | La clave del nombre de la moneda. |
| `money_box.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba: el cuadro se vuelve a dibujar. |

### `bird_transport`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `bird.phase` | ajuste | texto | En qué punto está la charla con el transportista: greeting, list, confirm, choice o farewell. |
| `bird.speaker` | ajuste | texto | La clave de texto del nombre del transportista; vacía en el sí o no. |
| `bird.player` | ajuste | texto | El nombre del jugador, en el sí o no. |
| `bird.line_key` | ajuste | texto | La clave de texto de lo que dice el transportista, o de las líneas del sí o no. |
| `bird.bits_key` | ajuste | texto | La clave de texto del nombre de la moneda. |
| `bird.money` | ajuste | número | El dinero del jugador. |
| `bird.choice` | ajuste | número | La respuesta del sí o no: 0 sí, 1 no. |
| `bird.cursor` | ajuste | número | La fila de destino en la que está el cursor. |
| `bird.total` | ajuste | número | Cuántos destinos tiene la lista. |
| `bird.row.<n>.name` | ajuste | texto | La clave de texto del nombre de un destino. |
| `bird.row.<n>.cost` | ajuste | número | Lo que cuesta el viaje hasta allí. |
| `bird.row.<n>.affordable` | ajuste | sí/no | Si el jugador puede pagarlo y la historia le deja ir (en blanco, no en rojo). |
| `bird.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba: la pantalla se vuelve a dibujar. |
| `bird_action` | comando | texto | Un movimiento en el transporte: up, down, confirm o cancel. |

### `lives_box`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `lives_box.outline` | ajuste | sí/no | Si el cuadro de vidas está abriéndose o cerrándose (solo el borde). |
| `lives_box.grow` | ajuste | número | Cuánto ha crecido el borde, de 0 a 1. |
| `lives_box.anchor_x` | ajuste | número | Desde dónde crece, de 0 a 1 en horizontal (el compañero). |
| `lives_box.anchor_y` | ajuste | número | Desde dónde crece, de 0 a 1 en vertical. |
| `lives_box.lives` | ajuste | número | Las vidas que le quedan al compañero. |
| `lives_box.slots` | ajuste | número | Cuántas vidas caben en el cuadro. |
| `lives_box.lost_full` | ajuste | sí/no | Si la vida que se pierde aún se dibuja llena (parpadea al perderse). |
| `lives_box.revision` | ajuste | número | Sube cada vez que cambian los valores de arriba. |
| `screen_fade` | ajuste | número | Cuánto oscurece el fundido de pantalla, de 0 a 1. |

### `partner_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `partner_menu.start_page` | ajuste | texto | La página con la que se abre el menú: items o status. |
| `partner_menu.context` | ajuste | texto | battle para la bolsa del jugador en combate; shortcut si se abrió desde un atajo (Cancelar vuelve al campo); vacío en el campo. |
| `partner_menu.extra_presses` | ajuste | número | Las pulsaciones del botón extra mientras el menú está abierto. |
| `partner.revision` | ajuste | número | Sube cada vez que cambian los ajustes del compañero de abajo. |
| `partner.name` | ajuste | texto | La clave del nombre de la especie. |
| `partner.nickname` | ajuste | texto | El nombre del compañero. |
| `partner.age` | ajuste | número | Su edad en días. |
| `partner.weight` | ajuste | número | Su peso. |
| `partner.lives` | ajuste | número | Las vidas que le quedan. |
| `partner.hp` | ajuste | número | Sus PV ahora. |
| `partner.max_hp` | ajuste | número | Sus PV máximos. |
| `partner.mp` | ajuste | número | Sus PM ahora. |
| `partner.max_mp` | ajuste | número | Sus PM máximos. |
| `partner.pool.<n>.<id>` | ajuste | número o texto | La barra de PV o PM: label, value, min, max. |
| `partner.stat.<n>.<id>` | ajuste | número o texto | La barra de una estadística: label, value, min, max. |
| `partner.meter.<n>.<id>` | ajuste | número o texto | La barra de un medidor: label, value, min, max, two_tone. |
| `partner.condition.count` | ajuste | número | Las condiciones de la lista. |
| `partner.condition.<n>.key` | ajuste | texto | La clave de texto de una condición. |
| `partner.tiredness.<id>` | ajuste | número o texto | La barra de cansancio (extras del estado): label, value, min, max. |
| `partner.care_mistakes` | ajuste | número | Errores de cuidado (extras del estado). |
| `partner.battles` | ajuste | número | Combates librados (extras del estado). |
| `partner.lifetime_hours` | ajuste | número | Horas vividas. |
| `partner.evolution.hours` | ajuste | número | Horas desde que cambió de nivel por última vez. |
| `partner.evolution.check_hours` | ajuste | número | Horas a partir de las cuales su nivel comprueba una evolución; -1 si nunca. |
| `partner.evolution.hours_left` | ajuste | número | Horas que faltan para que su nivel compruebe una evolución, 0 si ya toca; -1 si nunca. |
| `partner.life_short` | ajuste | sí/no | Su vida restante es de menos de un día o menor que la espera de la evolución. |
| `partner.awake.<id>` | ajuste | número | Su hora y minuto de despertar y de sueño (extras del estado). |
| `partner.favorite_food` | ajuste | texto | La clave del nombre de su comida favorita. |
| `partner.profile.type` | ajuste | número | Su tipo. |
| `partner.profile.active` | ajuste | número | Su patrón de actividad. |
| `partner.profile.special.<n>` | ajuste | número | Un tipo especial; -1 si ninguno. |
| `partner.technique.<n>.<id>` | ajuste | número o texto | Una técnica equipada: empty, name, power, mp, range, effect, boosted. |
| `partner.technique.choice.<n>.<id>` | ajuste | número o texto | Una técnica de la cuadrícula: name, available, equipped, known, power, mp, range, effect, slot, special, boosted. |
| `partner.technique.pages` | ajuste | número | Las páginas de 56 celdas de la rejilla: 1 para la del original; cada una más guarda las técnicas que añaden los paquetes (de la celda 56 en adelante). |
| `partner.technique.row.<n>.special` | ajuste | número | La especialidad de una fila pasada la primera página (de la fila 7 en adelante); -1 para una fila vacía. |
| `partner.specialty.<n>.<id>` | ajuste | texto | Una especialidad que añade el ruleset de un paquete (de la 7 en adelante): name (una clave de texto) e icon (una ruta de imagen, o vacío). |
| `partner.technique.can_finish` | ajuste | sí/no | Si la edición de técnicas puede acabar (queda una técnica de daño). |
| `partner.technique.result` | ajuste | texto | La clave del mensaje del último cambio; vacía si no hay. |
| `partner.care_result` | ajuste | texto | La clave del mensaje de la última felicitación o regañina. |
| `bag.revision` | ajuste | número | Sube cada vez que cambian los ajustes de la bolsa de abajo. |
| `bag.money` | ajuste | número | El dinero del jugador. |
| `bag.slot.count` | ajuste | número | Los huecos de la bolsa. |
| `bag.slot.<n>.<id>` | ajuste | número o texto | Un hueco: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite. |
| `bag.result` | ajuste | texto | La clave del mensaje de la última acción de la bolsa. |
| `bag.result_item` | ajuste | texto | El objeto de la última acción de la bolsa. |
| `bag.throw_pick` | ajuste | sí/no | Si esta bolsa es la de combate de un invitado en cooperativo, cuyas tab_previous y tab_next eligen el compañero al que vuela su objeto. |
| `field.player_x` | ajuste | número | La posición del jugador en la ventana en porcentaje, desde donde crecen las cajas. |
| `field.player_y` | ajuste | número | La posición del jugador en la ventana en porcentaje, desde donde crecen las cajas. |
| `partner_menu.portrait` | estado | sí/no | Si el juego dibuja en 3D al compañero sobre la página de estado (una mejora). |
| `bag_use` | comando | número | Usa el objeto de un hueco. |
| `bag_drop` | comando | número | Tira el objeto de un hueco. |
| `bag_move` | comando | texto | Intercambia dos huecos: "desde hasta". |
| `bag_sort` | comando | número | Ordena la bolsa en un orden. |
| `partner_toggle_technique` | comando | número | Equipa o quita una técnica por su hueco en la especie. |
| `partner_praise` | comando | — | Felicita al compañero (la pestaña de cuidados). |
| `partner_scold` | comando | — | Regaña al compañero (la pestaña de cuidados). |
| `language` | opción | texto | El idioma, para el texto que la página maqueta a mano. |
| `status_extras` | opción | sí/no | Los extras de la página de estado. |
| `evolution_timer_info` | opción | sí/no | Las horas que quedan para la comprobación de evolución y la marca de vida corta. |
| `favorite_food` | opción | sí/no | La comida favorita del compañero. |

### `skin_picker`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `ui_skin` | opción | texto | El aspecto que se ve; al confirmar una fila, el elegido, que se guarda en los ajustes. |
| `ui_skin_preview` | comando | texto | Pone el aspecto de la fila enfocada sin guardarlo. |
| `skin_picker_done` | comando | — | El aspecto está elegido: la portada sigue con «Press Start» (la caja de idiomas ya salió antes). |

### `story`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `story_textbox.revision` | ajuste | número | Sube cada vez que cambia la caja de texto de abajo. |
| `story_textbox.open` | ajuste | sí/no | Si hay una caja de texto abierta. |
| `story_textbox.kind` | ajuste | texto | speech (la caja del que habla) o sized (una caja de su propio tamaño). |
| `story_textbox.columns` | ajuste | número | Las columnas de texto de la caja de su propio tamaño. |
| `story_textbox.rows` | ajuste | número | Las filas de texto de la caja de su propio tamaño. |
| `story_textbox.opening` | ajuste | número | Cuánto se ha abierto la caja, de 0 a 1; el texto se ve en 1. |
| `story_textbox.origin_x` | ajuste | número | Desde dónde crece la caja, en fracción del ancho de la ventana; -1 si aparece sin crecer. |
| `story_textbox.origin_y` | ajuste | número | Desde dónde crece la caja, en fracción del alto de la ventana; -1 si aparece sin crecer. |
| `story_textbox.prompt` | ajuste | sí/no | Si la página espera la confirmación y enseña su aviso. |
| `story_textbox.cursor_row` | ajuste | número | La fila en la que está el cursor de una elección, desde 0; -1 sin elección. |
| `story_textbox.cursor_columns` | ajuste | número | Los caracteres que abarca la barra de una elección; -1 sin elección. |
| `story_textbox.row_count` | ajuste | número | Cuántas filas tiene la página. |
| `story_textbox.top` | ajuste | sí/no | Si la caja va arriba de la ventana en vez de abajo. |
| `story_textbox.row.<n>.runs` | ajuste | número | Cuántos trozos de un color tiene una fila. |
| `story_textbox.row.<n>.run.<n>.text` | ajuste | texto | El texto de un trozo, ya en el idioma del jugador. |
| `story_textbox.row.<n>.run.<n>.color` | ajuste | número | El color de la fuente de un trozo, de 0 a 10. |
| `story_textbox.speaker` | ajuste | texto | El nombre del que habla (también en la primera fila); vacío si no habla nadie. |
| `story_textbox.speaker_kind` | ajuste | texto | Quién habla: none, player, partner, character o special. |
| `story_textbox.options` | ajuste | número | Cuántas opciones tiene la elección que se ve; 0 sin elección. |
| `story_textbox.first_option` | ajuste | número | La fila de la primera opción de la elección. |
| `story_textbox.input` | ajuste | texto | Lo que la caja espera del jugador: page, choice o vacío. |
| `story_textbox.page` | ajuste | número | Cuenta las páginas que han salido: cambia con cada página nueva. |
| `story_advance` | comando | — | Confirma, como el botón de confirmar, mientras la caja espera al jugador. |
| `story_choose` | comando | número | Elige una opción de la elección que se ve, desde 0, como un clic en ella. |
| `story_cancel` | comando | — | Cancela, como el botón de cancelar, mientras la caja espera al jugador. |
| `story.input(): string` | consulta | texto | Lo que la caja espera del jugador: page (su confirmación), choice (una opción) o "" (nada). |
| `story.textbox(): table` | consulta | tabla | La caja: open, kind, size (columns, rows), top, opening, origin, prompt, input, page, speaker (name, kind), rows (cada una con runs: text, color), cursor_row y cursor_columns. |
| `story.choice(): table?` | consulta | tabla | La elección que se ve: options (text y row de cada una) y cursor (desde 0); nil sin elección. |
| `story.advance(): boolean, string?` | acción | sí/no | Pide confirmar: la página sigue o la elección toma la opción del cursor. |
| `story.choose(option: integer): boolean, string?` | acción | sí/no | Pide elegir una opción de la elección, desde 0. |
| `story.cancel(): boolean, string?` | acción | sí/no | Pide cancelar, como el botón de cancelar. |
| `story.changed` | evento | tabla | Cambió la caja: se abrió, creció, otra página, el cursor. Sale de `story_textbox.revision`. |
| `story.text` | evento | tabla | Sale una página nueva. Sale de `story_textbox.page`. |
| `story.input` | evento | tabla | La caja empezó o dejó de esperar al jugador. Sale de `story_textbox.input`. |

### `dialog`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `dialog.revision` | ajuste | número | Sube cada vez que cambia el diálogo de abajo. |
| `dialog.text` | ajuste | texto | La clave de texto de lo que dice el diálogo. |
| `dialog.file` | ajuste | texto | El archivo de guardado del que habla, o vacío. |
| `dialog.question` | ajuste | sí/no | Si es una pregunta (sí o no); si no, un aviso (aceptar). |
| `dialog.start_on_yes` | ajuste | sí/no | Si la pregunta empieza en sí, como la de la partida nueva del original. |
| `dialog.at_title` | ajuste | sí/no | Si lo enseña la portada. |
| `dialog_answer` | comando | sí/no | La respuesta del diálogo: verdadero solo para sí. |
| `dialog.state(): table` | consulta | tabla | El diálogo: text_key, file, question, start_on_yes, at_title y options. |
| `dialog.options(): table` | consulta | tabla | Sus opciones en orden (id, label_key, yes): sí y no en una pregunta, aceptar en un aviso. |
| `dialog.is_open(): boolean` | consulta | sí/no | Si el diálogo se ve, esperando su respuesta. |
| `dialog.answer(option: integer): boolean, string?` | acción | sí/no | Responde con una de sus opciones, desde 0. |
| `dialog.cancel(): boolean, string?` | acción | sí/no | Cancela: no a una pregunta, aceptar a un aviso. |
| `dialog.changed` | evento | tabla | El juego puso el texto de un diálogo. Sale de `dialog.revision`. |

### `naming`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `naming_box.revision` | ajuste | número | Sube cada vez que cambia la caja de nombre de abajo. |
| `naming_box.title` | ajuste | texto | La clave de texto de a quién se le pone el nombre. |
| `naming_box.length` | ajuste | número | Las letras que puede tener el nombre. |
| `naming_box.name.<n>` | ajuste | texto | Una letra del nombre escrito; vacía si no hay. |
| `naming_box.rows` | ajuste | número | Las filas de la rejilla de letras. |
| `naming_box.columns` | ajuste | número | Las columnas de la rejilla de letras. |
| `naming_box.cell.<n>.<n>` | ajuste | texto | La letra de una celda de la rejilla; un espacio si está vacía. |
| `naming_box.cursor_row` | ajuste | número | La fila del cursor en la rejilla; -1 en un botón. |
| `naming_box.cursor_column` | ajuste | número | La columna del cursor en la rejilla; -1 en un botón. |
| `naming_box.cursor_button` | ajuste | número | El botón del cursor: 0 Atrás, 1 Aceptar; -1 en la rejilla. |
| `naming_box.pages` | ajuste | número | Las páginas de letras del idioma del jugador (las suyas y luego la latina). |
| `naming_box.page` | ajuste | número | La página de letras que se ve, desde 0. |
| `naming_box.page_name` | ajuste | texto | La clave de texto del nombre de la página que se ve. |
| `naming_write` | comando | texto | Escribe las letras de la rejilla que lleva, como el teclado. |
| `naming_erase` | comando | — | Quita la última letra, como cancelar. |
| `naming_accept` | comando | — | Aceptar: el juego toma el nombre si no está vacío. |
| `naming.is_open(): boolean` | consulta | sí/no | Si la caja de nombre se ve, esperando un nombre. |
| `naming.state(): table` | consulta | tabla | La caja: title_key, length, letters, name, grid (rows, columns), cursor (row, column, button) y page (index, count, name_key). |
| `naming.cell(row: integer, column: integer): string` | consulta | texto | La letra de una celda de la rejilla, desde 0; " " si está vacía. |
| `naming.write(letters: string): boolean, string?` | acción | sí/no | Pide escribir letras de la rejilla al final del nombre. |
| `naming.erase(): boolean, string?` | acción | sí/no | Pide quitar la última letra. |
| `naming.accept(): boolean, string?` | acción | sí/no | Pide aceptar el nombre; el juego no toma uno vacío. |
| `naming.changed` | evento | tabla | Cambió el nombre, el cursor o la rejilla. Sale de `naming_box.revision`. |

### `clock`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `clock.now(): table` | consulta | tabla | La hora: year, day, hour, minute, night, phase (morning, day, late, night) y running (si el tiempo del juego corre). |
| `clock.changed` | evento | tabla | Cambió el estado del campo, la hora incluida. Sale de `hud.revision`. |

### `field`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `field.fade(): number` | consulta | número | Cuánto oscurece el fundido del cambio de mapa, de 0 a 1. |
| `field.map_title(): string?` | consulta | texto | La clave de texto del nombre del mapa que se enseña al llegar, o nil. |
| `field.minimap(): table` | consulta | tabla | El minimapa: shown (la opción y el campo lo dejan), covered (una ventana lo tapa) y size. |
| `field.panels_shown(): boolean` | consulta | sí/no | Si se ven los paneles de estado del campo (no en combates, eventos ni menús). |
| `field.player(): table` | consulta | tabla | Dónde está el jugador en la ventana: x e y en porcentaje. |
| `field.shop_job(): table?` | consulta | tabla | La cuenta del trabajo en la tienda mientras dura (tally, goal, better_pay, customer, customers, top, bonus, bonus_icon, bonus_icon_rect, tier, improved), o nil. |
| `field.fade` | evento | tabla | Cambió el fundido. Sale de `screen_fade`. |
| `field.map_title` | evento | tabla | Cambió el nombre del mapa que se enseña. Sale de `map_title_key`. |
| `field.minimap` | evento | tabla | Cambió si el minimapa puede verse o si algo lo tapa. Sale de `hud.minimap_allowed hud.minimap_covered battle.active`. |
| `field.dangers(): table` | consulta | tabla | Las marcas de peligro sobre los monstruos salvajes que aplastarían al compañero: slot, x e y (porcentaje); vacía con la opción apagada o el campo parado. |
| `field.shop_job` | evento | tabla | Cambió el trabajo en la tienda. Sale de `shop_job.revision`. |
| `field.danger` | evento | tabla | Cambiaron las marcas de peligro. Sale de `hud.danger.revision`. |

### `partner`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `partner.status(): table` | consulta | tabla | Las barras (meters: id, label_key, value, min, max, two_tone, mood), los PV y PM (pools) y lo que le parece el mapa (area: liked, disliked o nil). |
| `partner.needs(): table` | consulta | tabla | Las necesidades en orden: id, label_key, active y urgency (1 la más urgente; 0 si no la tiene). |
| `partner.gauges(): table` | consulta | tabla | Los medidores de necesidades en orden (hunger, toilet, tired): id, label_key, value, max, fill (porcentaje) y active. |
| `partner.bubble(): table` | consulta | tabla | Dónde está su cabeza en la ventana: visible, x, y (porcentaje) y evolving (el cuadro de la burbuja de evolución, o nil). |
| `partner.extras(): table?` | consulta | tabla | Errores de cuidado, combates y horas vividas; nil si el jugador tiene apagados los extras del estado. |
| `partner.praise(): boolean` | acción | sí/no | Pide felicitarlo. |
| `partner.scold(): boolean` | acción | sí/no | Pide regañarlo. |
| `partner.toggle_technique(slot: integer): boolean, string?` | acción | sí/no | Pide equipar o quitar la técnica de ese hueco de la especie. |
| `partner.changed` | evento | tabla | Cambió algo del compañero; name dice qué ajuste. Sale de `hud.revision partner.revision hud.meter.0.label hud.meter.1.label hud.pool.0.label hud.pool.1.label hud.need.0.label hud.need.1.label hud.need.2.label hud.need.3.label hud.need.4.label hud.need.5.label hud.gauge.0.label hud.gauge.1.label hud.gauge.2.label`. |
| `partner.bubble_moved` | evento | tabla | Su cabeza se movió en la ventana. Sale de `hud.partner.revision`. |

### `bag`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `bag.count(): integer` | consulta | número | Los huecos de la bolsa. |
| `bag.money(): integer` | consulta | número | El dinero del jugador. |
| `bag.field(index: integer, name: string): any` | consulta | número o texto | Un dato de un hueco, o su valor por defecto. |
| `bag.slot(index: integer): table` | consulta | tabla | Un hueco: empty, name, description, description_species, count, dimmed, usable, discardable, item_color, icon, icon_rect, favorite. |
| `bag.result(): table?` | consulta | tabla | La respuesta a la última acción: key (clave del mensaje) e item; nil antes de ninguna. |
| `bag.use(index: integer): boolean, string?` | acción | sí/no | Pide usar el objeto de un hueco. |
| `bag.drop(index: integer): boolean, string?` | acción | sí/no | Pide tirar el objeto de un hueco. |
| `bag.move(from: integer, to: integer): boolean, string?` | acción | sí/no | Pide intercambiar dos huecos. |
| `bag.sort(order: integer): boolean, string?` | acción | sí/no | Pide ordenar la bolsa en un orden. |
| `bag.changed` | evento | tabla | Cambió la bolsa. Sale de `bag.revision`. |
| `bag.result` | evento | tabla | El juego respondió a una acción de la bolsa. Sale de `bag.result`. |

### `player`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `player.profile(): table` | consulta | tabla | El jugador: name, level, bits, seconds, raised, medals, items, cards. |
| `player.medals(): table` | consulta | tabla | Las medallas que publica el juego (no un número fijo): held y name_key. |
| `player.tools(): table` | consulta | tabla | Las casillas de herramientas de la página del jugador en orden: id, owned, sprite, icon, icon_rect, gauge, gauge_full. |
| `player.city(): table` | consulta | tabla | La ciudad: recruited, total y prosperity. |

### `options`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `options.list(menu: string?): table` | consulta | tabla | Las opciones de la página de opciones en orden, o con `developer` las que solo enseña el menú oculto de desarrollo: name, kind (toggle, list, range), label_key, help_key, help_prompt (la acción cuyo control nombra `{key}` en la ayuda), tab, default, original, values, texts, min, max. |
| `options.get(name: string): any` | consulta | número o texto | El valor de una opción ahora (o su valor por defecto); nil si no existe. |
| `options.value_of(option: table, value: any): any` | consulta | número o texto | El valor que toma una opción para un valor publicado, según sus reglas tal como las da options.list() (min y max, values, o sí y no): un número redondeado y dentro de min a max, uno de sus valores, o true o false; su valor por defecto para cualquier otro valor. |
| `options.set(name: string, value: any): boolean, string?` | acción | sí/no | Pide dar un valor a una opción; comprueba el tipo y los valores que admite, y rechaza una opción que el juego fija. |
| `options.variant(): string?` | consulta | texto | La clave del nombre de la variante de juego (el modo de juego) de la partida en juego; nil en el título. |
| `options.locked(name: string): boolean` | consulta | sí/no | Si la partida en juego fija la opción en un valor (Clásico Mejorado fija las que cambian las reglas); set la rechaza mientras dura la partida. |
| `options.available(name: string): boolean` | consulta | sí/no | Si está instalado el contenido que cambia la opción: falso para los sobres de cartas sin el juego de cartas, por ejemplo. La página deja fuera su fila. |
| `options.follows_host(name: string): boolean` | consulta | sí/no | Si la opción está fija en el valor del anfitrión del cooperativo: las que cambian el juego, mientras un invitado juega en su mundo. |
| `options.style(): string` | consulta | texto | El estilo que suman las opciones del grupo: classic o retail cuando todas las instaladas y libres están en ese lado, custom si no. Se calcula cada vez y nunca se guarda. |
| `options.set_style(style: string): boolean, string?` | acción | sí/no | Pide poner todas las opciones del grupo de estilo en un lado, classic o retail; las que fija la partida se quedan como están. |
| `options.variant` | ajuste | texto | La clave del nombre de la variante de juego en juego; vacía en el título. Ver options.variant(). |
| `options.locked.<name>` | ajuste | sí/no | Si la partida en juego fija la opción. Se lee con options.locked(name). |
| `options.available.<name>` | ajuste | sí/no | Si está instalado el contenido que cambia una opción; sin poner en las que no necesitan ninguno. Se lee con options.available(name). |
| `options.host.<name>` | ajuste | sí/no | Si la opción está fija en el valor del anfitrión del cooperativo. Se lee con options.follows_host(name). |
| `options.changed` | evento | tabla | Cambió una opción; name dice cuál y value su valor. Sale de `@options`. |

### `battle`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `battle.revision` | ajuste | número | Sube cada vez que cambian los luchadores, la tira de órdenes, el golpe final o la bolsa. |
| `battle.phase` | ajuste | texto | La fase: intro (la apertura), fight, victory (las poses), end (el cuadro final) o closing (la tira sube). |
| `battle.frame_seconds` | ajuste | número | Lo que dura un cuadro del combate, para el ritmo de la caja del final. |
| `battle.fast` | ajuste | sí/no | Si el combate va al doble de velocidad. |
| `battle.menu.count` | ajuste | número | Cuántas órdenes tiene la tira. |
| `battle.menu.<n>.command` | ajuste | número | El número de la orden (1 huir... 8 a 10 las técnicas, 11 el golpe final). |
| `battle.menu.<n>.label` | ajuste | texto | La clave de texto del nombre de la orden o de la técnica. |
| `battle.menu.<n>.icon` | ajuste | texto | El icono de la orden en las hojas del aspecto; vacío para el golpe final. |
| `battle.menu.<n>.available` | ajuste | sí/no | Si la orden se puede dar ahora. |
| `battle.menu.<n>.current` | ajuste | sí/no | Si es la orden que sigue el compañero ahora. |
| `battle.menu.<n>.mp_cost` | ajuste | número | Los PM que le cuesta la técnica al compañero ahora; 0 en las demás órdenes. |
| `battle.menu.<n>.problem` | ajuste | texto | En un combate folder, la clave de texto de por qué no se puede ordenar ahora el movimiento (MP insuficientes, remate no listo...); vacía cuando se puede. |
| `battle.menu.<n>.area` | ajuste | texto | En un combate Folder, el área de la técnica: around_self, around_target o global; vacío si solo llega a su objetivo. |
| `battle.menu.<n>.friendly_fire` | ajuste | booleano | En un combate Folder, si la técnica daña también al bando del compañero. |
| `battle.menu.<n>.icon_image` | ajuste | texto | Una técnica de una especialidad añadida por un paquete: el icono de esa especialidad (una ruta de imagen) para dibujar en lugar del sprite del icono; vacío si no. |
| `battle.menu.motion` | ajuste | número | Sube cada vez que la tira o las barras del compañero se mueven, o el icono bajo el cursor parpadea. |
| `battle.menu.top` | ajuste | número | El borde de arriba de la tira, en líneas desde el centro de la pantalla. |
| `battle.menu.bottom` | ajuste | número | El borde de abajo de la tira. |
| `battle.menu.blink` | ajuste | sí/no | Si el icono bajo el cursor enseña su segundo cuadro. |
| `battle.bars.hp_x` | ajuste | número | El borde izquierdo de la barra de PV del compañero mientras entra o sale. |
| `battle.bars.mp_x` | ajuste | número | El borde izquierdo de la barra de PM del compañero mientras entra o sale. |
| `battle.fighter.count` | ajuste | número | Cuántos luchadores hay: el compañero (0) y los enemigos. |
| `battle.fighter.<n>.name` | ajuste | texto | La clave de texto de su nombre. |
| `battle.fighter.<n>.status` | ajuste | texto | La clave de texto de su estado alterado, o vacío. |
| `battle.fighter.<n>.hp` | ajuste | número | Los PV de un luchador. |
| `battle.fighter.<n>.max_hp` | ajuste | número | Los PV máximos de un luchador. |
| `battle.fighter.<n>.mp` | ajuste | número | Los PM de un luchador. |
| `battle.fighter.<n>.max_mp` | ajuste | número | Los PM máximos de un luchador. |
| `battle.fighter.<n>.fainted` | ajuste | sí/no | Si ha caído. |
| `battle.fighter.<n>.hp_bar` | ajuste | sí/no | Si su barra de PV se ve ahora (la de un enemigo, un rato tras recibir daño). |
| `battle.fighter.<n>.id` | ajuste | número | Su número en el combate, por el que battle.hp_bars nombra a un enemigo. |
| `battle.fighter.<n>.tag` | ajuste | texto | La letra de un enemigo (A, B...) cuando otro enemigo es de su especie; vacía si no. |
| `battle.fighter.<n>.targeted` | ajuste | sí/no | En un combate Folder, si las próximas órdenes apuntan a este enemigo. |
| `battle.fighter.<n>.queued` | ajuste | sí/no | En un combate Folder, si la orden activa o una en espera apunta a este enemigo. |
| `battle.ally.count` | ajuste | número | Cuántos compañeros de otros jugadores pelean junto al compañero (cooperativo; si no, 0). |
| `battle.ally.<n>.name` | ajuste | texto | La clave de texto del nombre de un aliado. |
| `battle.ally.<n>.status` | ajuste | texto | La clave de texto del estado alterado de un aliado, o vacío. |
| `battle.ally.<n>.hp` | ajuste | número | Los PV de un aliado. |
| `battle.ally.<n>.max_hp` | ajuste | número | Los PV máximos de un aliado. |
| `battle.ally.<n>.mp` | ajuste | número | Los PM de un aliado. |
| `battle.ally.<n>.max_mp` | ajuste | número | Los PM máximos de un aliado. |
| `battle.ally.<n>.fainted` | ajuste | sí/no | Si un aliado se ha desmayado. |
| `battle.ally.<n>.hp_bar` | ajuste | sí/no | Siempre activo para un aliado. |
| `battle.ally.<n>.revive_seconds` | ajuste | número | La cuenta atrás para que se levante un aliado caído; -1 sin ella. |
| `battle.ally.<n>.order` | ajuste | texto | La clave de texto de la orden en curso de un aliado: su comando, su técnica Folder o su postura. |
| `battle.ally.<n>.throw_target` | ajuste | sí/no | En el combate de un invitado en cooperativo, si su próximo objeto lanzado vuela a este aliado (tab_previous y tab_next lo eligen con la bolsa abierta). |
| `battle.finisher.progress` | ajuste | número | Lo que lleva cargado el indicador del golpe final. |
| `battle.finisher.goal` | ajuste | número | Lo que tiene que cargar para estar lleno. |
| `battle.finisher.ready` | ajuste | sí/no | Si el golpe final está listo. |
| `battle.finisher.charging` | ajuste | sí/no | Si dura el aura en la que cada pulsación carga el golpe final. |
| `battle.finisher.charge` | ajuste | número | La carga del aura, en porcentaje. |
| `battle.finisher.gauge` | ajuste | texto | El indicador de carga sobre el compañero durante el aura: su esquina superior izquierda (x, y en porcentaje), o vacío. |
| `battle.revive_seconds` | ajuste | número | La cuenta para revivir al compañero caído; -1 sin cuenta. |
| `battle.match_seconds` | ajuste | número | El reloj de un combate de copa; -1 en los demás combates. |
| `battle.bag.available` | ajuste | sí/no | Si la bolsa se puede abrir. |
| `battle.bag.open` | ajuste | sí/no | Si la bolsa está abierta sobre el combate. |
| `battle.folder.active` | ajuste | sí/no | Si el combate es un combate Folder: la tira da órdenes y posturas. |
| `battle.folder.move` | ajuste | texto | La clave de texto del movimiento de la orden activa, o vacía. |
| `battle.folder.phase` | ajuste | texto | La fase de la orden activa: processing, positioning, preparing, executing, recovering o vacía. |
| `battle.folder.phase_percent` | ajuste | número | Cuánto ha avanzado una fase con tiempo, en porcentaje. |
| `battle.folder.queue.count` | ajuste | número | Cuántas órdenes esperan. |
| `battle.folder.queue.<n>.move` | ajuste | texto | La clave de texto del movimiento de una orden en espera, la siguiente primero. |
| `battle.folder.queue.<n>.target` | ajuste | texto | La clave de nombre del enemigo al que apunta una orden en espera; vacía cuando no apunta a ninguno. |
| `battle.folder.queue.<n>.tag` | ajuste | texto | La letra del enemigo al que apunta una orden en espera (battle.fighter.&lt;n&gt;.tag). |
| `battle.folder.active_target` | ajuste | texto | La clave de nombre del enemigo al que apunta la orden activa; vacía cuando no apunta a ninguno. |
| `battle.folder.active_tag` | ajuste | texto | La letra del enemigo al que apunta la orden activa. |
| `battle.folder.committed` | ajuste | sí/no | Si la técnica de la orden activa ya ha lanzado lo que alcanza: un golpe ya no la detiene. |
| `battle.folder.stance` | ajuste | texto | La postura con la que se mueve ahora el compañero: aggressive, hold, distance o guard (hold mientras la defensa está rota). |
| `battle.folder.broken_seconds` | ajuste | número | Los segundos que aún dura la defensa rota. |
| `battle.folder.bar` | ajuste | número | La barra de defensa del compañero: el daño recibido últimamente. |
| `battle.folder.bar_max` | ajuste | número | La capacidad de la barra de defensa; llena, la defensa se rompe. |
| `battle.folder.broken` | ajuste | sí/no | Si la defensa del compañero está rota ahora. |
| `battle.folder.target` | ajuste | texto | La clave de nombre del enemigo al que apuntan las próximas órdenes; vacía si no hay. |
| `battle.folder.target_tag` | ajuste | texto | La letra del enemigo al que apuntan las próximas órdenes. |
| `battle.folder.notice` | ajuste | texto | Durante unos segundos tras acabar una orden de otro modo que done, la clave de texto de cómo (cancelled, interrupted, invalid, replaced); vacía si no. |
| `battle.folder.notice_move` | ajuste | texto | La clave de nombre del movimiento de la orden de la que habla el aviso. |
| `battle.folder.notice_reason` | ajuste | texto | La clave de texto de por qué acabó esa orden; vacía cuando el final lo dice todo. |
| `battle.folder.notice_by` | ajuste | texto | El aviso de una orden reemplazada: la clave de nombre del movimiento de la orden que ocupó su lugar. |
| `battle.item_in_flight` | ajuste | sí/no | Si un objeto lanzado va de camino al compañero. |
| `battle.end.outcome` | ajuste | texto | La clave de texto del resultado en la caja del final. |
| `battle.end.count` | ajuste | número | Cuántas líneas tiene la caja del final. |
| `battle.end.<n>.parts` | ajuste | texto | Las piezas de una línea, separadas por |: claves de texto o marcas entre llaves. |
| `battle.end.<n>.name` | ajuste | texto | La clave de texto del nombre de la línea ({name}). |
| `battle.end.<n>.subject` | ajuste | texto | La clave de texto de a quién se refiere ({subject}). |
| `battle.end.<n>.amount` | ajuste | número | El número de la línea ({amount}). |
| `battle.end.stat.<n>.value` | ajuste | número | Un atributo antes de la subida (PV, PM, ataque, defensa, velocidad, cerebro). |
| `battle.end.stat.<n>.max` | ajuste | número | El tope de ese atributo. |
| `battle.end.gain.<n>.value` | ajuste | número | Lo que sube ese atributo. |
| `battle.end.bits` | ajuste | número | Los bits ganados. |
| `battle.end.money` | ajuste | número | El dinero con los bits ya dentro. |
| `battle.end.count_delay_frames` | ajuste | número | Los cuadros antes de que los atributos empiecen a subir. |
| `battle.end.wait_frames` | ajuste | número | Los cuadros que espera cada línea de la caja del final. |
| `battle.intro.revision` | ajuste | número | Sube cada vez que cambia la apertura del combate. |
| `battle.intro.step` | ajuste | texto | El paso de la apertura: anger, banner, burst o done. |
| `battle.intro.anger.<n>.shown` | ajuste | sí/no | Si se ve la marca de enfado sobre un enemigo. |
| `battle.intro.anger.<n>.x` | ajuste | número | Dónde está esa marca, en porcentaje del ancho. |
| `battle.intro.anger.<n>.y` | ajuste | número | Dónde está esa marca, en porcentaje del alto. |
| `battle.intro.anger.scale` | ajuste | número | El tamaño de las marcas, en porcentaje. |
| `battle.intro.flee.<n>.shown` | ajuste | sí/no | Si se ve la marca sobre un personaje que huye. |
| `battle.intro.flee.<n>.x` | ajuste | número | Dónde está, en porcentaje del ancho. |
| `battle.intro.flee.<n>.y` | ajuste | número | Dónde está, en porcentaje del alto. |
| `battle.intro.flash` | ajuste | número | El destello del cartel, de 0 a 2. |
| `battle.intro.pieces` | ajuste | texto | Las piezas del cartel: siete números cada una (x, y, ancho, alto, textura, estela, izquierda). |
| `battle.damage.revision` | ajuste | número | Sube cada vez que cambian los números sobre los luchadores. |
| `battle.damage.numbers` | ajuste | texto | Los números sobre los luchadores: siete valores cada uno (x, y, dx, dy, valor, color, icono). |
| `battle.damage.advantages` | ajuste | texto | Un valor por número, en el mismo orden: cómo le fue a la especialidad de su golpe (2, 1, 0, -1, -2). |
| `damage_arrows` | opción | sí/no | Si los números muestran las flechas de daño. |
| `battle.hp_bars.revision` | ajuste | número | Sube cada vez que cambian las barras de vida de los enemigos, las marcas o la cuenta del compañero caído. |
| `battle.hp_bars.always` | ajuste | sí/no | Si las barras de vida de los enemigos se ven todo el combate. |
| `battle.hp_bars` | ajuste | texto | Las barras de vida de los enemigos: nueve valores cada una. |
| `battle.markers` | ajuste | texto | Las marcas de 1P y COM de un combate de copa entre dos de la misma especie: tres valores cada una. |
| `battle.death_countdown` | ajuste | texto | La cuenta sobre el compañero caído: siete valores, o vacío. |
| `battle.stun_signs` | ajuste | texto | Los carteles de aturdimiento sobre los luchadores: cuatro valores cada uno (izquierda, arriba, ancho y alto en porcentaje). |
| `battle.shout.revision` | ajuste | número | Sube cada vez que cambia el grito del jugador. |
| `battle.shout.shown` | ajuste | sí/no | Si se ve el grito del jugador. |
| `battle.shout.text` | ajuste | texto | La clave de texto del grito. |
| `battle.shout.anchor_x` | ajuste | número | Dónde se ancla el grito, en porcentaje del ancho. |
| `battle.shout.anchor_y` | ajuste | número | Dónde se ancla el grito, en porcentaje del alto. |
| `battle.shout.node_x` | ajuste | número | El punto del compañero desde el centro de la pantalla. |
| `battle.shout.node_y` | ajuste | número | El punto del compañero desde el centro de la pantalla. |
| `battle.shout.y` | ajuste | número | La línea del grito. |
| `battle.shout.hop` | ajuste | número | El salto del grito. |
| `battle.shout.scale` | ajuste | número | El tamaño del grito. |
| `battle_command` | comando | número | Da una orden al compañero (su número, battle.menu.&lt;n&gt;.command). Un addon, solo en la fase fight, o una postura en la entrada de un combate Folder. |
| `battle_bag_open` | comando | — | Abre la bolsa del jugador. Un addon, solo en la fase fight. |
| `battle_bag_close` | comando | — | Cierra la bolsa del jugador y vuelve al combate. Un addon, solo con la bolsa abierta. |
| `battle_charge` | comando | — | Una pulsación de la carga del golpe final. Un addon, solo en la fase fight. |
| `battle_close` | comando | — | Cierra la caja del final del combate. Un addon, solo en la fase end. |
| `battle_end_count` | comando | — | Un paso de la cuenta de los bits del final del combate. Un addon, solo en la fase end. |
| `battle_end_counted` | comando | — | La cuenta de los bits del final del combate ha terminado. Un addon, solo en la fase end. |
| `battle.state(): table` | consulta | tabla | El combate: phase, active, fast, frame_seconds, bag (available, open, item_in_flight), revive_seconds y match_seconds (o nil) y cup (un combate de copa). |
| `battle.fighters(): table` | consulta | tabla | Los luchadores, el compañero primero: name_key, status_key, hp, max_hp, mp, max_mp, fainted y hp_bar. |
| `battle.allies(): table` | consulta | tabla | Los compañeros de los otros jugadores que pelean junto al de este en un combate cooperativo (vacío si no): name_key, status_key, hp, max_hp, mp, max_mp, fainted y revive_seconds (la cuenta atrás de un aliado caído, o nil). |
| `battle.commands(): table` | consulta | tabla | La tira de órdenes, el golpe final primero: command, label_key, icon, available, current, mp_cost, problem_key, area y friendly_fire (combate Folder: el área de la técnica y si daña aliados), icon_image (el icono de una especialidad añadida por un paquete, o ""). |
| `battle.finisher(): table` | consulta | tabla | El golpe final: progress, goal, ready, charging (el aura), charge (en porcentaje) y gauge (la esquina superior izquierda del indicador de carga sobre el compañero: x, y en porcentaje, o nil). |
| `battle.folder(): table` | consulta | tabla | El panel de órdenes del combate folder: active, move_key, phase, phase_percent, committed, active_target_key, active_tag, queue (claves de movimiento), queue_targets (las claves de nombre de sus enemigos), queue_tags, target_key, target_tag, stance, bar, bar_max, broken, broken_seconds y notice (una orden que acaba de terminar de otro modo que done: key, move_key, reason_key, by_key; o nil). |
| `battle.strip(): table` | consulta | tabla | Dónde están la tira y las barras del compañero al entrar y salir: top, bottom, blink, hp_x y mp_x (o nil). |
| `battle.intro(): table` | consulta | tabla | La apertura: step, anger (3 marcas), flee (8), anger_scale, flash y pieces (las piezas del cartel, con key). |
| `battle.numbers(): table` | consulta | tabla | Los números sobre los luchadores: x, y (porcentaje), dx, dy, value, kind (damage, gain, poison), icon y advantage (2 y 1 una ventaja, -1 y -2 una desventaja, 0 ninguna o con damage_arrows apagada). |
| `battle.hp_bars(): table` | consulta | tabla | Las barras de vida de los enemigos: always y bars (enemy, x, y, left, top, fill, red, green, hp). |
| `battle.markers(): table` | consulta | tabla | Las marcas de 1P y COM: fighter (0 el compañero, 1 el rival), x e y (porcentaje). |
| `battle.stun_signs(): table` | consulta | tabla | Los carteles de aturdimiento sobre los luchadores: left, top, width y height (porcentaje). |
| `battle.death_countdown(): table?` | consulta | tabla | La cuenta sobre el compañero caído (x, y, digit, digit_scale, badge_scale, turn, palette), o nil. |
| `battle.shout(): table?` | consulta | tabla | El grito del jugador (text_key, x, y, node_x, node_y, line, hop, scale), o nil. |
| `battle.result(): table` | consulta | tabla | La caja del final: outcome_key, lines (parts, name_key, subject_key, amount), stats (value, max, gain), bits, money, count_delay_frames y wait_frames. |
| `battle.match(): table` | consulta | tabla | Lo que un combate de copa enseña encima: shown, name, name_y, stats, counted, stat, time_up, time_up_label, box, partner, rival, damage_label, dealt, taken y wipe. |
| `battle.command(command: integer): boolean, string?` | acción | sí/no | Pide que el compañero siga una orden de la tira (su command); solo en la fase fight, o una postura en la entrada de un combate Folder. |
| `battle.charge(): boolean, string?` | acción | sí/no | Una pulsación de la carga del golpe final; solo en la fase fight. |
| `battle.open_bag(): boolean, string?` | acción | sí/no | Pide abrir la bolsa sobre el combate (la pantalla partner_menu); solo en la fase fight. |
| `battle.close_bag(): boolean, string?` | acción | sí/no | Pide cerrar la bolsa y volver al combate. |
| `battle.close(): boolean, string?` | acción | sí/no | La caja del final ha terminado: el combate se cierra; solo en la fase end. |
| `battle.end_count(): boolean, string?` | acción | sí/no | Un punto o un bit contado en la caja del final (su sonido); solo en la fase end. |
| `battle.end_counted(): boolean, string?` | acción | sí/no | Todos los bits dentro (el sonido que acaba la cuenta); solo en la fase end. |
| `battle.started` | evento | tabla | Empieza un combate (battle.active pasa a verdadero). Sale de `battle.active`. |
| `battle.ended` | evento | tabla | Se acaba un combate, tras cerrar la caja del final (battle.active pasa a falso). Sale de `battle.active`. |
| `battle.phase` | evento | tabla | Cambió la fase; value dice cuál. Sale de `battle.phase`. |
| `battle.changed` | evento | tabla | Cambiaron los luchadores, la tira, el golpe final, la bolsa o las cuentas. Sale de `battle.revision`. |
| `battle.speed` | evento | tabla | El combate pasó a ir rápido o a velocidad normal. Sale de `battle.fast`. |
| `battle.strip_moved` | evento | tabla | La tira o las barras del compañero se movieron, o el icono bajo el cursor parpadeó. Sale de `battle.menu.motion`. |
| `battle.intro` | evento | tabla | Cambió la apertura. Sale de `battle.intro.revision`. |
| `battle.numbers` | evento | tabla | Cambiaron los números sobre los luchadores. Sale de `battle.damage.revision`. |
| `battle.overlays` | evento | tabla | Cambiaron las barras de vida de los enemigos, las marcas de 1P y COM o la cuenta del compañero caído. Sale de `battle.hp_bars.revision battle.hp_bars.always`. |
| `battle.shout` | evento | tabla | Cambió el grito del jugador. Sale de `battle.shout.revision`. |
| `battle.match` | evento | tabla | Cambió lo que un combate de copa enseña encima. Sale de `tournament_match.revision`. |
| `battle_throw` | comando | número | Lanza el objeto de una casilla de la bolsa al compañero (para la consola y los tests). |

### `tournament_match`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `tournament_match.revision` | ajuste | número | Sube cada vez que cambia lo de abajo. |
| `tournament_match.shown` | ajuste | sí/no | Si se ve. |
| `tournament_match.name` | ajuste | texto | El nombre del luchador de la presentación, lo que ha entrado de él (ya en el idioma). |
| `tournament_match.name_y` | ajuste | número | La fila del nombre. |
| `tournament_match.stats` | ajuste | sí/no | Si se ve la caja de atributos. |
| `tournament_match.counted` | ajuste | sí/no | Si se ven sus números. |
| `tournament_match.stat.<n>.label` | ajuste | texto | El nombre de un atributo. |
| `tournament_match.stat.<n>.value` | ajuste | número | El valor de un atributo. |
| `tournament_match.stat.<n>.width` | ajuste | número | El ancho de su barra. |
| `tournament_match.time_up` | ajuste | sí/no | Si se ve el aviso de fin de tiempo. |
| `tournament_match.time_up_label` | ajuste | texto | El texto de ese aviso. |
| `tournament_match.box` | ajuste | sí/no | Si se ve la caja del daño. |
| `tournament_match.partner` | ajuste | texto | El nombre del compañero. |
| `tournament_match.rival` | ajuste | texto | El nombre del rival. |
| `tournament_match.damage_label` | ajuste | texto | El título de la caja del daño. |
| `tournament_match.dealt` | ajuste | número | El daño hecho. |
| `tournament_match.taken` | ajuste | número | El daño recibido. |
| `tournament_match.wipe.<n>` | ajuste | número | La altura de una de las 32 columnas de la cortina, de 0 a 240. |

### `versus`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `versus.revision` | ajuste | número | Sube cada vez que cambia el versus. |
| `versus.view` | ajuste | texto | La vista: menu, host_setup, hosting, join_entry, joining, save_pick, lineup, waiting_lineup, match, intermission, result o error. |
| `versus.cursor` | ajuste | número | La fila con el foco, o en un combate la orden señalada. |
| `versus.battles` | ajuste | número | Cuántos combates tiene la serie. |
| `versus.choice` | ajuste | número | La fila de la duración de serie elegida. |
| `versus.choices` | ajuste | número | Cuántas duraciones de serie hay. |
| `versus.arena` | ajuste | número | El número del escenario elegido (su texto es versus.arena.&lt;n&gt;). |
| `versus.arena_choice` | ajuste | número | La fila del escenario elegido. |
| `versus.arenas` | ajuste | número | Cuántos escenarios hay. |
| `versus.code` | ajuste | texto | El código de la sala; vacío hasta que hay uno. |
| `versus.stage` | ajuste | texto | Cómo va la conexión: creating, waiting o connecting. |
| `versus.typed` | ajuste | texto | El código escrito hasta ahora. |
| `versus.bad_entry` | ajuste | sí/no | Si el último código no valía. |
| `versus.saves` | ajuste | número | Cuántas partidas hay para elegir. |
| `versus.save.<n>.player` | ajuste | texto | El nombre del jugador de la partida. |
| `versus.save.<n>.nickname` | ajuste | texto | El nombre del compañero. |
| `versus.save.<n>.partners` | ajuste | número | Cuántos compañeros tiene. |
| `versus.save.<n>.usable` | ajuste | sí/no | Si tiene compañeros para toda la serie. |
| `versus.partners` | ajuste | número | Cuántos compañeros hay para elegir. |
| `versus.partner.<n>.name` | ajuste | texto | El nombre del compañero. |
| `versus.partner.<n>.species` | ajuste | texto | La clave de texto de su especie. |
| `versus.partner.<n>.stats` | ajuste | texto | Sus atributos en un texto. |
| `versus.partner.<n>.picked` | ajuste | sí/no | Si ya está elegido. |
| `versus.picks` | ajuste | número | Cuántos compañeros van elegidos. |
| `versus.pick.<n>.name` | ajuste | texto | El nombre de un elegido, en orden. |
| `versus.local` | ajuste | número | El lado del jugador: 0 el del anfitrión, 1 el del invitado. |
| `versus.round` | ajuste | número | El combate que se ve, desde 1. |
| `versus.wins.<n>` | ajuste | número | Las victorias de cada lado (0 y 1). |
| `versus.clock` | ajuste | número | Los segundos del reloj del combate. |
| `versus.stalled` | ajuste | sí/no | Si el rival lleva un rato sin mandar nada. |
| `versus.leave_asked` | ajuste | sí/no | Si otra cancelación deja el versus. |
| `versus.blink` | ajuste | sí/no | Si el icono señalado enseña su segundo cuadro. |
| `versus.f.<n>.hp` | ajuste | número | Los PV de un lado (0 y 1). |
| `versus.f.<n>.max_hp` | ajuste | número | Sus PV máximos. |
| `versus.f.<n>.mp` | ajuste | número | Sus PM. |
| `versus.f.<n>.max_mp` | ajuste | número | Sus PM máximos. |
| `versus.f.<n>.segments` | ajuste | número | Las letras encendidas del golpe final, de 0 a 6. |
| `versus.f.<n>.finisher_ready` | ajuste | sí/no | Si el golpe final está listo. |
| `versus.f.<n>.menu` | ajuste | número | Cuántas órdenes tiene su tira. |
| `versus.f.<n>.hover` | ajuste | número | La orden señalada en su tira (la del rival, su orden de ahora). |
| `versus.f.<n>.menu.<n>.icon` | ajuste | texto | El icono de una orden de la tira; vacío para el golpe final. |
| `versus.f.<n>.menu.<n>.icon_image` | ajuste | texto | La imagen de la especialidad añadida (de un paquete) de una técnica de la tira, o vacío. |
| `versus.f.<n>.command_name` | ajuste | texto | La clave de texto de la orden señalada, o vacío. |
| `versus.log` | ajuste | número | Cuántas líneas tiene lo que ha pasado. |
| `versus.log.<n>.key` | ajuste | texto | La clave de texto de la línea. |
| `versus.log.<n>.who` | ajuste | texto | Quién. |
| `versus.log.<n>.what` | ajuste | texto | La clave de texto del movimiento, o vacío. |
| `versus.log.<n>.amount` | ajuste | número | Cuánto. |
| `versus.results` | ajuste | número | Cuántos combates se han jugado. |
| `versus.result.<n>.outcome` | ajuste | texto | Cómo le fue al jugador: won, lost o draw. |
| `versus.winner` | ajuste | texto | Quién ganó la serie al acabar: you, rival o draw. |
| `versus.error_key` | ajuste | texto | La clave de texto de por qué paró. |
| `versus.error_detail` | ajuste | texto | El error en sus propias palabras. |
| `versus.show` | ajuste | texto | Lo que enseña el escenario: banner, fight, ending, score o nada; no está sin escenario. |
| `versus.score.round` | ajuste | número | La fila de la pantalla de marcador que se mueve. |
| `versus.score.offset` | ajuste | número | Cuánto se ha movido, en píxeles del original. |
| `versus.score.flash` | ajuste | sí/no | Si se ve el destello de la fila. |
| `versus.score.black` | ajuste | número | La opacidad del fundido a negro, de 0 a 1. |
| `versus.score.results` | ajuste | número | Cuántos combates tienen resultado. |
| `versus.score.result.<n>` | ajuste | texto | Quién ganó un combate: host, guest o draw. |
| `versus.score.wins.<n>` | ajuste | número | Las victorias de cada lado. |
| `versus.score.losses.<n>` | ajuste | número | Las derrotas de cada lado. |
| `versus.score.face.<n>.<n>` | ajuste | número | La cara del luchador de un lado en un combate (por el número de su especie). |
| `versus_action` | comando | texto | Un paso en la vista: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next, finisher, o pick:&lt;fila&gt; para ir a una fila y confirmarla. |
| `versus.state(): table` | consulta | tabla | La vista, el cursor, los combates de la serie y, en un combate: round, clock, side (el lado del jugador), wins, stalled, leave_asked, blink y arena (lo que enseña el escenario, o nil sin él). |
| `versus.setup(): table` | consulta | tabla | La preparación del anfitrión: series y series_count, arena, arena_row y arenas. |
| `versus.connection(): table` | consulta | tabla | La conexión: stage (creating, waiting, connecting) y code (el código de la sala). |
| `versus.entry(): table` | consulta | tabla | El código escrito (typed) y si el último no valía (bad). |
| `versus.saves(): table` | consulta | tabla | Las partidas: player, nickname, partners y usable. |
| `versus.lineup(): table` | consulta | tabla | Los compañeros (name, species_key, stats, picked) y los elegidos (picks, sus nombres). |
| `versus.fighters(): table` | consulta | tabla | Los dos lados, el anfitrión primero: hp, max_hp, mp, max_mp, segments, finisher_ready, hover, icons (la tira), icon_images (la imagen de una especialidad añadida por icono, o "") y command_key (la orden señalada). |
| `versus.log(): table` | consulta | tabla | Lo que ha pasado, lo último al final: key, who, what_key y amount. |
| `versus.results(): table` | consulta | tabla | Los combates jugados (rounds: won, lost, draw) y el ganador de la serie (winner). |
| `versus.score(): table` | consulta | tabla | La pantalla de marcador: round, offset, flash, black, results y sides (wins, losses, faces). |
| `versus.error(): table` | consulta | tabla | Por qué paró: key (clave de texto) y detail. |
| `versus.step(step: string): boolean, string?` | acción | sí/no | Un paso en la vista: up, down, left, right, confirm, cancel, menu, tab_previous, tab_next o finisher (el golpe final, con su medidor lleno). |
| `versus.pick(row: integer): boolean, string?` | acción | sí/no | Va a una fila de la vista (o a una orden de la tira del jugador) y la confirma. |
| `versus.changed` | evento | tabla | Cambió el versus. Sale de `versus.revision`. |

### `online`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `online.revision` | ajuste | número | Sube cada vez que cambia el estado en línea. |
| `online.open` | ajuste | sí/no | Si las pantallas de salas están abiertas. |
| `online.sample` | ajuste | sí/no | Si la lista y la sala son las de la muestra de desarrollo. |
| `online.sample_offered` | ajuste | sí/no | Si se ofrece el cambio a las salas de muestra (las herramientas de desarrollo están activas). |
| `online.list.state` | ajuste | texto | La lista de salas públicas: loading, ready o unavailable. |
| `online.list.error` | ajuste | texto | Por qué la lista no está disponible (un código de error), o vacío. |
| `online.rooms` | ajuste | número | Cuántas salas tiene la lista. |
| `online.room.<n>.id` | ajuste | texto | El id de la sala en la lista. |
| `online.room.<n>.name` | ajuste | texto | El nombre que le dio su anfitrión, o vacío. |
| `online.room.<n>.name_key` | ajuste | texto | La clave de texto de su nombre cuando no tiene uno propio (las salas de muestra). |
| `online.room.<n>.mode` | ajuste | texto | Su modo de juego: campaign, versus, training o free. |
| `online.room.<n>.players` | ajuste | número | Cuántos jugadores hay en ella. |
| `online.room.<n>.capacity` | ajuste | número | Cuántos jugadores caben. |
| `online.room.<n>.ping` | ajuste | número | El tiempo de ida y vuelta hasta ella en milisegundos; -1 si no se ha medido. |
| `online.room.<n>.joinable` | ajuste | sí/no | Si se puede entrar ahora (en espera, no llena, de un modo que este juego juega en salas). |
| `online.room.<n>.code` | ajuste | texto | Su código para entrar. |
| `online.room.<n>.message` | ajuste | texto | El mensaje del anfitrión, o vacío. |
| `online.room.<n>.host_name` | ajuste | texto | El nombre del anfitrión, o vacío. |
| `online.room.<n>.state` | ajuste | texto | waiting, full, starting o in_progress (una partida en marcha que admite jugadores). |
| `online.field` | ajuste | texto | El campo de texto que recibe el teclado: filter, code, name o vacío. |
| `online.filter` | ajuste | texto | Lo escrito en la búsqueda de salas. |
| `online.code` | ajuste | texto | Lo escrito en el campo del código de sala. |
| `online.code_length` | ajuste | número | Cuántos caracteres tiene un código de sala. |
| `online.quick` | ajuste | texto | none si la partida rápida no encontró ninguna sala a la que entrar; si no, vacío. |
| `online.notice` | ajuste | texto | Un paso que el juego no dio (un código de aviso), o vacío. |
| `online.can_retry` | ajuste | sí/no | Si online_retry tiene una sala que volver a pedir (se pidió una). |
| `online.profile.name` | ajuste | texto | El nombre que ven los demás jugadores (se guarda en los ajustes del juego). |
| `online.profile.named` | ajuste | sí/no | Si el jugador eligió ese nombre (false mientras es el de por defecto). |
| `online.profile.icon` | ajuste | texto | El id del icono del perfil. |
| `online.profile.wins` | ajuste | número | Versus en línea ganados. |
| `online.profile.losses` | ajuste | número | Versus en línea perdidos. |
| `online.profile.draft` | ajuste | texto | El nombre que se está escribiendo en la pantalla del perfil. |
| `online.profile.relay_only` | ajuste | sí/no | Las salas se conectan solo por el relevo del servidor, sin mostrar la dirección de esta máquina. |
| `online.icons` | ajuste | número | Cuántos iconos puede elegir un perfil. |
| `online.icon.<n>.id` | ajuste | texto | El id de un icono, en el orden de las pantallas. |
| `online.modes` | ajuste | número | Cuántos modos de juego lista una sala. |
| `online.mode.<n>.id` | ajuste | texto | El id de un modo, en el orden de las pantallas. |
| `online.mode.<n>.available` | ajuste | sí/no | Si el modo se puede jugar ahora en salas. |
| `online.current.active` | ajuste | sí/no | Si el jugador está en una sala. |
| `online.current.code` | ajuste | texto | El código de la sala; vacío hasta que tiene uno. |
| `online.current.name` | ajuste | texto | El nombre de la sala, o vacío. |
| `online.current.name_key` | ajuste | texto | La clave de texto de su nombre cuando no tiene uno propio. |
| `online.current.host` | ajuste | sí/no | Si este jugador es su anfitrión. |
| `online.current.listed` | ajuste | sí/no | Si es pública (sale en la lista) y no privada (solo por código). |
| `online.current.phase` | ajuste | texto | connecting, open, connected, ready, playing o closed. |
| `online.current.mode` | ajuste | texto | El modo de juego de la sala. |
| `online.current.capacity` | ajuste | número | Cuántos jugadores caben. |
| `online.current.error` | ajuste | texto | Por qué se cerró o falló un paso (un código de error o las palabras del juego), o vacío. |
| `online.current.can_start` | ajuste | sí/no | Si el anfitrión puede empezar ya. |
| `online.current.can_ready` | ajuste | sí/no | Si este invitado puede marcarse como listo ya. |
| `online.current.ready` | ajuste | sí/no | Si este jugador está listo. |
| `online.current.members` | ajuste | número | Cuántos jugadores hay en la sala. |
| `online.current.in_progress` | ajuste | sí/no | Si la partida de la sala está en marcha (un invitado que se marca listo entra en ella). |
| `online.current.open_to_join` | ajuste | sí/no | Si la partida de la sala, una vez en marcha, admite jugadores nuevos (los invitados que vuelven a su plaza siempre entran). |
| `online.current.coop_difficulty` | ajuste | texto | La dificultad cooperativa del anfitrión: off, standard, hard, o vacío hasta que se sepa. |
| `online.current.coop_roam` | ajuste | texto | El recorrido de la sala: together, free, o vacío hasta que se sabe. |
| `online.member.<n>.name` | ajuste | texto | El nombre de un miembro, o vacío. |
| `online.member.<n>.name_key` | ajuste | texto | La clave de texto del nombre de un miembro cuando no tiene uno propio. |
| `online.member.<n>.icon` | ajuste | texto | El id del icono del perfil del miembro, o vacío si no envió uno. |
| `online.member.<n>.host` | ajuste | sí/no | Si el miembro es el anfitrión de la sala. |
| `online.member.<n>.ready` | ajuste | sí/no | Si el miembro está listo. |
| `online.member.<n>.local` | ajuste | sí/no | Si el miembro es el jugador de esta máquina. |
| `online.member.<n>.arriving` | ajuste | sí/no | Si la plaza del miembro está ocupada mientras su conexión aún se establece. |
| `online_open` | comando | — | Se abrieron las pantallas de salas: se pide la lista. |
| `online_close` | comando | — | Se cerraron las pantallas de salas. |
| `online_refresh` | comando | — | Vuelve a pedir la lista de salas. |
| `online_field` | comando | texto | El campo de texto que recibe el teclado: filter, code, name o vacío para ninguno. |
| `online_filter` | comando | texto | Reemplaza el texto de la búsqueda de salas. |
| `online_code` | comando | texto | Reemplaza el texto del campo del código. |
| `online_profile_name` | comando | texto | Reemplaza el nombre que se está escribiendo en la pantalla del perfil. |
| `online_profile_save` | comando | — | Guarda el nombre escrito como el del perfil (aviso name_empty si no queda nada). |
| `online_profile_icon` | comando | texto | Cambia el icono del perfil. |
| `online_profile_relay` | comando | sí/no | Conecta las próximas salas solo por el relevo del servidor (true) o directamente (false). |
| `online_retry` | comando | — | Vuelve a pedir la última sala pedida (crearla, entrar desde la lista o por código). |
| `coop_host` | comando | sí/no | El del lobby cooperativo: abre una sala de la que este jugador es anfitrión, true pública (en la lista), false privada (solo por código). |
| `online_join` | comando | texto | Entra en una sala de la lista por su id. |
| `coop_join` | comando | texto | El del lobby cooperativo: entra en una sala con el código dado (sin él abre la entrada de código del lobby). |
| `online_join_code` | comando | — | Entra en una sala con el código escrito en el campo del código. |
| `online_quick` | comando | — | Entra en la primera sala abierta de un modo jugable, o responde online.quick none. |
| `online_mode` | comando | texto | El anfitrión elige el modo de la sala. |
| `coop_ready` | comando | — | El del lobby cooperativo: el invitado se marca como listo, o deja de estarlo si ya lo estaba. |
| `coop_start` | comando | — | El del lobby cooperativo: el anfitrión empieza la partida de la sala. |
| `online_open_to_join` | comando | sí/no | El anfitrión dice si su partida, una vez en marcha, admite jugadores nuevos (true, por defecto) o solo a los invitados que vuelven. |
| `online_coop_roam` | comando | texto | El anfitrión fija el recorrido de la sala antes de que empiece su partida: together o free. |
| `online_leave` | comando | — | Sale de la sala (el anfitrión la cierra). |
| `online_dismiss` | comando | — | Borra el aviso, la respuesta de la partida rápida y una sala que se cerró. |
| `online_sample` | comando | sí/no | Cambia a las salas de muestra y vuelve (solo con las herramientas de desarrollo activas). |
| `online.state(): table` | consulta | tabla | El estado de las pantallas: open, sample, sample_offered, field, filter, code, code_length, quick, notice, notice_key y can_retry. |
| `online.profile(): table` | consulta | tabla | El perfil en línea del jugador: name, named, icon, wins, losses y draft. |
| `online.icons(): table` | consulta | tabla | Los iconos que puede elegir un perfil: id y label_key. |
| `online.list(): table` | consulta | tabla | La lista de salas: state, error, error_key, total y las salas que cumplen el filtro (id, code, name, message, host_name, state, mode, mode_key, players, capacity, ping, ping_level, full, in_progress, joinable). |
| `online.modes(): table` | consulta | tabla | Los modos de juego: id, label_key, description_key, short_key, available y selected. |
| `online.room(): table?` | consulta | tabla | La sala en la que está el jugador, o nil: code, name, host, listed, phase, phase_key, mode, mode_key, capacity, error, error_key, detail, can_start, can_ready, ready, in_progress, open_to_join, coop_difficulty, coop_difficulty_key y members (name, icon, host, ready, local). |
| `online.error_key(code: string?): string` | consulta | texto | La clave de texto de un código de error; los códigos desconocidos dan online.error.unknown. |
| `online.notice_key(code: string?): string` | consulta | texto | La clave de texto de un código de aviso. |
| `online.open(): boolean` | acción | sí/no | Se abrieron las pantallas de salas. |
| `online.close(): boolean` | acción | sí/no | Se cerraron las pantallas de salas. |
| `online.refresh(): boolean` | acción | sí/no | Vuelve a pedir la lista. |
| `online.edit(field: string?): boolean, string?` | acción | sí/no | El campo de texto que recibe el teclado: filter, code, name o nil. |
| `online.set_filter(value: string): boolean, string?` | acción | sí/no | Reemplaza el texto de la búsqueda de salas. |
| `online.set_code(value: string): boolean, string?` | acción | sí/no | Reemplaza el texto del campo del código. |
| `online.host(public: boolean): boolean, string?` | acción | sí/no | Abre una sala: pública (en la lista) o privada (solo por código). |
| `online.join(room_id: string): boolean, string?` | acción | sí/no | Entra en una sala de la lista. |
| `online.join_by_code(code: string?): boolean, string?` | acción | sí/no | Entra en una sala con un código, o con el escrito. |
| `online.quick_match(): boolean` | acción | sí/no | Entra en la primera sala abierta jugable, o responde quick = none. |
| `online.set_mode(id: string): boolean, string?` | acción | sí/no | El anfitrión elige el modo de la sala. |
| `online.set_ready(ready: boolean): boolean, string?` | acción | sí/no | El invitado se marca como listo o no. |
| `online.start(): boolean` | acción | sí/no | El anfitrión empieza la partida. |
| `online.set_open_to_join(open: boolean): boolean, string?` | acción | sí/no | El anfitrión dice si su partida, una vez en marcha, admite jugadores nuevos o solo a los invitados que vuelven. |
| `online.set_coop_roam(roam: string): boolean, string?` | acción | sí/no | El anfitrión fija el recorrido de la sala antes de que empiece su partida: together o free. |
| `online.leave(): boolean` | acción | sí/no | Sale de la sala. |
| `online.set_name_draft(value: string): boolean, string?` | acción | sí/no | Reemplaza el nombre que se está escribiendo en la pantalla del perfil. |
| `online.save_name(): boolean` | acción | sí/no | Guarda el nombre escrito como el del perfil. |
| `online.set_icon(id: string): boolean, string?` | acción | sí/no | Cambia el icono del perfil. |
| `online.set_relay_only(on: boolean): boolean, string?` | acción | sí/no | Conecta las próximas salas solo por el relevo del servidor, o directamente cuando se puede. |
| `online.retry(): boolean` | acción | sí/no | Vuelve a pedir la última sala pedida, tras un fallo. |
| `online.dismiss(): boolean` | acción | sí/no | Borra el aviso, la respuesta de la partida rápida y una sala cerrada. |
| `online.set_sample(on: boolean): boolean, string?` | acción | sí/no | Cambia a las salas de muestra y vuelve. |
| `online.changed` | evento | tabla | Cambió la lista, la sala o el estado de las pantallas. Sale de `online.revision`. |
| `coop_open` | comando | — | Del lobby cooperativo: lo abre en una página nueva, sin alojar todavía. |
| `coop_connect` | comando | — | Del lobby cooperativo: entra en la sala cuyo código tiene la página de unirse. |
| `coop_close` | comando | — | Del lobby cooperativo: lo deja; un par conectado se queda para el paso de guardar. |

### `carer`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `poop_care.revision` | ajuste | número | Sube cada vez que cambian la puntuación, la bolsa o los logros. |
| `poop_care.on` | ajuste | sí/no | Si la limpieza de cacas está activada (la opción poop_cleanup). |
| `poop_care.kit` | ajuste | sí/no | Si el jugador tiene la bolsa y la pala. |
| `poop_care.prompt` | ajuste | texto | Qué hace aquí la tecla de acción: scoop junto a un montón, throw junto a un cubo, o vacío. |
| `poop_care.prompt_x` | ajuste | número | Dónde está el montón o el cubo del aviso, como fracción del ancho de la ventana, o -1. |
| `poop_care.prompt_y` | ajuste | número | Dónde está el montón o el cubo del aviso, como fracción del alto de la ventana, o -1. |
| `poop_care.hint` | ajuste | texto | Adónde apunta la pista de campo mientras no hay aviso: pile (el montón más cercano, mientras la bolsa tiene sitio), bin (el cubo más cercano, mientras la bolsa lleva alguno) o vacío. |
| `poop_care.hint_x` | ajuste | número | Dónde va la flecha de la pista, en un anillo alrededor del jugador, como fracción del ancho de la ventana, o -1. |
| `poop_care.hint_y` | ajuste | número | Dónde va la flecha de la pista como fracción del alto de la ventana, o -1. |
| `poop_care.hint_angle` | ajuste | número | La dirección de la pista en la ventana, en grados en sentido horario desde la derecha. |
| `poop_care.bag` | ajuste | número | Cuántos montones lleva ahora la bolsa. |
| `poop_care.capacity` | ajuste | número | Cuántos montones caben como mucho en la bolsa. |
| `poop_care.score` | ajuste | número | La puntuación de cuidador, nunca por debajo de 0. |
| `poop_care.level` | ajuste | texto | La clave de texto del nivel de cuidador. |
| `poop_care.level_index` | ajuste | número | El nivel de cuidador, de 0 (novato) a 4 (cuidador maestro). |
| `poop_care.level_from` | ajuste | número | La puntuación en la que empieza el nivel actual. |
| `poop_care.level_next` | ajuste | número | La puntuación en la que empieza el nivel siguiente, o -1 en el nivel más alto. |
| `poop_care.progress` | ajuste | número | Cuánto avanza la puntuación hacia el nivel siguiente, de 0 a 100. |
| `poop_care.title` | ajuste | sí/no | Si el jugador tiene el título de maestro. |
| `poop_care.popup` | ajuste | número | Los últimos puntos ganados (positivo) o perdidos (negativo). |
| `poop_care.popup_revision` | ajuste | número | Sube cada vez que se ganan o se pierden puntos. |
| `poop_care.achievement.count` | ajuste | número | Cuántos logros hay. |
| `poop_care.achievement.<n>.id` | ajuste | texto | El id del logro. |
| `poop_care.achievement.<n>.held` | ajuste | sí/no | Si el logro está desbloqueado. |
| `poop_care.achievement.<n>.partner` | ajuste | sí/no | Si es del propio compañero, de su vida actual. |
| `poop_care.achievement.<n>.progress` | ajuste | número | Por dónde va el contador de un logro que cuenta algo, como mucho su meta; -1 para uno sin contador. |
| `poop_care.achievement.<n>.goal` | ajuste | número | La cuenta que lo desbloquea (montones, bolsas vaciadas en File City, días limpios o los montones que dejó el compañero para Siempre limpio); -1 para uno sin contador. |
| `poop_care.achievement.<n>.reward.count` | ajuste | número | Cuántos objetos fijos tiene la recompensa del logro (0 sin recompensa). |
| `poop_care.achievement.<n>.reward.<i>.name` | ajuste | texto | La clave de texto de un objeto de la recompensa. |
| `poop_care.achievement.<n>.reward.<i>.count` | ajuste | número | Cuántos de ese objeto. |
| `poop_care.achievement.<n>.reward.gifts` | ajuste | número | Cuántos regalos sorpresa sortea la recompensa. |
| `poop_care.achievement.<n>.reward.bits` | ajuste | número | Los bits que la recompensa paga al jugador. |
| `poop_care.achievement.<n>.reward.happiness` | ajuste | número | La felicidad que la recompensa da al compañero. |
| `poop_care.legacy.count` | ajuste | número | Cuántos logros guardaron los compañeros anteriores. |
| `poop_care.legacy.<n>.species` | ajuste | texto | La clave de texto de la especie del compañero anterior. |
| `poop_care.legacy.<n>.life` | ajuste | número | Qué vida fue, desde 1. |
| `poop_care.legacy.<n>.id` | ajuste | texto | El id del logro. |
| `poop_care.streak` | ajuste | número | La racha limpia: los días seguidos sin ningún montón del compañero en el suelo. |
| `poop_care.streak_next` | ajuste | número | Los días del siguiente premio de racha, o -1 pasado el último. |
| `poop_care.next_reward.level` | ajuste | texto | La clave de texto del siguiente nivel de cuidador, cuyo premio dicen los demás, o vacía en el nivel más alto. |
| `poop_care.next_reward.count` | ajuste | número | Cuántos objetos fijos tiene el premio del siguiente nivel. |
| `poop_care.next_reward.<n>.name` | ajuste | texto | La clave de texto del objeto del premio. |
| `poop_care.next_reward.<n>.count` | ajuste | número | Cuántos de ese objeto. |
| `poop_care.next_reward.gifts` | ajuste | número | Cuántos regalos sorpresa sortea el premio (una carta que falta, un objeto de evolución o un objeto raro). |
| `poop_care.next_reward.bits` | ajuste | número | Los bits que el premio paga al jugador. |
| `poop_care.next_reward.happiness` | ajuste | número | La felicidad que el premio da al compañero. |
| `poop_care.next_reward.bag_size` | ajuste | número | El nuevo tamaño de la bolsa desde ese nivel, o 0 si no cambia. |
| `poop_care.next_reward.title` | ajuste | sí/no | Si ese nivel da el título de cuidador. |
| `poop_care.toast.shown` | ajuste | sí/no | Si se ve un aviso ahora. |
| `poop_care.toast.key` | ajuste | texto | La clave de texto del aviso. |
| `poop_care.toast.name` | ajuste | texto | La clave de texto que representa {name} en el aviso, o vacía. |
| `poop_care.toast.thing` | ajuste | texto | La clave de texto que representa {thing} en el aviso, o vacía. |
| `poop_care.toast.number` | ajuste | número | El {number} del aviso. |
| `poop_care.toast.revision` | ajuste | número | Sube cada vez que se muestra un aviso nuevo. |
| `carer.state(): table?` | consulta | tabla | La puntuación, el nivel y la bolsa, o nil mientras la limpieza de cacas está apagada: kit, prompt, prompt_x, prompt_y, hint, hint_x, hint_y, hint_angle, bag, capacity, score, level, level_key, level_from, next, progress, title, popup, popup_revision, streak y streak_next (-1 pasado el último premio de racha). |
| `carer.next_reward(): table?` | consulta | tabla | El premio del siguiente nivel, o nil en el nivel más alto: level_key, from, items (name_key y count cada uno), gifts, bits, happiness, bag_size y title. |
| `carer.notice(): table?` | consulta | tabla | El aviso que se ve ahora, o nil: key, name_key, thing_key y number. |
| `carer.achievements(): table` | consulta | tabla | Los logros en orden: id, name_key, description_key, held, partner, progress y goal (nil para uno sin contador), y reward (items, gifts, bits y happiness; nil sin recompensa). |
| `carer.legacy(): table` | consulta | tabla | Los logros que guardaron los compañeros anteriores: species_key, life, id y name_key. |
| `carer.changed` | evento | tabla | Cambiaron la puntuación, la bolsa o los logros. Sale de `poop_care.revision`. |
| `carer.notice` | evento | tabla | Se muestra un aviso nuevo. Sale de `poop_care.toast.revision`. |

### `main_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `title_landing` | comando | sí/no | Si el menú enseña su portada (la vista de pulsar inicio); se manda cada vez que se entra o se sale. |
| `play` | comando | — | Empieza una partida nueva: siguen las ranuras o los modos de juego. |
| `continue` | comando | — | Carga la última partida guardada. |
| `new_game_plus` | comando | — | Empieza una Nueva partida+ con el historial del guardado terminado más reciente: luego vienen las ranuras. |
| `erase` | comando | — | Abre las ranuras de guardado para borrar una. |
| `versus` | comando | — | Abre el versus en línea (desde el menú principal). |
| `title_options` | comando | — | Abre las opciones sobre el título. |
| `title_skin_picker` | comando | — | Pide el selector de aspecto sobre el título cuando se cierra la caja de idioma. |

### `save_slots`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `choose_slot` | comando | texto | La entrada de guardado que eligió el jugador, para empezar, cargar o borrar ahí. |
| `play_without_saving` | comando | sí/no | Empieza la partida nueva sin ranura de guardado. |
| `slots_back` | comando | sí/no | Deja las ranuras y vuelve al menú principal. |

### `new_game_mode`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `new_game_mode` | comando | texto | El id del modo de juego que eligió el jugador. |
| `new_game_mode_back` | comando | sí/no | Deja la lista de modos. |

### `new_game_rules`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `new_game_rules` | comando | tabla | Empieza con el conjunto de reglas que armó la página. |
| `new_game_rules_back` | comando | sí/no | Deja la página del conjunto de reglas. |

### `new_game_randomizer`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `new_game_randomizer` | comando | texto | Un paso en la página: toggle:&lt;rule&gt;, learn, paste, reseed y el resto de sus botones. |

### `sleep_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `sleep_only` | comando | — | Duerme sin guardar. |
| `sleep_and_save` | comando | — | Guarda y luego duerme. |
| `sleep_wake` | comando | — | Despierta al compañero mientras la caja espera a que pase la noche. |

### `save_machine`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `save_machine_choose` | comando | número | La fila que confirmó el jugador: una ranura de guardado, o una respuesta de la pregunta. |
| `save_machine_cancel` | comando | sí/no | Deja la máquina de guardar. |

### `egg_box`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `egg_box_move` | comando | número | El huevo al que se movió el cursor (desde 0). |
| `egg_box_choose` | comando | número | El huevo que eligió el jugador (desde 0). |
| `egg_box_closed` | comando | número | La caja terminó de cerrarse sobre el huevo elegido (desde 0). |

### `destination_choice`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `choose_destination` | comando | número o texto | El lugar al que eligió ir el jugador. |
| `stay_here` | comando | sí/no | Cierra la lista y se queda. |

### `fishing_bait`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `choose_bait` | comando | número o texto | El cebo que eligió el jugador. |
| `no_bait` | comando | sí/no | Pesca sin cebo. |

### `world_map`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `world_map_go_to` | comando | número | El id del lugar al que va el jugador. |
| `world_map_tool` | comando | texto | Una herramienta del mapa: zoom_in, zoom_out, home, filters, search, legend, goal, friend, enter, close_card o clear_goal. |
| `world_map_level` | comando | número | Acerca o aleja hasta un nivel: 0 el mundo, 1 la tierra, 2 la zona. |
| `world_map_filter` | comando | número | Pone o quita un filtro de la lista (desde 0). |
| `world_map_way` | comando | número | Enseña el camino a una de las salidas de la ficha (desde 0). |
| `world_map_result` | comando | número | Va a un resultado de la búsqueda (desde 0). |
| `world_map_player` | comando | número | Señala a otro jugador de la partida cooperativa, por su fila (desde 0). |
| `world_map_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `shop_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `shop_next` | comando | sí/no | Sigue con la charla del tendero. |
| `shop_choice` | comando | número | La respuesta que eligió el jugador a la pregunta del tendero (desde 0). |
| `shop_cursor` | comando | número | La fila de la lista en la que está el cursor; -1 si en ninguna. |
| `shop_pick` | comando | número | La fila de la lista que escogió el jugador. |
| `shop_amount` | comando | número | Cambia la cantidad en tantas unidades (-1 o 1). |
| `shop_amount_max` | comando | sí/no | Pone la cantidad más grande. |
| `shop_confirm` | comando | sí/no | Compra o vende la cantidad. |
| `shop_back` | comando | sí/no | Vuelve un paso: de la cantidad a la lista, de la lista a la charla. |

### `shop_haggle`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `shop_haggle_offer` | comando | número | El nivel de precio que ofrece el jugador. |
| `shop_haggle_talk` | comando | — | Convence al cliente con la charla. |
| `shop_haggle_dismiss` | comando | — | Despide al cliente. |

### `shop_job_rules`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `shop_job_rules_close` | comando | — | Cierra el panel de reglas. |

### `card_shop`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `card_shop_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `merit_shop`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `merit_shop_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `item_keeper`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `item_keeper_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `jukebox`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `jukebox_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `trade_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `trade_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `discard_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `discard_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `tournament_schedule`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `tournament_schedule_action` | comando | texto | Un botón que pulsó el jugador: up, down, left, right, confirm, cancel o menu; el juego mueve la pantalla. |

### `ds_settings`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `ds_select` | comando | — | Cierra el panel y pulsa el Select del mando. |

### `dev_menu`

| Nombre | Tipo | Valor | Qué es |
|---|---|---|---|
| `open_dev_menu` | comando | — | Cierra el panel de ajustes de la consola táctil y abre el menú de desarrollo sobre el juego. |
| `dev_menu_run` | comando | texto | Una línea de consola de las entradas propias del menú; el juego solo ejecuta esas, y solo mientras el menú está abierto sobre una partida. |
| `dev_menu_close` | comando | sí/no | Cierra el menú de desarrollo. |
| `dev_tools` | opción | sí/no | Las herramientas de desarrollo: el interruptor del menú oculto. |
| `free_exploration` | opción | sí/no | Exploración libre: el interruptor del menú oculto. |

<!-- /ui-api:generated -->
