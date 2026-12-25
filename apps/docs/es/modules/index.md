# Módulos

Cada módulo del repositorio tiene aquí su página: qué hace, su API pública y cómo se usa. La página vive en
`apps/docs/modules/<grupo>/<módulo>.md` y se actualiza en el mismo PR que cambia el módulo; el README de la carpeta del
módulo es corto y enlaza a ella. Las páginas conservan su dirección aunque el código se movió a `packages/` y `apps/`
(las de session, screens y content siguen en `modules/apps/` y las de beta-gateway y versus-signal en `modules/services/`). Las
capas y lo que puede usar cada una están en las [reglas de dependencias](../architecture/dependency-rules.md); la forma de un paquete, en la
[estructura del repositorio](../architecture/repository-layout.md#forma-de-un-paquete).

## Motor (`packages/engine/`)

| Módulo | Qué hace |
|---|---|
| [core](engine/core.md) | `Result` y errores sin excepciones, log, mensajes, YAML, JSON Schema y matemáticas |
| [platform](engine/platform.md) | Ventana, eventos y mandos sobre SDL3, y ejecutar otros programas |
| [rhi](engine/rhi.md) | El único módulo que habla con Vulkan 1.3 |
| [render](engine/render.md) | El render del juego encima de `rhi` |
| [audio](engine/audio.md) | La salida de sonido, el mezclador, las voces y los volúmenes |
| [input](engine/input.md) | Entrada por acciones, nunca por teclas o botones |
| [input_keyboard_mouse](engine/input_keyboard_mouse.md) | Teclado y ratón: teclas y botones pulsados, el puntero |
| [input_gamepad](engine/input_gamepad.md) | Mandos: mandos conectados, lo que tienen pulsado, la tabla de familias |
| [input_touch](engine/input_touch.md) | La pantalla táctil: controles táctiles, desplazamiento con inercia, el gesto del reporte, el formato DS |
| [assets](engine/assets.md) | Contenido por paquetes, ids estables y tablas compuestas |
| [animation](engine/animation.md) | Muestreo y mezcla de las animaciones de los modelos |
| [scene](engine/scene.md) | Entidades y componentes con EnTT |
| [script](engine/script.md) | Lua 5.5 con sol2 y la API versionada y aislada de los mods |
| [ui](engine/ui.md) | La UI con RmlUi, con su lógica en Lua |
| [localization](engine/localization.md) | Los textos que ve el jugador en su idioma |
| [signs](engine/signs.md) | Los carteles pintados en los mapas, escritos otra vez en el idioma del jugador |
| [video](engine/video.md) | Las películas: leer el vídeo frame a frame y dar la imagen de cada momento |
| [ruleset](engine/ruleset.md) | El formato de ruleset, las estrategias por nombre y el reloj de juego |
| [debug](engine/debug.md) | Consola y paneles de desarrollo con Dear ImGui |
| [net](engine/net.md) | Red entre dos máquinas: WebRTC con un carril fiable y otro sin garantías, lockstep y el cliente de señalización |

## Juego (`packages/game/`)

| Módulo | Qué hace |
|---|---|
| [partner](game/partner.md) | El cuidado del partner: necesidades, vida, muerte y renacer, entrenamiento |
| [evolution](game/evolution.md) | Cuándo y a qué forma evoluciona el partner |
| [battle](game/battle.md) | Las reglas del combate como simulación determinista |
| [field](game/field.md) | El campo: movimiento, colisión, disparadores, warps y seguimiento |
| [inventory](game/inventory.md) | La bolsa, el dinero, el uso de objetos y las tiendas |
| [fishing](game/fishing.md) | La pesca: la caña, el corcho, el sedal y los peces del agua |
| [weather](game/weather.md) | El clima del campo y las estaciones (mejoras, opciones «Clima» y «Estaciones»): reglas por zona, semilla propia, fundidos |
| [ambience](game/ambience.md) | El sonido de naturaleza de los mapas (añadido, opción «Volumen de naturaleza»): fondos por hora, fuentes por distancia y lado, animales |
| [gym](game/gym.md) | El gimnasio del pueblo: la coreografía de los cursos y la cuenta de las ganancias |
| [tournament](game/tournament.md) | Los torneos de la arena: rivales, cuadro, rivales generados y victorias |
| [curling](game/curling.md) | El juego de las piedras sobre el hielo: deslizamiento, choques, puntos y el rival |
| [shop_job](game/shop_job.md) | El trabajo en la tienda del cañón mejorado (opción): la fila de clientes, el regateo y las pagas |
| [card_duel](game/card_duel.md) | Las reglas del duelo de cartas: turnos, batalla, evolución, puntos, el lenguaje de efectos y el rival de la computadora |
| [card_market](game/card_market.md) | Las tiendas de cartas por sobres: qué traen, la tirada y su suerte, las tiendas, las copias de más y la colección |
| [world_chart](game/world_chart.md) | El mapa del mundo sin su pantalla: lugares, caminos, lo conocido, la cámara, los nombres y las rutas |
| [versus](game/versus.md) | El versus en línea: identidad, serie, alineaciones y resultados entre dos máquinas en lockstep |
| [story](game/story.md) | El estado de la historia y el runtime de los scripts de eventos |
| [save](game/save.md) | Partidas guardadas versionadas, ranuras y autoguardado |
| [modes](game/modes.md) | Los modos de juego: el manifiesto `mode.yaml` y el catálogo de los paquetes |
| [randomizer](game/randomizer.md) | El aleatorizador con semilla de una partida nueva: sus opciones, semillas y códigos de partida |

## Librerías compartidas (`packages/`)

| Módulo | Qué hace |
|---|---|
| [session](apps/session.md) | La partida: el único sitio que junta los sistemas de `packages/game/` |
| [screens](apps/screens.md) | Los modelos de vista de las pantallas, sin reglas |
| [content](apps/content.md) | Cómo montan los paquetes las aplicaciones |
| [formats](formats.md) | Lectores de los formatos del original; solo los usa `dwx` |

## Aplicaciones (`apps/`)

| Aplicación | Qué hace |
|---|---|
| [game](apps/game.md) | `dwe-game`, el ejecutable del juego |
| [dwx](apps/dwx.md) | La herramienta de assets: extraer, validar, cocinar y empaquetar |
| [sim](apps/sim.md) | `dwe-sim`: simulaciones de balance sin gráficos |
| [launcher](apps/launcher.md) | Cómo las versiones distribuyen el lanzador junto al juego (el lanzador vive en dw-launcher) |

### Movidos a sus propios repositorios

| Repositorio | Qué contiene |
|---|---|
| [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper) | `dwe-mapper`, el editor de mapas, y su servidor MCP ([resumen](apps/mapper.md)) |
| [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher) | El lanzador y la [pasarela de la beta](services/beta-gateway.md) |
| [dw-signal](https://github.com/Indie-Modding-Games/dw-signal) | El [servidor de señalización](services/versus-signal.md) del versus en línea y de las salas cooperativas |
| [dw-studio](https://github.com/Indie-Modding-Games/dw-studio) | [DWE Studio](apps/studio.md), archivado |

## Otros

| Módulo | Qué hace |
|---|---|
| [content/extra-species-animations](content/extra-species-animations.md) | Inventario de los clips de compañero de las especies que añaden los conjuntos de reglas, y cómo se rellena cada hueco |
| [shaders](shaders.md) | Módulos de Slang compartidos por los shaders del motor (`packages/engine/rhi/shaders/`) |
| [packages/testing/support](tests/support.md) | Lo que comparten los tests de todos los módulos |
| [packages/testing/mods](tests/mods.md) | Paquetes sintéticos con los que los tests comprueban los mods |
| [packages/testing/autotest](tests/autotest.md) | Las rutas que juegan el juego de verdad con teclado, ratón o mando |
