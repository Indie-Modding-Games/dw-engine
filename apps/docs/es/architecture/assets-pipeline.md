# Tubería de assets

Cómo pasa el contenido del disco original a algo que el equipo puede editar y que el motor carga. La decisión está en
el [ADR 0005](../adr/0005-asset-pipeline.md) y las reglas de qué se puede publicar en la
[política legal](../legal/assets.md).

## Tres estados

```mermaid
flowchart LR
    original[(Original<br/>disco del usuario)] -->|dwx extract| source[Fuente<br/>glTF, PNG, YAML, Lua…]
    team[Equipo y modders] -->|editan| source
    source -->|dwx cook| cooked[Cocinado<br/>KTX2, mallas, Opus, .pak]
    cooked -->|carga| game[El juego]
    source -.->|desarrollo: carga directa<br/>con recarga en caliente| game
```

| Estado | Qué es | Dónde vive |
|---|---|---|
| **Original** | El disco de cada usuario. Solo se lee | En su máquina |
| **Fuente** | Formatos abiertos que se abren con Blender, Krita o un editor de texto. Es lo que se edita | La base, en la máquina de cada usuario; lo del equipo, en los repositorios |
| **Cocinado** | Optimizado para la GPU y para cargar rápido | Caché local y releases del equipo |

La extracción **solo va en un sentido**. No reconstruimos el disco ni buscamos que el resultado sea igual byte a byte.
El criterio de calidad es que cada fichero del disco se extraiga y el motor cargue el resultado, con un informe de
cobertura que lista lo que falte.

## Qué pasa con cada tipo

| Tipo | Original | Fuente | Cocinado |
|---|---|---|---|
| Modelos y animaciones | TMD/MMD | glTF 2.0 binario (`.glb`, con malla, esqueleto y animaciones) | El mismo `.glb`, validado por el cocinador actual |
| Texturas | TIM con paletas de 4/8 bits | PNG, con la paleta guardada como metadato | KTX2 UASTC con zstd, transcodificado a BC7 al cargar; PNG si la paleta se elige al jugar |
| Fondos de mapa | Imagen prerenderizada de día, atardecer y noche | PNG por capa + máscara de profundidad | KTX2 |
| Datos de mapa | Colisión, warps, NPCs, cámara | YAML | YAML conservado por el cocinador actual |
| Tablas del juego | Datos del ejecutable: stats, evoluciones, técnicas, objetos | YAML; siembran el primer ruleset | YAML conservado por el cocinador actual |
| Textos | Por región, en su codificación | UTF-8, un fichero por idioma | Igual |
| Eventos e historia | Bytecode de scripts | Lua (y el listado YAML) | Igual: texto Lua, sin bytecode (el sandbox solo carga texto) |
| Música | VAB + SEQ | SF2 + MIDI | Igual, u Opus si es un remaster |
| Efectos de sonido | VAB | WAV | Opus |
| Vídeos | STR (MDEC + XA) | Y4M + WAV + YAML (lo que escribe la extracción) | AV1 (IVF) + Opus ([Películas](movies.md#formato-cocinado-y-trabajo-posterior)) |
| Fuentes tipográficas | Bitmap | PNG + métricas, o TTF para idiomas nuevos | Atlas de glifos |

## Capas de contenido

El motor monta un sistema de ficheros virtual con capas apiladas. Cada capa es un **paquete** con su manifiesto
(id, versión, dependencias y prioridad). Si dos capas definen el mismo asset, gana la de arriba. Los detalles
(manifiesto, IDs, orden de la pila y errores) están en [Paquetes y sistema de ficheros virtual](vfs.md).

| Prioridad | Capa | Quién la hace |
|---|---|---|
| 4 (gana) | Usuario | El propio jugador: sus ajustes y sus imágenes propias (un paquete que escribe el lanzador) |
| 3 | Mods | El equipo o la comunidad: historia, Digimon y modos nuevos |
| 2 | Remaster | Imágenes ampliadas a partir de la base (`dwx upscale`) y el arte o la música en HD propios del equipo |
| 1 | Base | El extractor, a partir del disco del usuario |

- **IDs estables por nombre:** `map/file_city_01/data`, `map/file_city_01/background`. Nunca índices numéricos. Un
  paquete **sobrescribe** un ID que ya existe o **añade** uno nuevo, y por eso no hay límite de Digimon ni de mapas.
- **Retroceso:** un asset que una capa superior no trae sale de la capa de debajo, hasta la base.

## Cómo se mejora cada cosa

- **Texturas:** se escalan o se repintan a más resolución con las mismas UV.
- **Modelos:** se pueden sustituir por otros con más detalle si cumplen el **contrato del Digimon**: un esqueleto
  compatible y la lista completa de animaciones que el juego necesita (reposo, andar, atacar, comer, dormir…), o sus
  propias animaciones si las trae. `dwx validate` lo comprueba.
- **Fondos:** se escala el original, se amplían los bordes para panorámico o se recrea la escena en 3D y se renderiza
  con la cámara exportada. La máscara de profundidad tiene que coincidir con la colisión.
- **Música:** un tema remasterizado sobrescribe el original por ID.

El motor afina por sí mismo los fondos del campo y las texturas de los modelos, al ejecutar, y `dwx upscale` amplía
fuera de línea algunas imágenes indexadas con reglas fijas, sin modelos ni red: ver
[alta definición](high-definition.md). Las imágenes propias que pone el jugador desde el lanzador parten de las
que escribe `dwx export-images` ([imágenes personalizadas](../guides/custom-images.md)).

## Herramienta `dwx`

| Comando | Qué hace |
|---|---|
| `dwx extract <disco>` | Reconoce la versión del disco por su ejecutable y genera la base en formato fuente |
| `dwx validate <paquete>` | Esquemas, referencias rotas y contratos (por ejemplo, las animaciones de cada Digimon), como mod; `--engine` para los del juego. Ver [abajo](#dwx-validate) |
| `dwx cook <paquete> -o <carpeta>` | Fuente → cocinado, en otra carpeta |
| `dwx pack <paquete> -o <fichero.pak>` | Genera un paquete distribuible en un solo fichero, con su manifiesto |
| `dwx export-images <contenido> -o <carpeta>` | Escribe las imágenes que un jugador puede cambiar, con los nombres que usa un paquete de imágenes propias |
| `dwx evolution-guide <contenido> <salida.md>` | Escribe los requisitos de evolución de cada especie como tablas Markdown |
| `dwx upscale <receta> <paquete> -o <carpeta>` | Amplía las imágenes indexadas que elige una receta ([alta definición](high-definition.md#dwx-upscale-y-recetas)) |

Al instalar el disco, el launcher ejecuta `dwx extract` sobre la imagen del usuario y guarda la base en su carpeta de
datos; el juego la monta tal cual, sin cocinar.

## Cocinar

`dwx cook` lee un paquete en formato fuente y escribe otro con el mismo `pack.yaml` y los mismos IDs, pero cada
fichero pasado por el **cocinero de su extensión**. Lo decide el [ADR 0017](../adr/0017-cooking-and-pak-files.md).

| Fuente | Cocinado | Cocinero |
|---|---|---|
| PNG | KTX2 con Basis Universal UASTC y supercompresión zstd, con todos los mipmaps, sRGB o lineal ([KTX2](../formats/ktx2.md)) | `texture` |
| PNG que el juego lee de su PNG (`assets::PngOnlyImages`: fondos y páginas de textura de los mapas, las hojas de las técnicas y las que comparten los combates, el panel del reloj y las dos imágenes del título del aspecto original, atlas de la fuente) | El mismo PNG: su lector necesita los índices o los píxeles exactos | `texture` lo deja pasar |
| PNG indexado cuyo YAML lateral lista más de una paleta, o TIM de mapa con CLUT | El mismo PNG: la paleta se elige al jugar | `texture` lo deja pasar |
| WebP | El mismo WebP: el juego lo decodifica al cargar la imagen | — |
| GLB | El mismo GLB, con la cabecera comprobada | `glb` |
| WAV | Ogg Opus a 48 kHz, con el bucle y la nota en comentarios ([Opus](../formats/opus.md)) | `audio` |
| Vídeo de película (`movie/<nombre>/video.y4m`) | AV1 en un IVF, con libaom ([vídeo](../formats/video.md)) | `video` |
| Cualquier otro (YAML, MIDI, SF2…) | Copiado tal cual | — |

- Un tipo nuevo es una entrada más en el registro (`apps/dwx/src/cook.cpp`) y la función que cocina. Antes de
  cocinar, el plan del cocinero lee el fichero y su **YAML lateral** (el asset `<id>_meta.yaml`, si existe) y decide
  las opciones: dejarlo pasar tal cual o el espacio de color (`color_space: srgb | linear`). Las reglas de las texturas
  están en [KTX2](../formats/ktx2.md).
- **Caché:** la carpeta de salida guarda en `.dwx-cook` (oculto, así no es un asset), por cada fichero, el SHA-1 de
  su fuente, el cocinero con su versión y sus opciones, y el SHA-1 de lo que escribió. Si el YAML lateral cambia la
  decisión, el fichero se cocina otra vez aunque no haya cambiado. Al volver a cocinar en la misma carpeta, lo que
  no cambió se deja como está, lo que cambió (o se tocó a mano) se cocina otra vez y lo que ya no tiene fuente se
  borra. Dos assets con los mismos bytes se cocinan una sola vez.
- **Determinista:** el mismo paquete da los mismos bytes, con caché o sin ella.
- Se niega a escribir en una carpeta con ficheros que no escribió `dwx cook`, y en una que esté dentro del paquete o
  lo contenga.
- Las dependencias de los cocineros (libktx con Basis Universal, zstd, libopus y libopusenc) y el alcance del
  determinismo están en el ADR 0017.

## Empaquetar

`dwx pack` guarda un paquete (fuente o cocinado) en un [archivo `.pak`](../formats/pak.md): el `pack.yaml` y todos
sus ficheros, ordenados por ID, con el SHA-1 de cada uno, cada fichero comprimido con zstd si así ocupa menos. Al terminar abre el archivo y lee cada
entrada para comprobar que coincide con la carpeta.

El motor monta un `.pak` igual que una carpeta (`PakFileSystem`), así que en una misma pila puede haber paquetes de
las dos clases: por ejemplo, la base en `.pak` y un mod en su carpeta mientras se edita.

```text
dwx extract disco.cue --out content/base
dwx cook content/base -o content/cooked
dwx pack content/cooked -o base.pak
```

## `dwx validate`

```text
dwx validate [--schemas <carpeta>] [--with <carpeta>]... [--engine] <paquete | carpeta de paquetes>
```

Comprueba un paquete, o todos los de una carpeta (`content/base` o `content`; carpetas y archivos `.pak`), tal como los va a usar el motor y antes
de que los use. Monta la pila con el VFS, igual que el juego, así que un mod se comprueba junto con la base que
sobrescribe. Los esquemas se leen de `--schemas` o, si no se da, de la carpeta `schemas` junto a los paquetes
(`packages/content/schemas` en los dos ejemplos); un paquete que no la tiene al lado toma la de una carpeta más arriba, como los
del propio juego (`packages/content/packs/game` lee `packages/content/schemas`). `--with` monta además los paquetes de otra carpeta (un paquete o una carpeta
de paquetes), para comprobar un paquete que depende de otro que está en otro sitio; esos paquetes también se
comprueban. Los paquetes de la carpeta se comprueban como mods, como los carga el juego desde una carpeta de mods:
solo pueden declarar las capas `mods` o `user` y no tienen los derechos de la base (ids sin espacio de nombres e
`index` de las tablas). Con `--engine` se comprueban como paquetes del propio juego, y los de `--with` lo son siempre.
Así se comprueba el paquete `game` del repositorio sobre una extracción de `base`:
`dwx validate --engine --schemas packages/content/schemas --with <contenido>/base packages/content/packs/game`, y un mod:
`dwx validate --with <contenido>/base <mod>`. El código está en `apps/dwx/src/validate.cpp`.

Qué comprueba:

1. **Manifiestos:** cada `pack.yaml` sigue `pack.schema.json`.
2. **Esquemas:** cada documento YAML sigue el esquema que le asignan las reglas `schemas` de los manifiestos montados
   ([VFS](vfs.md#esquemas-de-los-documentos)). Es un error que un documento no encaje en ninguna regla, que encaje en
   reglas de dos esquemas o que el esquema no exista o use algo fuera del
   [subconjunto de JSON Schema](json-schema.md) que entiende el motor.
3. **Referencias:** cada texto que el esquema marca con `assetReference` tiene que llevar a un asset de la pila
   ([cómo se escribe](json-schema.md#referencias-a-assets)). Hoy lo marcan el SoundFont, las muestras y las pistas de
   los bancos de sonido y de música, el destino de cada warp y el Digimon de cada NPC de un mapa, la textura y el
   modelo de cada efecto, el modelo de cada contrato y las salidas del informe de cobertura. Si la referencia nombra
   un fichero, su tipo tiene que coincidir, o ser el tipo del que `dwx cook` hizo el fichero: un paquete cocinado
   conserva los documentos tal como se extrajeron, así que siguen nombrando `sample_001.wav` o `background.png`
   aunque el fichero sea `.opus` o `.ktx2`.
4. **Metadatos:** cada `<nombre>_meta` describe un asset `<nombre>` que tiene que existir.
5. **Modelos glTF:** las imágenes y los buffers que un modelo lee de fuera de su fichero tienen que estar junto a él.
6. **Contratos:** cada `digimon/<id>/model` necesita su `digimon/<id>/contract`, y el modelo que nombra un contrato
   tiene que tener una piel con un hueso por cada entrada de `joint_parents`, con esos padres y en ese orden, y una
   animación con cada nombre de `animations` (puede tener más). El extractor escribe el contrato con el esqueleto del
   tipo en el ejecutable y las animaciones del MMD original ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/model_contract.schema.json)),
   así que un modelo HD que lo cumple se puede animar como el original. Las animaciones del MMD que el extractor no
   pudo convertir van en `unconverted_animations`, que no se comprueba.
7. **Lectura:** cada asset se abre con los lectores del motor (`assets::checkContent`), lo mismo que
   `dwe-game --check-content`: PNG, KTX2 (transcodificada a BC7), glTF, YAML, Ogg Opus (`.opus` y `.ogg`, decodificado
   entero), y las cabeceras de WAV, SF2, MIDI e Y4M. Así un paquete cocinado se comprueba igual que uno extraído. Los
   assets que el juego lee con un lector propio pasan también por ese lector: las imágenes que el juego lee de su PNG
   (`assets::PngOnlyImages`) tienen que ser un PNG que su lector lea, indexado para todos menos la fuente y de píxeles exactos para
   la fuente, así que un paquete cocinado que convirtió un fondo de mapa a KTX2 no pasa; cada `.glb` por `parseModel`
   (piel, pesos, articulaciones y `extras` de los clips), cada `map/<id>/data` por `parseMapDocument` y `data/maps` por
   `parseMapTable`, que no admiten claves de más ni de menos. Un fallo se informa con el ID del asset y el motivo.
8. **Rulesets:** cada ruleset de la pila se carga con sus secciones, y las tablas de especies, crianza, evolución,
   movimientos y objetos se leen con sus parches, así que un parche de una entrada que la tabla no tiene es un problema
   aquí y no solo cuando el juego deja el paquete fuera. Necesita las tablas de la base: sin ellas
   (`--with <contenido>/base`) se salta.
9. **Carpetas de especies:** una carpeta de paquete que trae carpetas `species/<id>/` las lee una a una como el juego
   lee las carpetas de especies del launcher (`species::SpeciesPacks`, [instalar](../modding/species.md#instalar)): su
   `species.yaml` y sus textos, sus ficheros, el esqueleto de su contrato y las especies que `requires` entre las de la
   misma carpeta `species/`. Cada una que el juego dejaría fuera es un problema, con el motivo; el resumen cuenta las
   carpetas. La pila que comprueba deja fuera `species/`: el id de una especie instalada (`autor.nombre`) no es un id
   de asset.

Límite conocido: los operandos de los scripts (`script/…` y el `script.yaml` de cada efecto) se guardan tal como
están en el disco, y el esquema solo comprueba su forma (un número, una variable, una dirección o una etiqueta), no lo
que significan para cada instrucción. Un id de juego que un script lleve como número (un mapa, un objeto, un Digimon)
no se sigue como referencia.

El informe tiene una línea por problema, `fichero:línea:columna: mensaje` (sin línea ni columna si no se refiere a un
sitio del YAML), ordenadas por fichero, sitio y mensaje, y un resumen. La misma pila da siempre el mismo informe. Sale
con 0 si no hay problemas, 1 si los hay y 2 si no se puede comprobar (no hay paquetes o no se pueden montar).

Con el disco US, recién extraído: 1 paquete, 4813 assets, 2078 documentos, 9271 referencias, 178 contratos y ningún
problema. El test del disco (`DWE_DISC`, en `apps/dwx/tests/real_disc_tests.cpp`) extrae, valida y abre el paquete
base con el mismo resultado; sin disco se salta. En el build `ci`, `dwx validate` sobre ese paquete tarda alrededor de
un minuto: abrir los assets (`checkContent`, que los reparte entre hilos, como mucho 16) son unos 13 s y el resto es
comprobar los documentos contra sus esquemas, en un hilo.

Sin disco, en CI, los tests de los extractores que montan un disco sintético (imágenes, mapas, tablas, sonido,
scripts y películas) escriben el paquete base de lo extraído y lo pasan por `validatePacks` con los esquemas de `packages/content/schemas`
(`apps/dwx/tests/written_pack.hpp`): así se comprueba siempre que el motor carga lo que escribe `dwx extract`.

## Dónde vive cada cosa

| Qué | Dónde |
|---|---|
| Base extraída (`content/base/`) y cocinada (`content/cooked/`) | Solo en la máquina de cada usuario; están en `.gitignore` |
| Datos y Lua creados por el equipo | `packages/content/packs/` en este repositorio |
| Arte fuente del equipo (`.blend`, `.kra`, glTF, audio) | Repositorio de assets con Git LFS |
| Fixtures para tests y CI | Los `tests/` de cada módulo (discos sintéticos en el código, `tests/fixtures/`) y `packages/testing/mods/`, hechos por el equipo |
