# Composición

Cómo se construyen y se unen las features del juego (plan D1). Cada feature es un paquete que se construye con lo que
necesita; un único archivo escrito a mano, la raíz de composición, las crea en orden y las conecta. No hay grafo de
módulos con plantillas ni contenedor de inyección: leer `apps/game/src/Composition.cpp` de arriba abajo es leer cómo se
conecta el juego.

```mermaid
graph TD
  Composition[apps/game: Composition] -->|create Deps| Feature[packages/features/*: XFeature]
  Composition --> Router[routing: CommandRouter]
  Composition --> Modules[modules: EventBus, TickScheduler, ScreenStack, DynamicRegistry, LoadReport]
  Feature -->|addRoutes| Router
  Feature -->|implementa| Port[XPort]
  Port -.->|ausente| Null[XPort::Null]
  Session[session: SessionSystem] --> Lifecycle[apps/game: SessionLifecycle] --> Modules
  Composition --> SessionFeatures[apps/game: SessionFeatures] -->|una partida| Feature
```

## Features {#features}

Una feature vive en `packages/features/<nombre>/` (capa `features`, objetivo de CMake `<nombre>_feature`), con la
estructura de paquete de las [reglas de módulos](modules.md#folders): cabeceras públicas en la raíz de `src/`, el resto
en subcarpetas simples, tests en `tests/`. El transporte en pájaro (`packages/features/bird_transport`) es la
referencia:

| Pieza | Qué es |
|---|---|
| `BirdTransportDeps.hpp` | Lo que la feature necesita: referencias para lo obligatorio, `OptionalPort` para lo demás |
| `BirdTransportPort.hpp` | Lo que el resto del código le pide, con su objeto `Null` |
| `BirdTransportFeature.hpp` | `create(Deps)`, `addRoutes(router)`; implementa el puerto |
| `talk/` | Las reglas de la conversación (el servicio), sin UI |
| `screen/` | El presentador (ajustes para el documento) y el controlador (su tabla de rutas) |

La convención:

- `static std::unique_ptr<XFeature> create(XDeps deps)` construye la feature; nunca busca un global.
- La feature es dueña de sus partes y solo expone su puerto y, si recibe comandos de la UI, `addRoutes`.
- El código de fuera guarda el puerto (`XPort&` u `OptionalPort<XPort>`), nunca la clase concreta de la feature.

## Vida de la raíz {#lifetime-of-the-root}

La app construye un solo `Composition` por ejecución (`Composition::create({.ui})` en `run/AppGame.cpp`); el
planificador del bucle, la pila de pantallas y el router de comandos viven lo que vive la app. Las features de una
partida (hoy el transporte del pájaro) arrancan con ella en `SessionFeatures` (`composition.session()`): `PlaySession` llama a
`start(SessionDeps)` con la sesión y los proveedores de la partida, suma las rutas de los controladores que posee con
`add(controller)` (sus pantallas de menú con `addScreenRoutes(composition.session(), ...)`) y llama a `end()` antes de irse, que saca esas rutas del router (`CommandRouter::remove`) y deja los
puertos en sus objetos nulos. Una partida nueva las arranca otra vez; la raíz nunca se
reconstruye. Las features de cooperativo, versus y en línea se registran en `Composition::addLinkFeatures`, sobre
`OptionalPort`s con objetos nulos.

## Deps {#deps}

`XDeps` es un struct con inicializadores designados. Una dependencia **obligatoria** es una referencia: la raíz no puede
construir la feature sin ella. Una **opcional** es `modules::OptionalPort<Port, Null>`: el puerto que da otra feature o
un objeto nulo que no hace nada (`Port::Null` salvo que se nombre otro). `OptionalPort::of(puntero)` elige uno u otro y
`present()` dice cuál.

```cpp
struct BirdTransportDeps {
  using Sound = modules::OptionalPort<SoundPort, SilentSound>;
  session::BirdTransport& transport;
  ui::Ui& ui;
  const session::GameSession& session;
  Sound sound{};
};
```

Si falta una dependencia obligatoria, la raíz no construye la feature: escribe el motivo en el `LoadReport` y le da al
resto del juego el objeto nulo del puerto. El test «Composición» (`apps/game/tests/CompositionTests.cpp`) construye la
raíz con todas las piezas opcionales ausentes y comprueba que el juego arranca igual, cada feature con su objeto nulo.

## Rutas {#routes}

Un documento de UI envía comandos por nombre (`ui.send(commands.BirdAction, "confirm")`). Un controlador declara cuáles
recibe en una tabla `constexpr` a su lado:

```cpp
static constexpr auto routes() {
  return std::tuple{
      routing::on<CommandId::BirdAction>(&BirdTransportController::act,
                                         routing::when<&BirdTransportController::talking>,
                                         routing::as<routing::MenuActions>),
      routing::hold<CommandId::OpenMenu>(routing::when<&BirdTransportController::talking>)};
}
```

- `on<Id>(handler, when<>, as<>)`: el manejador de un comando, el predicado que le deja actuar ahora y la conversión del
  valor de la UI al argumento del manejador. Un valor que no se convierte es `Invalid` y se consume.
- `hold<Id>(when<>)`: se traga un comando mientras el predicado se cumple (el pájaro retiene `open_menu` mientras
  habla). Las retenciones van antes que los manejadores.
- `CommandRouter::add(controlador)` rechaza un segundo manejador para el mismo comando, así que cada comando tiene como
  mucho uno. `dispatch` da un `RouteOutcome` (`Unrouted`, `Refused`, `Invalid`, `Held`, `Handled`); `route` dice si el
  comando quedó atendido.
- Un `RouteTrace` ve cada comando despachado, para el autotest y el oráculo.

La sala cooperativa y las salas en línea (`CoopRooms`), el juego cooperativo (`CoopPlaySync`) y el versus
(`VersusLink`) están detrás de un `CommandPort`: un `ForwardingController` de `GameplayRoutes` lleva sus comandos al
puerto. Cada parte detrás de un puerto guarda su propia tabla de rutas (`CoopTrades`, `CoopDuels`, `GuestBattleCommands`,
`CoopLobbyCommands`, `CoopRoomCommands`, `VersusLink`) y el puerto la corre con `routeTakes`, `routeCommand` o
`routeToFirst` (`apps/game/src/routes/RouteRun.hpp`): primero las retenciones, luego el manejador que su `when<>` deja.
Los comandos del propio combate van por `BattleController` (primero el puerto de un combate cooperativo observado, si no
las órdenes de la pantalla de combate). Ninguna parte lee el nombre de un comando.

`CommandDispatch` (`apps/game/src/loop`) da cada comando al router de comandos, dentro y fuera de una partida, luego al
router de opciones (tras la barrera de las opciones que fija el modo de la partida, `PlaySession::refusesFixedOption`) y,
sin partida, al menú de desarrollador del título (con su propio router); lo que ninguno toma se registra como no atendido.
El test «Contrato de UI contra rutas» comprueba que cada `CommandId` tiene exactamente un manejador: una
ruta o uno de los nombres que aún atiende la cadena antigua. Esa lista pendiente (`ChainCommands` en
`apps/game/tests/CompositionTests.cpp`) hace fallar el test en cuanto uno de sus nombres recibe una ruta, así que solo se
acorta a medida que se mueven pantallas; está vacía desde A1.

## Contrato {#contract}

`packages/content/packs/ui/contract.yaml` lista, en orden, un archivo por pantalla (`contract/<pantalla>.yaml`) con lo
que el juego ofrece a los documentos de la UI: ajustes, opciones, comandos, reportes, argumentos, consultas y acciones.
Al compilar, `packages/tooling/codegen/ui_contract.py` (solo la biblioteca estándar de Python) genera:

| Salida | Dónde | Qué |
|---|---|---|
| `CommandId.hpp` | árbol de build, paquete `ui_contract` | `enum class CommandId`, `CommandNames`, `commandName`, `commandIdOf` |
| `OptionId.hpp` | árbol de build, paquete `ui_contract` | `enum class OptionId`, `OptionNames`, `optionName`, `optionIdOf` |
| `UiContractTable.cpp` | árbol de build, paquete `ui_contract` | `contract::gameUiContract()`: la API Lua del motor y las entradas del juego |
| `commands.lua` | `packs/game/ui/api/commands.lua` (en git) | `commands.BirdAction = "bird_action"` y `option_ids.Vsync = "vsync"`, ... para los documentos |

Un test comprueba que el `commands.lua` del repositorio es el que genera el YAML (`ui_contract.py lua --check`); la
página de la API `modding/ui-api.md` y sus gemelos JSON y Lua se comprueban contra `gameUiContract()`. Para añadir un
comando o una opción: añade la entrada al YAML de la pantalla, ejecuta
`python3 -B packages/tooling/codegen/ui_contract.py lua` y dale una ruta. `CommandId` lleva solo los comandos; una
opción conserva su nombre también como ajuste, así que el juego la compara mediante `OptionId`.
Las opciones tienen su propio router sobre `OptionNames` (`Composition::options()`), con las mismas tablas de rutas por
`OptionId`. Durante toda la ejecución sus controladores son los grupos de opciones (`core/settings/SceneOptions`, `SoundOptions`,
`GameRuleOptions`, `CoopOptions`), los interruptores propios de la UI (`UiToggleOptions`), las opciones de pantalla
(`DisplayOptions`: idioma, minimapa, ventana, escala, letra, piel) y los complementos de UI (`UiAddonChanger`:
`ui_addon`, `ui_plugins`). Las opciones que solo aplica una partida tienen dos dueños que nunca coinciden:
`PlaySettingRoutes` mientras corre una partida (`SessionFeatures::addOptions`, con el interruptor de la exploración
libre) y, mientras no corre ninguna, `TitleToggleOptions`, que las guarda en los ajustes para la siguiente
(`SessionFeatures::addIdleOptions`: el inicio de una partida lo saca del router y su final lo vuelve a poner). El
autoguardado tiene un dueño en ambos estados, `GameRuleOptions`, que además avisa a la partida en curso. Los
manejadores llaman a los métodos tipados de los cambiadores (`GraphicsChanger::change`, `VolumeChanger::changeMusic`,
`UiAddonChanger::changeUi`...); ningún cambiador lee un `UiCommand`. El test «every option of the UI contract has one
handler, in a game and with none» lee las tablas de ambos estados; `UnroutedOptions` listaría una excepción deliberada
(hoy ninguna).

## Tick y eventos {#tick-and-events}

`modules::TickScheduler` ejecuta en cada tick fases fijas en este orden: `Input`, `Network`, `Simulation`, `Events`,
`Present` (la última en `present()`). Las features que implementan `FeatureLifecycle` reciben `onTick(fase)` en el
orden en que la raíz las añadió, además de `onNewGame`, `onLoad` y `onShutdown`.

`modules::EventBus` lleva eventos de dominio tipados: `publish<E>(evento)` lo encola y `subscribe<E>(handler)` registra
`handler.onEvent(const E&)`; `unsubscribe(handler)` saca un handler de todas las colas antes de que muera. El scheduler
descarga el bus al final de cada fase, así un evento publicado en una fase se atiende antes de que empiece la siguiente;
el bucle también lo descarga antes de la actualización del frame, que entrega lo que publicó el despacho de comandos en
el mismo frame, y `FrameUpdate` lo descarga otra vez justo después del update de la partida, así lo que publicó ese
update (`GameEnded`) se atiende en ese frame. La entrega va por lotes, una cola por tipo y reutilizando sus buffers, así que publicar no reserva
memoria por evento cuando la cola ya creció. Un evento publicado durante la entrega entra en la misma descarga; un tope
(`MaxEventsPerDrain`) corta un bucle de eventos y descarta el resto con un error en el log.

Los eventos que antes eran sondeos `take*()` entre features viven junto a quien los publica (`play/PlayEvents.hpp`:
`PartnerSceneEnded` (también la llegada del jefe), `BattleEnded`, `GameEnded`, `GameExitChosen`, `StoryBattleHeld`,
`StoryBattleHanded`, `StoryLockNoticed`, `SaveMachineClosed`). El suscriptor guarda su propia bandera y
la lee en el mismo punto donde corría el sondeo viejo, así el orden dentro del frame no cambia; el aviso del candado de
la historia sale cuando el bus se vacía tras el tick que cambió de mapa, aún antes del update de ese frame.

`SessionLifecycle` (`apps/game`) es el `session::SessionSystem` que pasa la partida nueva y la carga de la sesión al
scheduler, así las features ven el ciclo de vida de la sesión sin que la sesión las conozca.

## Pantallas y registro en tiempo de ejecución {#screens-and-the-run-time-registry}

`modules::ScreenStack` guarda las `FeatureScreen` abiertas; la de arriba recibe la entrada. `modules::DynamicRegistry`
es el único registro que se llena en tiempo de ejecución, y solo desde mods de Lua y addons de UI (entradas por tipo e
id, que se quitan por dueño): las features propias del juego se conectan en `Composition.cpp`, nunca se registran.

## La ejecución y su bucle {#the-run-and-its-loop}

`App::run` (`apps/game/src/App.cpp`) es la ejecución del juego. Abre `AppCore` (la plataforma y el sonido, las
herramientas de la ejecución, los ajustes del jugador, `PlatformShell` con la ventana, la GPU y el contenido, las
figuras de los menús, las películas y `UiShell`), construye `AppGame` encima (entrada y scripts, el título, el flujo de
la partida, los enlaces de co-op y versus, las opciones, los flujos de película y de partida nueva y los arranques entre
ellos), arranca la primera pantalla y ejecuta `AppLoop`. Todo se crea en ese orden y se cierra en el inverso.

```mermaid
graph LR
  Pump[EventPump] --> Timing[FrameTiming] --> Ticks[TickScheduler: MenuTick, LinkTick, PlayStep]
  Ticks --> Dispatch[CommandDispatch] --> Update[FrameUpdate] --> UiFrame --> Presenter[FramePresenter] --> Pacer[FramePacer]
```

En cada fotograma: `EventPump` toma la ruta del autotest, el canal de control y los eventos de la ventana;
`FrameTiming` convierte el tiempo del fotograma en ticks; cada tick ejecuta el scheduler, donde `MenuTick` (Input)
atiende los menús y la pausa, `LinkTick` (Network) los enlaces de versus y co-op, y `PlayStep` (Simulation) el paso
propio de la partida. Una etapa que se queda con el tick entero (una película, las preguntas del comienzo, la pausa)
marca `FrameState::tickHeld` y las siguientes lo saltan. La película y las preguntas del comienzo son `FeatureScreen`
en la `ScreenStack`. Tras los ticks, `CommandDispatch` reparte los comandos de la UI a sus dueños, y luego
`FrameUpdate`, `UiFrame`, `FramePresenter` y `FramePacer` actualizan, dibujan y marcan el ritmo del fotograma. El canal
de control de depuración es `remote/ControlLink`.

## Estado {#status}

El transporte en pájaro es la primera feature sobre este marco. El bucle de la ejecución corre sobre el scheduler de
ticks y la pila de pantallas; `PlaySession` aún lleva las demás pantallas de la partida hasta que la fase A1 las mueva
a carpetas de feature.
