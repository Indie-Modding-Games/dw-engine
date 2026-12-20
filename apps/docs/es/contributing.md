# Cómo contribuir

## Antes de empezar

1. Lee la [portada de la documentación](index.md) y la página de tu rol.
2. Lee la [política legal de assets](legal/assets.md). No es opcional: un solo fichero del juego original en el
   repositorio pone en riesgo todo el proyecto.

## Flujo de trabajo

- **Una sola rama, `main`.** El trabajo sale de una rama desde `main` y entra por un pull request a `main`. La fusión
  es siempre *squash*: un commit por pull request, con el título del pull request como mensaje (escríbelo como un
  commit). La rama se borra sola al fusionar.
- **Un pull request es un lote.** Cada pull request junta varias funciones y arreglos ya probados, no uno por arreglo
  pequeño: cada fusión publica una versión de prueba, así que un pull request es una versión. Dentro de la rama los
  commits pueden ser tantos como haga falta; la descripción del pull request lista lo que trae.
- **Comprobaciones** (`.github/workflows/ci.yml`). `main` exige una sola comprobación, `checks`, que pasa cuando cada
  trabajo de abajo pasó o no tenía nada que hacer, y los pull requests entran por la **cola de fusión** (merge queue) de
  GitHub: junta el pull request aplastado sobre el `main` más nuevo, corre los trabajos obligatorios en ese commit y
  lo fusiona solo si pasan, así que ya no hace falta poner el pull request al día a mano. Qué corre y cuándo:

  | Cuándo | Qué corre |
  |---|---|
  | Pull request en borrador | `linux`: formato y lint de los archivos cambiados y la compilación debug (avisos como errores) de los paquetes a los que llega el cambio; `linux-test (1..6)`: sus pruebas, en seis partes en seis máquinas; `launcher` y `mapper` cuando cambiaron |
  | Pull request listo para revisión | lo mismo, más `windows` (la compilación cruzada con clang-cl, pruebas compiladas pero no ejecutadas), `launcher-version`, `android-configure` cuando cambian un archivo de CMake, los presets o las dependencias, todo el flujo `android` cuando cambian las entradas de Android, `launcher (windows)` y `release-dry-run` cuando cambian el lanzador o los scripts de publicación, y `perf` cuando el cambio toca lo que mide o lleva la etiqueta `perf` |
  | Cola de fusión | `package (<ordenador>)`: los paquetes del juego de la versión para Linux y Windows, y macOS Apple silicon cuando el cambio toca la compilación de macOS (la fusión publica esos mismos archivos), y `launcher-version`. `linux` y `linux-test` vuelven a correr sobre el commit aplastado solo si ninguna ejecución del pull request pasó ese mismo árbol (main se movió desde entonces); `windows` solo si no se compila el paquete de Windows |
  | Cada noche (y a mano) | todo sobre `main`: todas las pruebas, `perf` y las comprobaciones del lanzador y del editor de mapas |
  | Cada lunes | `platform-check.yml` (clang-tidy, el sitio de documentación, las pruebas en un Windows real) y la compilación completa de `release.yml` sin publicar, Mac Intel incluido |

  Un pull request que solo toca documentación no compila nada: sus trabajos salen como omitidos, lo que cuenta como
  aprobado. `linux` y `windows` compilan y prueban solo los paquetes que toca el cambio y los que dependen de ellos
  (`packages/tooling/packages.py affected`); todo cuando toca una entrada global (la compilación, la cadena de
  herramientas, `packages/testing/`), `ci.yml` o los scripts que compilan y reparten sus pruebas, o lleva la etiqueta
  `full-ci`. Un cambio solo en los scripts de publicación y empaquetado corre solo sus propias pruebas (el paquete
  `repo` y `launcher`). Los datos de los packs de contenido no son una entrada global: un cambio ahí corre los
  paquetes que leen los packs. Un cambio que no puede alterar lo que muestra una pantalla corre solo la primera
  porción de las pruebas `ui` (`packages.py ui-tests`). Los pull requests y la cola de fusión compilan en lotes unity
  (`DWE_UNITY`), la noche cada fuente por separado; ninguna ejecución guarda caché del compilador, porque con las
  cabeceras precompiladas ccache no guarda nada.
  El juego para Mac Intel nunca se compila para un pull request ni en la cola de fusión: solo en las compilaciones
  completas (a mano y cada lunes) y cuando una prerelease se promueve a estable
  ([Publicar una versión](modules/apps/launcher.md#publicar-una-versión)). El launcher igual se actualiza en los Mac
  Intel desde cada prerelease (el paquete de macOS es universal) y se queda en el juego más nuevo que tiene paquete Intel.
- **Partes de las pruebas.** `linux` compila una vez y `linux-test` corre las pruebas en seis máquinas a la vez.
  `packages/tooling/ci/test_shards.py` reparte las pruebas en las partes según los segundos que tardó cada una en un
  runner (`packages/tooling/ci/test_timings.json`), las más largas primero, y comprueba que cada prueba corre una sola
  vez. Una suite larga se parte en porciones (`TEST_SHARDS` en su llamada de CMake) para que ninguna entrada sola
  retrase una parte. Cada parte guarda su archivo JUnit 30 días (artefacto `test-times-<n>`); para refrescar los
  tiempos, descárgalos de una ejecución reciente y corre
  `packages/tooling/ci/test_shards.py timings --junit junit-1.xml ... --junit junit-6.xml > new.json`, y luego
  reemplaza `packages/tooling/ci/test_timings.json` por `new.json` (parte del archivo actual).
  `packages/tooling/ci/ci_minutes.py` informa cuánto tardaron los flujos según el historial de ejecuciones de GitHub
  (minutos de reloj, el trabajo más lento, minutos de runner por ejecución).
- **Ejecuciones que GitHub nunca empezó:** cuando una ejecución de `Release` o `Platform check` falla solo porque nunca
  se consiguió un runner alojado (la anotación «The job was not acquired by Runner», habitual en macOS), `rerun.yml`
  espera cinco minutos y vuelve a lanzar sus trabajos fallidos, hasta dos veces
  (`packages/tooling/ci/rerun_unstarted.py`). Una publicación que falló solo porque ese trabajo dejó un ordenador sin
  archivos cuenta como parte de lo mismo; cualquier otro fallo nunca se repite.
- **Versiones:** cada fusión en `main` publica sola una versión de prueba (canal «Pruebas» del lanzador); una ya
  probada se promueve a estable a mano, con los mismos archivos. Un arreglo urgente sigue el mismo camino. Detalles en
  [Publicar una versión](modules/apps/launcher.md#publicar-una-versión).
- **Commits:** [Conventional Commits](https://www.conventionalcommits.org/en/v1.0.0/), `tipo(ámbito): qué cambia` (ver
  [convenciones de commits](conventions/commits.md)).

## Un PR está terminado cuando

- pasa las comprobaciones obligatorias; en local, `packages/tooling/dev.sh check-commit` compila y pasa las pruebas y
  `packages/tooling/dev.sh check-full` añade formato, lint, clang-tidy y el sitio de la documentación
  ([Preparar el entorno](getting-started/setup.md#comprobar-antes-de-un-pr)); mientras trabajas,
  `packages/tooling/dev.sh test --affected` pasa solo los tests de los paquetes que tocaste y de los que dependen de ellos, y
  `packages/tooling/dev.sh test --filter <paquete>` los de uno ([compilar y probar un paquete](getting-started/setup.md#compilar-y-probar-un-paquete));
- el lanzador que distribuye solo cambia con `packages/tooling/package/launcher-version`
  ([Sacar un lanzador nuevo](modules/apps/launcher.md#sacar-un-lanzador-nuevo));
- trae tests del comportamiento que cambia;
- **actualiza `apps/docs/`** si cambia la arquitectura, una API, un formato o una regla;
- trae un ADR si toma una decisión de arquitectura (ver [cómo funcionan los ADR](adr/index.md));
- no añade ningún asset original ([política legal](legal/assets.md)).

## Idioma

- Código, identificadores, comentarios y mensajes de commit: **inglés**.
- Documentación: **inglés**, con la traducción al español en `apps/docs/es/` (mismos nombres de fichero y títulos).

## Comentarios en el código

Pocos comentarios en el código: cómo funcionan las cosas lo explica la documentación. Nada de comentarios de cabecera
de fichero o de función, ni citas del decomp o de issues, ni narrar los pasos; una línea corta vale solo donde el
código confundiría sin su "por qué".
