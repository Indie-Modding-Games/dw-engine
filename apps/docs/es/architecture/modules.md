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
| `apps` | `apps/*`, `packages/content` | Los programas; `apps/game` es una raíz de composición delgada que arma las features y las corre | |

Qué hacer cuando una regla te frena:

- Un módulo de juego que necesita la ventana, la GPU o un dispositivo declara un puerto (una interfaz en su
  `include/`) y la capa de arriba lo llena.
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

Lo que exporta un módulo son los headers de su carpeta `include/` (`include/dwe/<módulo>/` o
`include/dwe/game/<sistema>/`). Otro módulo solo incluye esos, y lista el módulo en sus `DEPS`:

```
error: packages/game/battle/src/battle_controller.cpp:3 includes packages/game/field/src/field_scene.hpp
  A module only uses what another exports in its include/ folder. Ask field for what you need through a header in
  its include/dwe/, and list field in the DEPS of battle. See apps/docs/architecture/modules.md#exports
```

- Nunca incluyas el `src/` ni los `tests/` de otro módulo desde código de producción.
- Los tests pueden compartir los fixtures de test de otro módulo (`packages/game/<sistema>/tests/fixture.hpp`), nunca
  su `src/`.
- Los módulos de juego no se usan entre sí, ni siquiera sus exports: declara la interfaz que necesitas en tu módulo y
  deja que `session` (más adelante, la feature) los una.
- Las features se usan entre sí solo por los puertos que una feature exporta en su `include/`; exporta puertos chicos
  (`FieldQueries`, `BattleStarter`), nunca la clase entera.

## Plataforma {#platform}

Solo `platform` incluye o enlaza SDL. Todo lo demás usa la API del módulo `platform` (`dwe/platform/...`); lo que falte
se le agrega. Los archivos que incluían SDL antes de la regla están en la lista base del lint y salen de ella al
moverse.

## Carpetas {#folders}

`packages/` tiene las librerías y `apps/` los programas. Un módulo es una carpeta con un `CMakeLists.txt`, lo que
exporta en `include/`, su código en `src/` y sus tests en `tests/`. Una carpeta tiene como mucho 40 archivos C++
([límites](#limits)): si crece más, se parte por responsabilidad.

## Nombres {#names}

Los archivos C++ se nombran en PascalCase según su tipo principal: `BattleController.hpp` y `BattleController.cpp`, sus
tests `BattleControllerTests.cpp`. Una responsabilidad por archivo: tipos e interfaces, constantes, una clase y
funciones libres van cada uno en su archivo. Las carpetas siguen en minúsculas. Rust, Lua, YAML y los scripts siguen
las convenciones de su lenguaje.

El lint falla con un archivo C++ de `packages/engine/modules` o `packages/features` que no esté en PascalCase. En el
resto solo imprime cuántos faltan, como aviso: los archivos existentes reciben su nombre cuando su módulo se mueve.

## Duplicación {#duplication}

Reutiliza el código en vez de copiarlo: la lógica compartida va en una función, una tabla o un paquete que se usa en
todas partes donde hace falta. `packages/tooling/ci/clone_check.py` busca clones por tokens (50 tokens o más, sin contar
comentarios ni espacios) en el C++, Lua, Rust y TypeScript. Un clon que toca una línea que el cambio agrega es un
error; los clones que ya estaban imprimen su cuenta como aviso (`--top N` lista los más grandes).

## El lint {#the-lint}

`packages/tooling/dev.sh lint` corre `packages/tooling/ci/module_lint.py` sobre los fuentes C++ que revisa, y con `--since <commit>`
también la búsqueda de clones; la CI corre ambos sobre los archivos que cambia un pull request.
`packages/tooling/ci/module_lint_baseline.txt` lista las violaciones que ya estaban antes de una regla. Solo se achica: cuando
una violación listada desaparece, el lint falla hasta que se borra su línea. Los tests del lint
(`packages/tooling/ci/tests/test_module_lint.py`) incluyen un include cruzado que debe fallar con su mensaje.

CMake revisa las mismas capas al configurar (`packages/tooling/cmake/DweModule.cmake`), así que una dependencia prohibida falla
antes de compilar nada.

## Límites {#limits}

`packages/tooling/ci/arch_limits.py` imprime estas métricas en cada pull request. Empiezan como aviso y pasan a error
(`--strict`) cuando el código ya las cumple.

| Métrica | Aviso por encima de | Error por encima de |
|---|---|---|
| Líneas de la función más larga | 80 | 150 |
| Líneas del archivo más largo fuera de los tests | 800 | 800 |
| Miembros de una clase | 25 | 25 |
| Includes locales de un header | 15 | 15 |
| Archivos C++ en una carpeta | 40 | 40 |
| Includes de archivos privados de otro módulo | 0 | 0 |
| Tests que pasan sin comprobar nada | 0 | 0 |

## Tests que necesitan los assets del usuario {#tests-that-need-the-users-assets}

Un test que necesita el disco del usuario o el contenido extraído (`DWE_DISC`, `DWE_CONTENT`, `DWE_DECOMP`) toma la
ruta de `dwe/test_support/user_assets.hpp`. Sin ella, el caso queda marcado como omitido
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
    unit: [packages/game/coop/tests/rejoin_tests.cpp]
    e2e: [packages/testing/autotest/coop-rejoin.yaml]
  evidence: "the guest back in their seat"
```

`packages/tooling/ci/feature_map.py` revisa que cada entrada tenga todos los campos, un módulo que exista y archivos de prueba
que existan; una feature sin prueba es un hueco que cuenta como aviso.
