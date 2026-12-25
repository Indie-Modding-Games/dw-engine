# Rutas de autotest

`packages/testing/autotest/` guarda las rutas: recorridos del juego escritos en YAML que `dwe-game --autotest <ruta.yaml>` juega
con los mismos eventos que un jugador (teclado, ratón o un mando virtual), así que pasan por el mapa de acciones, la UI
y el campo de verdad. No es un módulo de CMake: el ejecutor vive en `apps/game/src/autotest/` ([el ejecutor](#el-ejecutor)) y
las rutas necesitan el contenido extraído de un disco, así que no corren en la CI. Solo su lectura: los tests del juego
leen cada ruta de la carpeta (`AutotestRouteTests.cpp`).

- El formato de una ruta (cabecera, pasos y condiciones de `wait`): [formato de una
  ruta](../../guides/vertical-slice.md#formato-de-una-ruta).
- Qué comprueba cada ruta de la prueba vertical: [autotests](../../guides/vertical-slice.md#autotests).
- Correr muchas a la vez, en `en` y `es`: [el gate](../../guides/gate.md).

## Qué hay

| Rutas | Qué recorren |
|---|---|
| `route-keyboard`, `route-gamepad`, `route-mouse` y las de `mouse-*`, `walk-*`, `battle-*` | La entrada con cada dispositivo: andar, menús, combate y el tamaño de la ventana |
| `route-stage1` … `route-stage9` y sus variantes (`route-stage2-*`…) | Las etapas de la historia y el candado de historia de cada una ([story](../game/story.md)) |
| `route-full-*`, `route-canonical-stages` | La campaña encadenada y las etapas canónicas |
| `route-save-*`, `route-sleep-save` | Guardar y cargar, también al dormir ([guardar y cargar](../../architecture/save-and-load.md#6-rutas-y-tests)) |
| `route-bank*`, `route-bulk-*`, `route-feed-*`, `route-partner-*`, `route-status-extras` | Pantallas y sistemas sueltos: tiendas y guardián, cambios en lote, cuidado del compañero, ficha |
| `route-settings-*`, `route-options*`, `route-skin*`, `route-language`, `route-text-*`, `route-signs*`, `route-minimap*` | Opciones, aspectos de la UI, idioma, textos que caben y carteles |
| `route-evolve`, `route-evolve-warp`, `route-evolution-requirements`, `route-field-hud`, `route-free-exploration*`, `route-fade` | Evolución y sus requisitos, el HUD del campo, la exploración libre y los fundidos |
| `route-graphics-switch` | Cada ajuste y opción gráfica cambiados con un mapa en pantalla: cada fotograma debe pasar por el recordado antes ([comprobar un fotograma](../../architecture/render.md#comprobar-un-fotograma)) |
| `route-menu-stress` | El menú de juego abierto y cerrado cientos de veces: sobre una casilla de paso, con pulsaciones durante los fotogramas de su caja, con el compañero moviéndose, en la página del jugador y en la escala de UI más pequeña y la más grande |
| `route-mod-*`, `route-hidden-*`, `route-dev-assets` | Paquetes de mods, contenido oculto y assets de desarrollo |
| `training/route-training-<mapa>-<curso>.yaml` | Una sesión entera de cada curso de cada gimnasio, con `expect_range` sobre los ajustes `gym.session.*` ([comprobar el entrenamiento](../../guides/check-training.md)) |

Una ruta nueva entra sola en el nivel `daily` del gate (todas las `route-*.yaml` de la carpeta, sin las de
`training/` ni las vistas previas manuales de `preview/`).

## Convenciones

- El nombre es `route-<tema>.yaml` y `name:` es el prefijo de sus capturas.
- Un comentario al principio dice qué comprueba, qué función del original sigue y con qué opciones se arranca
  (`--start <mapa> --new-game --seed 1`...): la ruta no las lleva dentro.
- Una ruta comprueba con pasos `expect_*` (`expect_setting`, `expect_range`, `expect_change`, `expect_clear`,
  `expect_text_fits`, `expect_frame`), no solo con capturas: una captura no falla sola.
- `remember_frame: <nombre>` guarda el siguiente fotograma; `expect_frame: {like: <nombre>, layout, detail, timeout}`
  espera hasta que un fotograma pase por él ([comprobar un fotograma](../../architecture/render.md#comprobar-un-fotograma)).
- `show: <documento>` muestra un documento de la UI que no tiene entrada en esta plataforma (la barra del editor del
  diseño táctil en escritorio), para que una hoja de skins lo capture.
- Lo que el juego echa a suertes va en pasos `when` o `script_if`, para que la ruta pase con cualquier tirada.
- Una ruta que nace de un reporte F12 lleva su partida (`load_save:`, relativa a la ruta).
- Una ruta puede empezar con unos ajustes dados (`settings:`, un settings.yaml relativo a la ruta), que se leen y
  nunca se escriben; sin él la partida usa los valores por defecto y nunca toca los ajustes del jugador. Esos
  archivos van en `packages/testing/autotest_settings/`: todo YAML dentro de `autotest/` es una ruta.
- El código de salida es 0 si todo pasa, 2 si pasa pero se saltaron pasos `walk_to` o `wait`, y 1 si falla.

## Correr una

```sh
packages/tooling/dev.sh run --content <carpeta extraída> --lang es --autotest packages/testing/autotest/route-keyboard.yaml \
    --shots <carpeta de capturas>
packages/tooling/dev.sh training-check --content <carpeta extraída>   # las de training/, sin ventana, con su resumen
```

## El ejecutor

`apps/game/src/autotest/` guarda el conductor, un archivo por parte, y `steps/` un archivo por familia de pasos.

- `Autotest.hpp`: lo que el juego llama en cada frame (`frame`, `feedTick`, `verdict`) y cómo arranca la ruta
  (`RouteStart.hpp`); `AutotestHost.hpp` es lo que lee y maneja.
- `AutotestRoute.hpp`: la ruta como datos; `RouteParser.cpp`, `StepParser.cpp` y `StepReaders.cpp` leen su YAML.
- `Conditions.cpp`: los ajustes que lee una ruta y las condiciones de `wait`.
- `Controls.cpp`, `ActionQueue.cpp`, `VirtualGamepad.cpp` y `HoldSchedule.cpp`: el teclado, el ratón y el mando virtual,
  en cola por tick de lógica.
- `RunLog.cpp`: el resultado, el resumen y el código de salida.
- `steps/`: `WalkSteps`, `MouseSteps`, `MenuSteps`, `WindowSteps`, `WaitSteps`, `CheckSteps` y `ControlSteps`, cada uno
  con una función por paso sobre un `StepContext` (el frame, el progreso del paso y las partes que comparte la corrida).

```mermaid
graph LR
  Game[bucle del juego] -->|frame, feedTick| Autotest
  Autotest --> RouteParser --> StepParser --> StepReaders
  Autotest -->|StepContext| Steps[steps/*Steps]
  Steps --> Conditions
  Steps --> Controls --> ActionQueue
  Controls --> VirtualGamepad
  Steps --> RunLog
```

