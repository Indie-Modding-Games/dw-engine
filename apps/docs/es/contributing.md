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
- **Comprobaciones obligatorias** (`.github/workflows/ci.yml`), solo en pull requests y solo del commit más nuevo:

  | Comprobación | Qué mira | Tiempo con cachés |
  |---|---|---|
  | `linux` | formato y lint de los archivos que cambia el pull request, compilación (debug, avisos como errores) y pruebas de los paquetes a los que llega | ~8–10 min |
  | `windows` | la misma compilación para Windows (compilación cruzada con clang-cl), pruebas incluidas pero sin pasarlas | ~5–7 min |
  | `launcher-version` | si el lanzador cambió desde la versión publicada más nueva, su versión sube ([La versión del lanzador](modules/apps/launcher.md#publicar-una-versión)) | segundos |

  Un pull request que solo toca documentación no compila nada: `linux` y `windows` salen como omitidas, que cuenta como
  pasadas. `linux` y `windows` compilan y prueban solo los paquetes que cambia el pull request y los que dependen de
  ellos (`packages/tooling/dev.sh affected`); todo cuando toca una entrada global (la compilación, la cadena de herramientas,
  los paquetes de contenido de `packages/content/`, `packages/testing/`), `ci.yml` o sus scripts, o lleva la etiqueta `full-ci`. `main` pasa todas las pruebas tras cada
  fusión (`release.yml`, `pr-caches (ci)`). Cada ejecución guarda las entradas de la caché del compilador que compiló,
  así que el siguiente push del mismo pull request compila solo lo que cambió desde entonces; se borran al cerrarse el
  pull request. Cuando cambia el lanzador, la pasarela o los scripts de publicación corre además `launcher`, sus pruebas, y
  `launcher (windows)` pasa las pruebas del lanzador en un Windows de verdad.
  Las comprobaciones cubren también lo que antes solo compilaba una versión, para que se rompa en el pull request y no
  en `main`: `android-configure` configura las compilaciones de Android (el `dwx` del anfitrión que cocina los paquetes
  y el juego arm64) con cada cambio de código, en pocos minutos; el flujo `android` entero (`android.yml`: cada ABI y
  los APK) corre cuando el pull request toca Android, el lanzador, el empaquetado, las herramientas de CMake o las
  dependencias. `release-dry-run` pasa las comprobaciones del trabajo de publicar
  (`packages/tooling/ci/publish_checks.py`, `sign_apks.sh`) sobre APK de usar y tirar firmados con una clave de usar y
  tirar cuando cambian `release.yml`, `android.yml` o esos scripts; sus pruebas unitarias corren con las de los scripts
  de publicación.
  Si la fusión va a publicar una versión, los trabajos `package (<ordenador>)` compilan además los paquetes del juego
  (no son obligatorios): Linux y Windows siempre, los dos de macOS solo cuando el pull request toca la compilación de
  macOS (su empaquetado y sus acciones, las herramientas de CMake, las dependencias, o un fuente o archivo de CMake con
  una rama solo de macOS) o lleva la etiqueta `full-ci`, porque los runners de macOS escasean y son lentos. La fusión
  publica esos mismos archivos en 2–4 min y compila solo los ordenadores que el pull request no compiló (casi siempre
  macOS). Para eso el pull request tiene que estar **al día con `main`** (lo exige `main`) y conviene fusionarlo
  cuando sus trabajos `package` hayan terminado: si no, la fusión compila esos paquetes de nuevo (~10–12 min)
  ([Versión de prueba](modules/apps/launcher.md#versión-de-prueba-cada-fusión-en-main)).
  Fuera de los pull requests quedan clang-tidy, el sitio de la documentación y las pruebas en un Windows de verdad
  (`platform-check.yml`, cada lunes): `packages/tooling/dev.sh check-full` los pasa en local.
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
- si cambia el lanzador (`apps/launcher/ui` o `apps/launcher/src-tauri`), sube su versión en `tauri.conf.json`,
  `Cargo.toml` y `Cargo.lock`;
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
