# launcher

El lanzador lee el disco del jugador, mantiene el juego al día y lo arranca, en Linux, Windows, macOS y Android. Vive
ahora en su propio repositorio, [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher), con su historia. Su documentación está allí:
[docs/es/launcher.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/es/launcher.md) (las pantallas, el disco, las actualizaciones y los canales, la
clave de la beta, los requisitos del equipo, los complementos, Android), la
[pasarela de la beta](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/es/beta-gateway.md) y [MIGRATION.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/MIGRATION.md), que explica por qué
sus archivos siguen saliendo en las versiones de dw-engine.

Lo que queda aquí es la parte que lo distribuye: las versiones de dw-engine llevan los paquetes del juego y el lanzador
junto a ellos, y los lanzadores instalados leen las dos cosas, el juego y su propia actualización, de esas versiones a
través de la pasarela de la beta.

## Publicar una versión

Nadie elige versiones ni lanza flujos para una versión de prueba: cada cambio que entra en `main` (un pull request
fusionado) se compila y se publica solo como **prerelease**, el canal «Pruebas». Un pull request junta un lote de
funciones y arreglos, así que cada versión de prueba es un lote
([Flujo de trabajo](../../contributing.md#flujo-de-trabajo)). Una versión de prueba ya probada se convierte en la
**estable** a mano, sin compilar nada otra vez. Las piezas:
`packages/tooling/package_release.sh --platform <ordenador> --out <carpeta del repositorio>` compila el paquete (o
toma uno con `--tarball`), lo firma y lo añade a `game-manifest.json` (uno por versión, con todos los ordenadores);
`--platform android-aarch64 --packs-from <el paquete de Linux>` construye, firma y añade los paquetes del móvil del
mismo modo (`release_manifest.py check` lo recibe como `--packs-only android-aarch64`: está en el manifiesto del juego
pero no en `latest.json`); `packages/tooling/package/release_manifest.py launcher` escribe `latest.json`, la
actualización del propio lanzador. El repositorio es público, así que los minutos de Actions (también los de macOS)
no cuestan nada.

### Las versiones

- La versión del juego es `<versión de CMakeLists.txt>-beta.<N>`, con `N` el número de commits de `main`
  (`packages/tooling/ci/release.py version`). Cada pull request fusionado añade un commit (fusión *squash*), así que
  cada versión de `main` tiene un `N` mayor que la anterior. La etiqueta es `v<versión>`, por ejemplo
  `v0.1.0-beta.1031`.
- La versión de `CMakeLists.txt` (`project(dwe VERSION 0.1.0 ...)`) solo cambia a mano, en un pull request, para
  empezar otra serie (`0.2.0-beta.<N>` va después de todas las `0.1.0-beta.*`).
- Los programas no llevan dentro el canal: la versión estable es la misma prerelease ya probada, con los mismos
  archivos, firmas y manifiestos. Por eso un jugador del canal «Pruebas» no vuelve a descargar nada cuando esa versión
  pasa a estable, y uno del canal «Estable» recibe exactamente lo que se probó.
- El lanzador tiene su propia versión, que se fija en dw-launcher. dw-engine distribuye la que nombra
  `packages/tooling/package/launcher-version` (hoy `0.1.28`). Un lanzador instalado solo se actualiza a una versión
  **mayor** que la suya, así que una versión cuyo lanzador no cambió no trae actualización del lanzador.

### Versión de prueba: cada fusión en `main`

`.github/workflows/release.yml` corre en cada push a `main` que toque algo más que documentación, tests o la CI
(`paths-ignore`), y también a mano (*Actions → Release → Run workflow*). Cada fusión tiene su propia ejecución: una
fusión nueva no cancela la vieja. Sus trabajos de publicación van de uno en uno, y una ejecución vieja que llega a
publicar cuando ya salió una versión más nueva no publica (un lanzador toma la versión más nueva de la lista).

**Se compila una vez, en la cola de fusión.** Los pull requests entran en `main` por la cola de fusión
([Flujo de trabajo](../../contributing.md#flujo-de-trabajo)), que aplasta cada uno sobre el `main` más nuevo y corre
`ci.yml` en ese commit antes de fusionarlo. Ahí los trabajos `package (<ordenador>)` compilan los paquetes del juego
de verdad, Linux y Windows siempre y macOS Apple silicon cuando el cambio toca la compilación de macOS (los mismos
pasos que el trabajo `game` de `release.yml`, `.github/actions/game-package`), sin firmar. El commit que llega a
`main` tiene **el mismo árbol** (`git rev-parse <commit>^{tree}`) que el que probó la cola, así que los paquetes se
identifican por el árbol: cada artefacto se llama `package-<ordenador>-<árbol>` y lleva un `source.json` con el árbol,
el número del pull request, el commit desde el que se compiló y el SHA-256 del paquete
(`packages/tooling/ci/packages.py`). Se guardan 14 días.

**Cada ordenador se une a la versión cuando está listo.** Linux y Windows publican la versión; los Mac y el paquete
del juego para Android se le añaden en cuanto se compilan y se comprueban. Un ordenador que falla o tarda nunca frena
a los demás: la versión sale sin él, y un lanzador en ese ordenador se queda en la versión más nueva que tiene su
paquete hasta que se une.

Lo que hace `release.yml`, en orden:

1. **Planear** (cerca de un minuto): comprueba que estén los secretos de la clave de firma, su clave pública, la
   pasarela, la clave de la beta y el keystore de Android (solo si están); calcula la versión y la etiqueta; se niega
   si ese commit ya tiene una versión publicada o si la versión del juego no es mayor que la de la versión más nueva.
   Luego **crea la etiqueta** en el commit, antes de compilar nada: el trabajo de publicación solo la usa
   (`gh release create --verify-tag`). La etiqueta de una ejecución que nunca publica la borra una publicación
   posterior (`packages/tooling/ci/release_files.py orphan-tags`). Después decide:
   - **Paquetes del juego.** Busca la ejecución de `ci.yml` de la cola de fusión con paquetes del árbol de `main`
     cuyos trabajos `package` terminaron bien (`packages/tooling/ci/packages.py plan`). Esos paquetes se
     **promueven**, y los ordenadores sin paquete se **compilan**. La versión lleva Linux, Windows y macOS Apple
     silicon; el Mac Intel solo en una compilación completa y al promover la versión a estable
     ([Versión estable](#versión-estable-promover-una-prerelease)).
   - **Lanzador**, según `launcher-version`: `launcher=reuse` cuando la versión anterior de dw-engine ya tiene todos
     los archivos firmados del lanzador de esa versión, compilados con los valores de esta ejecución (pasarela, clave
     pública, clave de la beta, enlaces); los archivos salen otra vez con las firmas que ya tenían, así que los
     lanzadores instalados no ven nada nuevo. Si no, `launcher=fetch`: baja la versión `v<versión>` de dw-launcher
     (el AppImage y el `.deb`, el instalador de Windows, el paquete universal de macOS y un APK por ABI de Android).
   - **Paquete del juego para Android**: solo se compila cuando el juego, dwx o lo que arma el paquete cambió desde
     la versión más nueva que tiene uno (`packages/tooling/ci/android_game.sh`).

   El resumen de la ejecución dice qué camino tomó y qué ordenadores se unen después.
2. **Compilar** (solo si hace falta): un trabajo `game` por cada paquete de Linux o Windows que el plan no promovió y
   un trabajo `game-mac` por cada Mac (el Intel se compila en un runner Apple silicon y se prueba con Rosetta), en
   paralelo e independientes. Ninguno firma nada. Cuando el plan lo dice, el trabajo `android` (`android.yml`) compila
   el motor para el móvil y empaqueta el [paquete del juego para Android](#el-paquete-del-juego-para-android). El lanzador ya no se compila
   aquí.
3. **Publicar** Linux y Windows, en cuanto están sus paquetes (nunca espera a los Mac ni a Android). Solo los
   trabajos de publicación tienen la clave de firma y el keystore de Android. Comprueba que cada paquete es del árbol
   de `main` y es el archivo que se compiló (`packages/tooling/ci/packages.py verify`); prueba que la clave firma y que
   la clave pública verifica esa firma (`.github/actions/release-signer`); firma los paquetes del juego y los archivos
   del lanzador bajados con la clave de las versiones, tras volver a firmar los APK bajados con el keystore de las
   versiones (`sign_apks.sh`); escribe `game-manifest.json` con el commit de `main` (los paquetes del móvil, `android-aarch64`, sacados del de
   Linux) y `latest.json` como antes;
   comprueba cada firma, los tamaños, los ordenadores, el commit y que ningún paquete lleve datos del disco; escribe
   las notas (los títulos de los pull requests desde la versión anterior); crea la versión como borrador, sube los
   archivos, luego `latest.json` y `game-manifest.json`, y solo entonces la publica como prerelease. Un lanzador nunca
   ve una versión a medio subir (la pasarela no enseña borradores); el borrador de una ejecución cancelada lo borra la
   siguiente. Si falta Linux o Windows, no se publica nada; *Re-run failed jobs* repite solo lo que falló.
4. **Unir**: `publish-mac` añade los Mac, y `publish-android` el paquete del juego para Android cuando se compiló
   (`packages/tooling/ci/join_release.sh`), cada uno cuando termina su compilación, de uno en uno. Cada uno
   trae los manifiestos de la versión, firma y añade sus archivos, comprueba otra vez la versión entera
   (`release_manifest.py check --released`) y sube con `packages/tooling/ci/release_join.py`: primero los archivos
   nuevos, luego `latest.json` y `game-manifest.json` al final, así que un lanzador solo ve un ordenador cuando sus
   archivos ya están. Una unión que falla deja la versión como estaba; volver a correr sus trabajos fallidos añade el
   ordenador después.

Los lanzadores instalados no notan la mudanza: siguen leyendo el juego y su propia actualización de las versiones de
dw-engine a través de la pasarela de la beta, cuyo `GITHUB_REPO` sigue siendo `Indie-Modding-Games/dw-engine`.

Con los paquetes de la cola de fusión, Linux y Windows salen en unos 3–5 min; el Mac Apple silicon se une unos
10–15 min después cuando lo compila `game-mac`. La compilación completa, con las cachés llenas, tarda unos 10–12 min
para Linux y Windows (los trabajos de Mac son los más largos); en frío (cachés vacías, o tras cambiar `vcpkg.json`,
los triplets o las imágenes), unos 25 min. Para forzar una compilación completa a mano: *Run workflow* con
**full build** marcado (también compila el Mac Intel). Cada lunes `release.yml` hace la compilación completa del
juego sin publicar, para que ese camino no se rompa sin que nadie lo vea y las cachés de las que parten los trabajos
`package` estén al día.

**Qué commit nombra un paquete.** El commit de `main` solo existe al fusionar, después de compilar. Por eso, en la CI,
el paquete (su archivo `VERSION`, el nombre de su carpeta y los informes de fallo F12) nombra el **árbol** del que
se compiló, `tree-<12 cifras>` (`DWE_PACKAGE_SOURCE`, que leen `package_linux.sh`, `package_windows.sh` y
`package_macos.sh`; en un PC siguen usando `git describe`), y `game-manifest.json` nombra el commit de `main`
(`package_release.sh --commit`). Para pasar de un árbol de un informe a su commit:
`git log --format='%h %T' origin/main | grep ' <árbol>'`. Reescribir `VERSION` al publicar obligaría a descomprimir y
volver a comprimir cada paquete y no cambiaría lo que el juego lleva compilado dentro, así que no se hace.

### El paquete del juego para Android

`android.yml` mantiene la compilación del motor para Android pero ya no compila el APK. Publica
`dwe-android-game-<versión>.tar.xz` (y su `.sig`) en la versión de dw-engine, con `jniLibs/<abi>/libdwe-game.so` y
`jniLibs/<abi>/libdwx.so` para cada ABI, `assets/EXTRACTOR_VERSION` y `assets/packs/*.pak`. La versión de dw-launcher
lo mete en sus APK ([Android](../../architecture/android.md)).

Los paquetes del móvil (el paquete `android-aarch64` de `game-manifest.json`) siguen saliendo en cada versión de
dw-engine, así que los paquetes de un móvil se actualizan con cada versión. El código del juego dentro del APK solo
cambia cuando dw-launcher publica una versión nueva.

### Sacar un lanzador nuevo

1. En dw-launcher, sube la versión del lanzador, fusiona y corre su **Release**: compila los instaladores sin firmar y
   los APK firmados con la clave de depuración y los publica como `v<versión>`.
2. Aquí, pon esa versión en `packages/tooling/package/launcher-version` y fusiona. La siguiente versión la baja, la
   firma y la publica con el juego, y los lanzadores instalados se actualizan desde ahí.

### Publicar desde este PC

`packages/tooling/release_local.sh --tag <vX.Y.Z-...>` compila aquí los paquetes del juego de Linux y Windows, baja de
dw-launcher el lanzador de `launcher-version`, lo firma todo con la clave de las versiones (un programa `tauri` en el
`PATH`, o `DWE_TAURI_CLI`) y lo comprueba como el trabajo de publicación; `--upload` lo sube a una prerelease en
borrador para revisarla y publicarla a mano. `--help` lista las opciones.

### Versión estable: promover una prerelease

Cuando una versión de prueba está probada: *Actions → Promote → Run workflow* con su etiqueta
(`.github/workflows/promote.yml`). En un par de minutos, más la compilación del Mac Intel cuando falta:

1. Comprueba que es una prerelease publicada, más nueva que la estable actual, con Linux, Windows, macOS Apple
   silicon y Android dentro (si falta un ordenador, primero vuelve a correr los trabajos fallidos de su ejecución de
   `Release`).
2. Si no tiene paquete para Mac Intel (las fusiones no lo compilan), lo compila desde el commit de la versión y lo
   añade a la versión como se unen los Mac a una versión de prueba (`join_release.sh`), unos 15–25 min; el paquete
   universal de macOS del lanzador ya sirve a los Mac Intel. Así toda versión estable tiene todos los ordenadores.
3. Descarga sus archivos y comprueba, como haría un lanzador, cada firma, `game-manifest.json` y las URL de
   `latest.json`.
4. La marca como versión normal y como la última del repositorio (`releases/latest`), le pone el título
   `<etiqueta> (estable)` y notas con los cambios desde la estable anterior.

Aparte del paquete de Mac Intel no compila ni firma nada: los archivos, las firmas y los manifiestos son los mismos
que se probaron. Un probador con un Mac Intel en «Pruebas» recibe versiones nuevas de las compilaciones completas y de
las estables. Un arreglo
urgente sigue el mismo camino: un pull request a `main`, su versión de prueba, y promoverla.

### Cachés de la CI

Cada trabajo de `main` guarda en la caché de Actions lo que la siguiente ejecución puede reutilizar, y
los pull requests las leen. Un pull request guarda solo las entradas de la caché del compilador que compiló él, sobre
las de `main` (`.github/actions/pr-ccache`, `packages/tooling/ci/ccache_delta.sh`): GitHub las guarda en el ámbito del pull
request, donde `main` y los demás pull requests nunca las ven, una copia por trabajo, y `cleanup.yml` las borra al
cerrarse (y una vez al día, las de un fork). Las de los paquetes (vcpkg, ccache y xwin de cada ordenador) las guarda el trabajo `game`, que con
la promoción corre en las compilaciones completas y cada lunes:

| Caché | Clave | Qué ahorra |
|---|---|---|
| Dependencias de vcpkg, por ordenador | `vcpkg.json`, `vendors/vcpkg-ports/`, `packages/tooling/triplets/`, toolchains y la imagen (en macOS, también el LLVM fijado) | 6–8 min por ordenador; se guarda aunque el empaquetado falle. Antes de guardarla, `packages/tooling/ci/prune_vcpkg_cache.sh` borra los paquetes que el build ya no usa, para que no crezca con cada cambio de dependencias, y las descargas de fuentes de más de 20 MB. La de Windows la lee también la comprobación `windows` de los pull requests |
| Dependencias de vcpkg y xwin de los paquetes de Linux y Windows, de nuevo tras desalojarse | las de sus filas | `release-caches` las guarda en cada fusión cuando falta su clave exacta, en vez de esperar a la siguiente compilación completa; mientras faltaban, cada pull request las compilaba desde las fuentes (6–8 min más, y la comprobación `windows` todas las de Windows). `pr-caches` solo guarda las de la comprobación `linux`. Antes de guardar una caché de vcpkg nueva se borran las copias anteriores de su prefijo (`.github/actions/trim-caches`), para que no convivan dos copias de un ordenador |
| Dependencias de vcpkg de la comprobación `linux` (`vcpkg-ci-linux-x86_64`) | las mismas | su triplete (`x64-linux-libcxx-release`) no es el del paquete: la guarda `pr-caches` para que cada pull request no compile las 44 dependencias. Las compilaciones de Android también la restauran: sus herramientas del anfitrión (Slang) y el `dwx` del anfitrión son los mismos paquetes, así que las cachés de Android (`vcpkg-android-<abi>`) guardan solo lo que le falta, sin las descargas grandes |
| Objetos del juego (ccache), por ordenador | una por ejecución; las anteriores se borran antes de guardarla, y solo guarda los objetos que esa ejecución compiló o reutilizó (los de commits anteriores llenaban el límite y desalojaban las de vcpkg) | 12–20 min de compilación, salvo los archivos que cambiaron. El árbol del paquete (`DWE_BUILD_COMMIT`) lo recibe solo `bug_reporter.cpp`, así que no invalida el resto del juego. Los trabajos `package` de los pull requests parten de ella |
| Bibliotecas de MSVC y SDK de Windows (xwin) | el Dockerfile de la imagen | ~1 min de descarga |
| libc++ y MoltenVK de Intel para el paquete de Mac Intel (`macos-cross-x64`) | la versión de LLVM y `packages/tooling/package/macos_cross_libs.sh` | compilar la libc++ de Intel en cada ejecución; la guarda `.github/actions/macos-tools` en `main`, los trabajos `package` solo la leen |
| Objetos de las comprobaciones de los pull requests (`ccache-ci-linux`, `ccache-ci-windows`) | una por ejecución; las guarda el trabajo `pr-caches`, solo con los objetos que esa ejecución usó. Su límite (4 GB) deja sitio a una compilación entera: con 1 GB ccache desalojaba, mientras compilaba, entradas que la compilación aún necesitaba | que `linux` y `windows` compilen solo lo que cambió el pull request |
| Objetos del juego de una fusión promovida (`ccache-release-linux-x86_64`, `-windows-x86_64`) | como los objetos del juego; `release-caches` vuelve a compilar esos dos paquetes cuando la fusión se promovió, ya que el trabajo `game` no corre | sin ella los trabajos `package` partían de los objetos de la última compilación completa y compilaban más del juego con cada fusión |
| Objetos propios de un pull request (`ccache-pr-<trabajo>-<número>-`) | una por trabajo; solo las entradas que su compilación escribió o reutilizó y que la copia de `main` no tiene | el siguiente push compila solo lo que cambió desde el anterior |

**Presupuesto de cachés.** GitHub guarda 10 GB de cachés por repositorio y, pasado eso, desaloja las menos usadas
recientemente, sean cuales sean: las cachés de Android de una fusión, guardadas al final, desalojaron una vez las de la
comprobación `linux` y el trabajo `linux` de cada pull request se quedó sin tiempo. Por eso cada caché se guarda con
`.github/actions/save-cache`, y `packages/tooling/ci/cache_budget.py` solo la deja entrar si cabe en 9 GB, borrando antes
las que importan menos: primero van las de las comprobaciones `linux` y `windows`, luego las de `perf` y de los paquetes
de Linux y Windows, las propias de los pull requests y al final las de Mac y Android (estas solo
hasta 7 GB, porque varios trabajos las guardan a la vez). Una caché de los dos primeros grupos que falta reserva su
espacio hasta que se vuelve a guardar. `cleanup.yml` hace una pasada al día y lista las cachés en su resumen.

Cuando falta la caché de vcpkg (el límite de 10 GB la desaloja), el trabajo vuelve a bajar las fuentes de las
dependencias de sus servidores. vcpkg las baja con `packages/tooling/ci/fetch_source.sh` (`X_VCPKG_ASSET_SOURCES`, puesto por
`packages/tooling/dev.sh` y por las instalaciones de vcpkg de macOS): reintenta ante cualquier error y, para kernel.org, prueba
también sus otros servidores, porque `mirrors.edge.kernel.org` se cortó dos veces en noviembre de 2026 y el paquete de
Linux falló por eso. Si todo falla, vcpkg prueba aún las direcciones del port.

La imagen de Docker de desarrollo se guarda en el registro de contenedores de GitHub
(`ghcr.io/indie-modding-games/dwe-dev`, con la etiqueta del hash de `.devcontainer/`): `packages/tooling/ci/image.sh`
la baja en vez de construirla, y la construye y sube cuando cambia `.devcontainer/`.
