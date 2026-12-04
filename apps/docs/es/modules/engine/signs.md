# signs

Los carteles pintados en las imágenes de los mapas, escritos otra vez en el idioma del jugador. La versión
americana dejó muchos carteles en japonés (la arena, los postes de Freezeland, las tiendas...) y otros en inglés
(el felpudo de la casa, el cartel de la tienda de herramientas). `signs` borra el texto viejo y dibuja el nuevo
**al cargar el mapa**, a partir de las texturas que el jugador extrajo de su disco y de datos propios: el repositorio
no lleva ni un píxel del original, ni recortado ni editado.

Cómo encontrar un cartel y escribir su overlay: [guía de carteles](../../guides/signs.md).

## Piezas

| Pieza | Qué hace |
|---|---|
| `sign_overlay.hpp` | El formato: `Sign` (imagen, región, borrado, texto, fuente, efectos), `parseSignOverlay`, `mergeSignOverlays` |
| `sign_font.hpp` | `SignFont`: una fuente TrueType del paquete rasterizada con FreeType, sin hinting y con kerning |
| `sign_painter.hpp` | `paintSign` / `paintSigns`: borra y dibuja en una copia de las imágenes y da parches; `applySignPatches` los aplica |
| `map_signs.hpp` | `MapSigns`: lee los overlays del VFS, carga las fuentes (con las caras CJK de respaldo, `SignFont::addFallback`) y guarda los parches por mapa, idioma y revisión |

## Overlays

- `signs/<mapa>.yaml` del paquete `game`: los carteles de un mapa en todos los idiomas (sus textos, en inglés y en
  español, en `localization/<idioma>/signs.yaml`).
- `signs/<idioma>/<mapa>.yaml` de cualquier paquete (el de español es `es-translation`): reemplaza carteles del mismo
  `id`, añade los que solo ese idioma necesita (el felpudo, que en inglés ya se lee bien) y quita con `remove` los
  que ese idioma deja como en el original.
- El esquema es `packages/content/schemas/sign_overlay.schema.json`.

Un cartel dice:

| Campo | Qué es |
|---|---|
| `target` | `background` (por defecto) o una página de textura de los sprites: `{page, bits, clut}` como la nombra el sprite |
| `region` | `[x, y, ancho, alto]` en píxeles de la imagen: lo único que el cartel puede cambiar, y la caja del texto si no hay `corners` |
| `corners` | Las cuatro esquinas del texto (arriba izquierda, arriba derecha, abajo derecha, abajo izquierda), para un cartel en perspectiva |
| `rotation`, `skew` | Grados de giro (horario) e inclinación de las letras, cuando no hay `corners` |
| `clear` | Cómo se borra el texto viejo (abajo) |
| `text` | La clave del texto, como `signs.trai00_title_top`; `\n` marca dónde puede partirse la línea (ver Ajuste) |
| `font` | Una fuente de `ui/fonts/` (`noto_sans_bold` por defecto); las letras que le faltan (chino, japonés, coreano) las dibuja `ui/fonts/cjk/noto_sans_cjk_*`, primero la del idioma del cartel |
| `size` | Opcional: el tamaño de las letras en píxeles de la imagen en vez del que da la caja (ver Ajuste); los carteles del juego no lo llevan |
| `letter_spacing`, `line_spacing` | Píxeles extra entre letras y factor sobre el alto de línea (0.85 por defecto) |
| `lines` | Cuántas líneas caben en el tablero (1 a 4, 1 por defecto): el texto puede partirse en espacios y guiones hasta ese número |
| `group` | Los carteles de un mapa con el mismo grupo se dibujan al tamaño del menor de ellos (las dos mitades de un título, las reglas de un tablero, los postes de un cruce) |
| `align`, `valign` | `left`/`center`/`right` y `top`/`middle`/`bottom` |
| `vertical` | Una letra debajo de otra (una pancarta vertical) |
| `fit` | Ajusta el texto a su caja (por defecto sí); con `no`, el tamaño se usa tal cual y nada se parte |
| `color`, `outline`, `glow` | El color de las letras, un contorno `{color, width}` y un halo de neón `{color, radius, strength}` |
| `colors` | `all` (cualquier color opaco de la paleta) o `region` (solo los que el original usa alrededor) |

Los modos de `clear`:

| Modo | Qué hace |
|---|---|
| `inpaint` | Cada píxel mezcla los de fuera del rectángulo en su fila y su columna, por distancia |
| `fill` | Un color: `color`, o la media del borde del rectángulo |
| `diffuse` | Quita solo los píxeles que se alejan del color del tablero (`color`, o el más común) más de `tolerance`, los crece `grow` píxeles y los rellena desde el tablero de alrededor, anillo a anillo, con el grano del tablero; `quad` limita el borrado a un cuadrilátero |
| `none` | No borra: el texto se dibuja encima (la segunda línea de un cartel ya borrado) |
| `transparent` | Deja la zona transparente (el color de la paleta con alfa 0), para que se vea lo que hay detrás del sprite: las letras de una página de sprites que se pinta encima del mapa (los postes luminosos). Las letras nuevas se dibujan sin bordes suaves, porque no hay con qué mezclarlas |

## Ajuste

Una sola regla da el tamaño de todos los carteles, en todos los idiomas (`layOutSignText` y
`layOutSigns` en `sign_painter.cpp`, la regla en sí en `painter/TextLayout.cpp`):

1. **Márgenes.** A lo largo del texto, cada lado deja libre un 15% (`SignMarginRatio`) del alto de
   una línea (el alto de la caja dividido entre sus líneas; en texto vertical, del ancho de la
   caja). A lo ancho del texto se usa toda la caja: ahí el margen es el de la propia fuente.
2. **Tamaño base.** El tamaño cuyas letras llenan el alto de la caja: una `H` mayúscula (o `国` en
   chino, japonés y coreano) medida en la fuente, con las líneas apiladas según el interlineado.
   Una caja pequeña da letras pequeñas y una grande, letras grandes, así el cartel se ve tan grande
   como el texto original que tapa. `size` lo reemplaza.
3. **Encoger.** Si la línea más ancha (con contorno y halo) no cabe entre los márgenes, todo el
   texto se encoge por igual hasta que cabe. Nada cruza nunca la caja.
4. **Líneas.** Se prueba cada forma de partir el texto en `lines` líneas como mucho (o tantas como
   den los `\n` del texto); gana la de letras más grandes y, en empate, la de menos líneas. Con
   `\n` en el texto solo se usan esos cortes (unidos con un espacio, o con nada tras un guion y
   entre ideogramas); sin ellos, los espacios y guiones. Así una traducción solo dice dónde pueden
   partirse sus palabras, nunca dónde deben.
5. **Grupos.** Los carteles que comparten `group` toman el menor tamaño entre ellos, para que dos
   mitades de un tablero nunca se vean distintas.
6. **Suelo.** Un texto no puede encogerse por debajo de letras de 4 píxeles de alto
   (`SignLegibleLetter`), o del 60% de su tamaño base si es menor (`SignFloorRatio`). Un cartel
   cuyo tamaño base ya está por debajo de 4 píxeles (un tablero diminuto) no tiene suelo. Un texto
   que necesitaría bajar del suelo se reescribe, no se aplasta.
7. **Texto vertical**: una letra bajo otra; la marca de vocal larga japonesa `ー` pasa a la barra
   vertical `｜`, como en el japonés impreso en vertical.

`packages/engine/signs/tests/sign_content_tests.cpp` coloca cada cartel de cada mapa en cada
idioma con las fuentes reales y falla si uno cruza su caja, queda bajo su suelo, no coloca nada o
tiene letras que ninguna fuente dibuja. Corre con el resto de `dwe_signs_tests`, en la CI de cada
PR, sin disco: `build/ci/packages/engine/signs/dwe_signs_tests --test-case='every shipped sign*'`
corre solo esta.

## Cómo se pinta

1. El texto se rasteriza con FreeType a 4x, con el contorno (dilatación) y el halo (desenfoque de tres pasadas).
2. La caja del texto se lleva a la imagen con una homografía (cuadrado a cuadrilátero): las `corners`, o la región
   con su giro e inclinación.
3. Cada píxel mezcla las capas (halo, contorno, letras) sobre el tablero ya borrado y se escribe como el **índice
   de la paleta** más cercano (RGB ponderado). No entra ningún color nuevo en la textura y las paletas de la hora
   del día siguen sombreando el cartel.
4. `paintSigns` da un parche por cartel (el rectángulo de píxeles que cambió); `applySignPatches` los escribe en
   las imágenes y, si cambió una página de textura, vuelve a montar las texturas de los sprites.
5. Muchos mapas dibujan encima del fondo sprites recortados del mismo fondo (un mostrador delante de una pancarta,
   un toldo): con los objetos del mapa, cada píxel que un cartel del fondo cambió se copia también en los sprites de
   8 bits con la paleta del fondo (`clut` -1) que lo muestran, si su texel tenía el mismo índice que el fondo (algunos
   sprites se recortaron un par de píxeles desplazados: se busca el desplazamiento, hasta 4 píxeles, en el que más
   texels coinciden con el fondo). Un
   sprite con paleta propia (un cartel que parpadea con una copia iluminada) necesita su propio cartel con
   `target: {page, bits, clut}`, como `shop_lit` en `gcan09`.

## En el juego

`FieldFeature` guarda una copia de las imágenes del mapa tal como las leyó, pinta los parches antes de
`MapRenderer::setMap` y, si cambian el idioma (`Catalog::revision`) o la opción, vuelve a subir el fondo y las
texturas de los sprites con `MapRenderer::updateImages`. Lo mira en cada fotograma (`FieldFeature::update`), también con
el juego en pausa: el idioma elegido en el menú de pausa cambia los carteles que se ven detrás del menú al momento. `MapSigns` guarda los parches por mapa, idioma y revisión, así
que volver a un mapa no pinta nada otra vez.

La opción **Carteles traducidos** del menú de pausa (opciones; `translated_signs` en los ajustes del jugador) está
activada por defecto; desactivada, el mapa muestra las texturas originales.

## Herramientas y pruebas

- `dwe-game --dump-signs <mapa>[,<mapa>...] --shots <carpeta> [--lang <idioma>]`: escribe el fondo y las páginas de
  textura con rejilla, la lista de sprites, los carteles pintados y un `place(...)` para ir a ver cada cartel
  (`apps/game/src/sign_dump.cpp`). Las imágenes salen del disco del jugador: van a `_work/tmp`, nunca al repositorio.
- `packages/engine/signs/tests`: lectura de overlays, borrado, texto en una textura sintética (sin datos del juego), giro,
  perspectiva, efectos, parches y el cambio de idioma de `MapSigns`.
- `packages/engine/signs/tests/sign_content_tests.cpp`: cada cartel del juego cabe en su caja sin bajar de su suelo,
  en cada idioma (ver Ajuste).
- `packages/testing/autotest/route-signs.yaml`: captura un mapa en el idioma de la partida y otra con la opción apagada.
- `packages/testing/autotest/route-signs-language.yaml`: cambia el idioma en el menú de pausa de `gcan09` y captura el cartel detrás
  del menú abierto (ya en el idioma nuevo) y después en el campo.

## Carteles hechos

| Mapa | Cartel | en | es |
|---|---|---|---|
| `betl02` | Neón de la arena | ARENA | ARENA |
| `betl02` | Pancarta de la recepción | RECEPTION | RECEPCIÓN |
| `frzl01` | Aviso junto a la estufa (letra ilegible en el original: se escribe el sentido) | NOTICE / Beware of the cold | AVISO / Cuidado con el frío |
| `frzl06` | Postes del cruce | ICEBERG BEACH / MISTY TREES | PLAYA ICEBERG / BOSQUE BRUMOSO |
| `frzl12` | Poste de la cresta, de lado (el mismo cartel que el este de `frzl06`) | ICEBERG BEACH | PLAYA ICEBERG |
| `gias00` | Poste luminoso (página de sprites, `clear: transparent`) | (ya en inglés) | PUEBLO FACTORIAL / MTE. INFINITO / MTE. BASURA |
| `gias08` | Cartel de la caseta del váter (juego de palabras) | PUBLIC POO | POPÓ PÚBLICO |
| `gcan09` | Cartel de la tienda | MONOCHROME SHOP | TIENDA MONOCROMO |
| `gias06b` | Título de la tienda de reciclaje | RECYCLED GOODS & CARDS | RECICLAJE Y CARTAS |
| `gias06b` | Subtítulo y pancarta SALE | (ya en inglés) | TIENDA DE RECICLAJE Y CARTAS / REBAJAS |
| `mayo01_2`, `mayo02_2` | Flechas al monte | MT. PANORAMA | MTE. PANORAMA |
| `mayo00`, `mayo02_2` | Postes luminosos (página de sprites) | (ya en inglés) | CASA DE JIJIMON / CIUDAD FILE / GIMNASIO VERDE / BOSQUE NATIVO / MTE. PANORAMA / TÚNEL TALADRO |
| `mayo10`, `mayo11` | Tablero de los pescadores (los garabatos azules se quedan) | ANGLER'S CODE y sus dos reglas | CÓDIGO DEL PESCADOR |
| `mayo11` | Nombre del túnel sobre la boca | DRILL TUNNEL | TÚNEL TALADRO |
| `omoc08` | Pintada roja en la pared de ladrillo | THE GANG / WAS HERE | LA BANDA / ESTUVO AQUÍ |
| `room02` | Felpudo | (ya en inglés) | Bienvenido |
| `room13`, `room19` | Pancarta de la sala de espera y letrero de la recepción de la arena | WAITING ROOM / RECEPTION | SALA DE ESPERA / RECEPCIÓN |
| `trai00` | Tablero del curso de combate | BATTLE COURSE | CURSO DE COMBATE |
| `trai00` | Placa del soporte de abajo | GREEN GYM | GIMNASIO VERDE |
| `twnb10`…`twnb17` | Placa de la tienda de herramientas y cartel de abierto (cada fase de la plaza) | (ya en inglés) | TIENDA DE OBJETOS / ESTAMOS ABIERTOS |
| `twnb03`…`twnb06`, `twnb11`…`twnb14`, `twnb18`…`twnb21` | Nombre del restaurante en el mostrador | (ya en inglés) | RESTAURANTE |
| `twna02`…`twna13`, `topn01`, `tend01`, `tend02` | Placa del banco de objetos junto a la granja | (ya en inglés) | BANCO DE OBJETOS |

Pendientes y huecos: el inventario completo de carteles por mapa (qué queda y por qué) está en el seguimiento del
trabajo de traducción; las palabras del mapa luminoso de `frzl03` están cortadas en muchos trozos de sprite y el overlay
aún no sabe escribir un texto repartido así.