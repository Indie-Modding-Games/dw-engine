# Reglas de dependencias

Las capas de la [visión general](overview.md) solo se usan hacia abajo. Estas reglas son las que mantienen el motor
modificable a largo plazo: si se rompen, cambiar una pieza obliga a tocar muchas otras.

## Reglas

1. **Las dependencias solo bajan.** Una capa usa las de abajo, nunca las de arriba ni ninguna en ciclo.
2. **El runtime nunca depende de `formats`.** Solo `apps/dwx` lo usa. Así ninguna limitación de PS1 (IDs fijos,
   tamaños de tabla, paletas) llega al juego.
3. **`packages/game/*` no conoce Vulkan ni SDL.** Pide cosas a `render`, `audio`, `input`, `ui` o `scene` a través de sus APIs públicas.
4. **Los módulos de `packages/game/` no se usan entre sí directamente.** Se comunican por eventos de `scene` o a través de
   interfaces declaradas en el módulo que las necesita. Así `battle` no se rompe cuando cambia `partner`.
   Lo que comparten todos (el ruleset, sus estrategias y el reloj de juego) está en el servicio `ruleset`
   ([rulesets](rulesets.md)). El único sitio que los junta es la librería de app `packages/session`
   ([página del módulo](../modules/apps/session.md)): la partida, que el juego y `dwe-sim` usan igual.
5. **Lua solo ve lo que `script` expone.** La API de Lua es un contrato versionado con semver: los cambios
   incompatibles suben la versión mayor.
6. **Solo se incluyen headers exportados**: los de la raíz del `src/` de un paquete, por nombre (`<BattleJoining.hpp>`,
   ver [módulos](modules.md#exports)). Nunca las carpetas de subsistema ni los `tests/` de otro paquete.

## Reglas de carpeta

La carpeta de un módulo también limita lo que puede usar ([estructura del repositorio](repository-layout.md)):

- **`packages/engine/` solo usa el motor.** Sus módulos están en las capas `core`, base, sistemas o servicios y
  solo dependen de otros módulos de `packages/engine/`. El motor no sabe nada del juego ni de las librerías de las
  apps.
- **`packages/game/` es la capa de juego.** Todos sus módulos se declaran con `LAYER game`.
- **`packages/features/` es la capa de features.** Todos sus módulos se declaran con `LAYER features`: la capa de
  aplicación de cada feature sobre su módulo de juego ([reglas de módulos](modules.md#layers)).
- **Ningún paquete depende de `apps/`.** Lo que está en `packages/` no puede usar un módulo declarado en `apps/`;
  las apps sí usan los paquetes. Si dos apps necesitan el mismo código, ese código es un paquete.
- **`vendors/` no es una capa.** Solo tiene envoltorios de build de librerías externas (la librería
  `dwe_cgltf`); cualquier módulo puede enlazarlas como enlaza una librería de vcpkg, sin estas reglas.

## Qué puede usar cada capa

| Capa | Puede depender de |
|---|---|
| `core` | La librería estándar y dependencias de terceros básicas |
| `platform`, `rhi`, `net` | `core` |
| `render`, `audio`, `input`, `input_keyboard_mouse`, `input_gamepad`, `input_touch`, `assets`, `localization`, `animation`, `scene`, `signs`, `video` | Capas base, `core` y otros sistemas, sin ciclos (`animation`, `audio`, `render`, `localization`, `signs` y `video` usan `assets`; `input` usa `input_keyboard_mouse` e `input_gamepad`, que solo usan `platform` y `core`; `input_touch` usa `input`) |
| `script`, `ui`, `debug`, `ruleset` | Sistemas, base y `core` |
| `packages/game/*` | Servicios, sistemas, `net` y `core`; **no** `rhi` ni `platform` |
| `packages/session` | `packages/game/*`, servicios, sistemas, `net` y `core`; **no** `rhi`, `platform` ni `render` (corre sin ventana en `dwe-sim` y en los tests) |
| `packages/screens` | `packages/session`, `packages/game/*`, `ui`, `ruleset`, `localization`, `assets` y `core`; **no** `rhi`, `platform` ni `render` (los modelos de vista de las pantallas, probados sin ventana) |
| `apps/game` | Todo excepto `formats` |
| `packages/content` | `assets`, `platform` y `core` (`platform` para la carpeta de datos del usuario y para ejecutar `dwx`) |
| `apps/dwx` | `formats`, `assets` y `core` |
| `formats` | `core` |

Como `packages/content` usa `platform`, `dwe-sim` enlaza `platform` (y con él SDL3) a través de `packages/content`, aunque
sigue sin abrir ventanas. Los tests de `apps/dwx` enlazan además `platform`, solo para ejecutar `dwx` como lo hace el
juego (`platform::runProcess`); el programa `dwx` no lo enlaza.

## Cómo se hace cumplir

- `dwe_add_module(<nombre> DEPS ...)` declara las dependencias permitidas. CMake no deja incluir los headers de un
  módulo no declarado.
- Al configurar, `packages/tooling/cmake/DweModule.cmake` comprueba cada dependencia contra las capas y falla si aparece una flecha
  prohibida: hacia arriba (las capas son `core`, `base`, `systems`, `services`, `game`, `session`, `presentation`,
  `features` y `apps`), entre dos módulos de `packages/game/`, hacia un módulo que la capa no puede usar (`rhi` y
  `platform` desde `game`, `session`, `presentation` y `features`, `render` desde `session` y `presentation`, el marco
  de módulos desde `game`), hacia `formats` desde otro módulo que no sea `dwx`, o un enlace a SDL desde un módulo que
  no sea `platform`.
  También comprueba las [reglas de carpeta](#reglas-de-carpeta): sabe en qué grupo está cada módulo (motor, juego,
  paquete o app) por la carpeta donde se declara. La CI configura en cada pull request, así que también falla allí.
- `packages/tooling/packages.py` lee las mismas dependencias de los `CMakeLists.txt` para que `packages/tooling/dev.sh` sepa qué
  compilar y probar con `--filter` y `--affected`.
- `packages/tooling/ci/module_lint.py` revisa las mismas reglas en cada `#include` ([reglas de módulos](modules.md#the-lint)),
  así que un header al que se llega por las dependencias de otro módulo no se salta.
- Una excepción a estas reglas necesita un ADR.
