# El presupuesto de rendimiento

El juego tiene que seguir rápido con cientos de especies y mods de la comunidad, y el CI tiene que avisar cuando un
cambio lo vuelve más lento (decisión D12). En cada pull request se miden tres números y se comparan con los de main:

| Prueba | Qué mide | Unidad | Margen |
|---|---|---|---|
| `perf.startup` | Tiempo real desde que arranca `dwe-game` hasta su menú principal, en Xvfb con el driver por software lavapipe | calibraciones | 40% |
| `perf.sim_frame` | Tiempo de CPU de `dwe-sim` por frame de batalla: el duelo del escenario battle sobre el contenido sustituto, 48 corridas, semilla 11, un hilo | calibraciones por millón de frames | 25% |
| `perf.species_memory` | Memoria residente máxima de `dwe-sim` con 1000 especies sintéticas instaladas (`--species`) | MiB | 10% |

Una prueba falla cuando su número supera el de main en
[`packages/testing/perf/baseline.json`](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/testing/perf/baseline.json)
por más que su margen, y el mensaje dice la métrica, el número, el de main y el límite.

## Cómo se deja afuera el ruido

- Cada número es la mediana de cinco corridas después de una de calentamiento.
- Los tiempos no se guardan en segundos: cada corrida se divide por un trabajo fijo de zlib medido en la misma
  máquina justo antes (una *calibración*). Un runner más rápido, más lento o más cargado mueve los dos por igual,
  así que el número de main sirve en cualquier runner.
- Una métrica que pasa su límite se mide una segunda ronda y se juzga con la mediana de las dos.
- Las pruebas corren solas (`RUN_SERIAL`), sin otras pruebas que compartan la CPU.
- La memoria no necesita calibración: es el tamaño residente máximo del programa, que da el sistema operativo al
  terminar.

## Las especies sintéticas

`packages/testing/perf/species_gen.py folders <salida>` escribe 1000 carpetas de especies inventadas (`perf.s0000`…),
como las instala el launcher, con un `load_order.yaml` que las activa todas. Vienen en líneas de cinco niveles, cada
forma evoluciona de la anterior, así que el catálogo tiene aristas que resolver además de filas. El modelo y el ícono
son los archivos inventados de la especie de ejemplo. `species_gen.py pack <salida>` escribe las mismas especies como
un paquete de mods, para medir una versión anterior a las carpetas de especies.

## Cómo correrlo

```sh
PRESET=linux-clang-release packages/tooling/dev.sh shell -c 'ctest --preset linux-clang-release -L perf --output-on-failure'
```

Los números se toman en una compilación optimizada y sin sanitizers (`linux-clang-release`), como la reciben los
jugadores: los sanitizers y el `-O0` del preset `ci` medirían los chequeos, no el juego. En una compilación `Debug` o
con sanitizers las mismas pruebas toman una muestra de cada métrica y no comparan nada, así el `ctest` completo de
`ci` mantiene el arnés funcionando.

O una métrica con sus números: `python3 -B packages/testing/perf/perf_budget.py measure startup --game <dwe-game>`
(`--sim <dwe-sim> --stand-in <carpeta>` para las otras dos; `--samples N` para más corridas). Sin Xvfb o lavapipe el
arranque se omite, no falla. El job `perf` del CI compila el juego y `dwe-sim` con ese preset, corre la etiqueta y guarda cada
medición (`perf-<métrica>.json`) como artefacto.

## Los números de main

Medidos en main en `dabec8638` (`linux-clang-release`, una máquina de desarrollo de 12 hilos, la mediana de tres
rondas intercaladas con `refactor/architecture`, que midió lo mismo con menos de 2,5% de diferencia):

| Métrica | Base | En segundos o bytes |
|---|---|---|
| `startup` | 1,136 calibraciones | 0,59 s hasta el menú principal con el contenido sustituto |
| `sim_frame` | 2,130 calibraciones por millón de frames | 1,12 µs por frame de batalla |
| `species_memory` | 36,75 MiB | 10,7 MiB sin especies, o sea unos 26 KiB por especie |

## Cómo actualizar la base

La base es la de main. Se actualiza cuando main se vuelve más rápido, o cuando un cambio es más lento a propósito y
se acepta:

1. Sacar main (o el merge que cambia los números) y compilar `game` y `sim_cli` con el preset
   `linux-clang-release`, configurado como lo hace el job `perf`
   (`-DVCPKG_TARGET_TRIPLET=x64-linux-libcxx-package -DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON`).
2. Correr, en la imagen de desarrollo:
   `python3 -B packages/testing/perf/perf_budget.py update startup sim_frame species_memory --game build/linux-clang-release/apps/game/dwe-game --sim build/linux-clang-release/apps/sim/dwe-sim --stand-in build/linux-clang-release/apps/sim/stand-in-content --commit $(git rev-parse --short HEAD)`
3. Hacer commit solo de `baseline.json`, diciendo por qué cambiaron los números.

Para cambiar un margen, editar `MARGINS` en `perf_budget.py` y esta página juntos.
