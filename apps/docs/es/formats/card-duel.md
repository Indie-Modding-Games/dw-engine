# Disco del juego de cartas

El disco del juego de cartas, tal como lo leen `packages/formats/src/drv` y `packages/formats/src/duel` y como
`dwx extract` lo convierte en el paquete `duel_base` (`apps/dwx/src/DuelExtractors.cpp`). Las reglas que usan este
paquete son el [módulo del duelo de cartas](../modules/game/card_duel.md). El motor no trae datos de cartas: sin el
disco propio del jugador el paquete no está y todos los duelos siguen bloqueados
([content](../modules/apps/content.md#contenido-del-juego-de-cartas)).

Hoy solo se extrae la versión US (`SLUS_013.28`). Las versiones EU (`SLES_039.00`) y JP (`SLPS_025.06`) se reconocen
por el SHA-1 de su ejecutable (`DiscKnownReleases.cpp`, juego `duel`) y se informan como versión de otra región, igual
que los discos EU y JP del primer juego. Las citas son al decomp del juego de cartas (`config/us/symbols*.txt` y los
fuentes que nombra).

## Identificar el disco

`dwx identify` calcula el hash del ejecutable de arranque, como con el primer juego. Un ejecutable conocido del juego de
cartas añade una tercera palabra: `supported us duel` (sale con 0), `other-version eu duel` u `other-version jp duel`
(sale con 3). La salida del primer juego no cambia. La instalación del primer arranque del juego rechaza el disco de
cartas (`InstallPipeline::finishIdentify`: una tercera palabra es `InstallProblem::NotTheGame`), así que nunca se instala
como juego base.

## Unidades (`*.DRV`)

El disco tiene unos pocos ficheros grandes, de `A.DRV` a `G.DRV` y `P.DRV`, cada uno con su propio pequeño sistema de
ficheros. El original abre un fichero con una ruta como `B:\CARD2.CDD`, donde la letra nombra el fichero de unidad
(`main/system/cd_file.c`).

| Qué | Estructura |
|---|---|
| Sector | 0x800 bytes; todo número de sector cuenta desde el inicio del fichero de unidad, para la raíz y para cada carpeta |
| Carpeta | Una serie de entradas de 32 bytes que empieza en su sector y acaba en una entrada con clave 0. Una carpeta puede ocupar varios sectores (la carpeta `CARD` de `B.DRV` tiene 302 entradas) |
| Entrada | `u32 key`, `u32 sector`, `u32 size`, `u32 stamp`, `char name[16]` |
| Clave | `0x80`: una carpeta. Si no, `0x01` y la extensión de 3 caracteres del fichero, little-endian: `0x44444301` es `CDD`, `0x4D495401` es `TIM`, `0x4E494201` es `BIN` |

`readDriveArchive` recorre cada carpeta una vez (una carpeta que se lista a sí misma o a un ancestro se informa, no se
sigue) y nombra cada fichero por su ruta, `CARD/LC000.TIM`; un byte de un nombre que no es ASCII imprimible queda como
`%XX`. Un fichero cuyos sectores pasan del final de la unidad se informa y no se puede leer.

**Ojo:** `B.DRV` tiene un segundo `CARD2.CDD` en el sector 12245, con un nombre corrupto
(`%83R%83S%81[%20%81%60%20CARD2`) y una tabla más antigua y corta. `findDriveEntry` toma la primera coincidencia exacta,
la que carga el juego.

## Tabla de cartas (`B.DRV` → `CARD2.CDD`)

La lee `loadCardDatabase` 0x800457FC (`main/card/card_db.c:225`). Una cabecera de 8 bytes: magia `0ACD`, `u16` número
de criaturas en +4, `u8` número de opciones en +6, `u8` número de cartas de evolución en +7. Después van los registros
de criatura (0x13C bytes), de opción (0xE2) y de evolución (0x70); los ids de carta siguen ese orden desde 0. La tabla
US tiene 191 + 102 + 8 = 301 cartas y mide exactamente 84312 bytes; `readCardTable` rechaza una tabla cuyo tamaño no
cuadra con sus cuentas.

| Offset | Criatura (0x13C) | Opción (0xE2) | Evolución (0x70) |
|---|---|---|---|
| 0x00 | `s16` id | igual | igual |
| 0x02 | `u8` tipo | igual | igual |
| 0x03 | `name[0x16]` | igual | igual |
| 0x19 | `u8` rango de premio (0: nunca es premio) | igual | igual |
| 0x1A | `attr`: especialidad en el nibble alto, nivel en el bajo | 2 bytes desconocidos | `u8` efecto de evolución |
| 0x1B | `s8 dpCost` (puntos para evolucionar a ella) | | texto, 4 líneas de 0x15 |
| 0x1C | `s8 dpBonus` (puntos que da) | condiciones de apoyo, 2 × 0x20 | |
| 0x1E | `s16` PV | | |
| 0x20 | 3 ataques de 0x1C: `s16` poder, `s16` presentación[2], `name[0x16]` | | |
| 0x5C | | acciones de apoyo, 3 × 0x10 | |
| 0x74 | condiciones de apoyo, 2 × 0x20 | | |
| 0x8C | | `u8` prioridad del apoyo | |
| 0x8D | | texto, 4 líneas de 0x15 | |
| 0xB4 | acciones de apoyo, 3 × 0x10 | | |
| 0xE4 | `u8` efecto cruz | | |
| 0xE5 | `u8` modelo | | |
| 0xE6 | `u8` prioridad del apoyo | | |
| 0xE7 | texto, 4 líneas de 0x15 | | |
| último | 1 byte desconocido | 1 byte desconocido | 1 byte desconocido |

Una condición de apoyo es `s8 active`, `s16 source[6]`, `s16 value[6]`, `s8 compare`, `s8 ops[4]`; una acción es
`s8 active`, `s8 kind`, `s16 source[3]`, `s16 value[3]`, `s8 ops[2]`. Las ranuras con el byte `active` a 0 guardan
restos y nunca se ejecutan (`KAW_runSupportEffect` 0x801E9C1C), así que solo se guardan las activas. `compare`, `ops`
y `kind` se guardan como bytes sin signo: una comparación mayor que 5 nunca es cierta (`KAW_compareSupportValues`), y
una carta US tiene ahí 0xFF, que las reglas leen como igual (`apps/docs/es/modules/game/card_duel.md`). Los bytes desconocidos se comprueban: uno distinto de cero es un aviso en el informe de
cobertura, nunca se pierde en silencio.

### Textos de las cartas

Los nombres y textos son ASCII plano en la versión US, con iconos en línea que `taggedText` convierte en las etiquetas
del catálogo de textos: `*aN` → `{specialty:N}`, `*bN` → `{attack:N}`, `*cN` → `{color:N}`, `*dN` → `{icon:N}`, `*eX`
→ `{level:X}`. Las llaves se duplican y cualquier otro byte queda como `{byte:XX}`. Las 4 líneas de texto de una carta
se unen con `{br}` y se quitan las líneas vacías del final.

## Mazos (`B.DRV` → `DECK2.DEK`)

Se carga con el overlay del duelo en `startCpuDuel` 0x800416D8 (`main/duel/duel_launch.c`). Una cabecera de 8 bytes:
magia `30KD` y el número en +4 (159 en la versión US), y luego registros de 0x6E bytes: `u16 cards[30]`, `name[0x13]`
en 0x3C, `owner[0x15]` en 0x4F, `cpuStyle[4]` en 0x64 (colocar, atacar, robar de nuevo, apoyo), la música en 0x68, el
argumento del escenario en 0x69, el escenario en 0x6A, el paquete de premios en 0x6B, la experiencia que da una
victoria en 0x6C y la armadura del compañero en 0x6D. Los mazos 0 a 0x8D son los rivales de la consola y 0x8E a 0x90
los mazos iniciales (`OPEN_giveStarterDeck` 0x801E826C). Un id de carta fuera de la tabla es un aviso.

## Arte de las cartas

`B.DRV` → `CARD/LC000.TIM` … `LC300.TIM`: el arte de cada id de carta, un TIM de 8 bits de 64 × 64 con una CLUT de 256
colores. Cada uno pasa a PNG con su YAML `_meta`, como todo TIM ([TIM](tim.md)).

## Tablas de los overlays (`P.DRV`)

`P.DRV` guarda los overlays (`KAWSEG.BIN`, `EVOSEG.BIN`, `SAISEG.BIN`...), todos cargados en 0x801DDF38. `DuelLayout`
guarda las direcciones de cada versión (`findDuelLayout`); las de la US, todas en KAWSEG:

| Tabla | Dirección | Qué |
|---|---|---|
| `KAW_PILE_EFFECT_CARDS` | 0x801FB9A8 | 24 ids de carta que mira la consola (`kawseg/cpu/kaw_card_queries.c`) |
| `KAW_VOIDING_CARDS` | 0x801FB9D8 | 5 ids de carta (la tabla tiene 6; el código mira 5) |
| `KAW_RECOVERY_CARDS` | 0x801FB9E4 | 33 ids de carta (de 34) |
| `KAW_REVIVE_CARDS` | 0x801FBA28 | 4 ids de carta |

## El paquete `duel_base`

`dwx extract` lo escribe por defecto en `content/duel_base` (o en `--out`); `dwx cook-pak content/duel_base -o
content/duel_base.pak` lo cocina. Su manifiesto tiene id `duel_base` y capa `base`. Una carpeta que guarda otro paquete
(un `pack.yaml` con otro id) se rechaza incluso con `--force`, para que un disco nunca sobrescriba el paquete del otro.
Las recetas de escalado incluidas no se ejecutan para él.

| Asset | Esquema | De |
|---|---|---|
| `duel/cards` | `duel_cards` | `CARD2.CDD`: lo que leen las reglas ([duelo de cartas](../modules/game/card_duel.md)) |
| `duel/decks` | `duel_decks` | `DECK2.DEK` |
| `duel/ai` | `duel_ai` | las listas de cartas de la consola de KAWSEG |
| `duel/art/large/NNN` (+ `_meta`) | `image` | el arte de las cartas |
| `text/en/duel_cards` | `text` | `card_name`, `card_attack_0..2`, `card_text`, `deck_name`, `deck_owner`, cada uno `.NNNN` por id de carta o de mazo |

### El aspecto de la mesa

Un paquete puede añadir esto; el disco no lo trae y `dwx extract` no lo escribe. Todo es opcional.

| Asset | Esquema | Uso |
|---|---|---|
| `duel/seats` | `duel_seats` | quién se sienta a la mesa: para el jugador, para un rival y para los rivales con mazo propio (`decks`, por `id`), el `theme`, el dorso `back`, el retrato `portrait` y `face`, el id de una carta que ocupa el sitio de un retrato que falta. Un mazo omite lo que es igual al rival |
| `duel/table/<theme>` | `image` | la mesa, 16:9 (1920x1080). Un tema sin imagen usa la habitual del rival |
| `duel/portrait/<name>`, `duel/face/NNN` | `image` | retratos redondos, y las caras de las cartas, sobre fondo transparente |
| `duel/art/full/NNN` | `image` | la ilustración de una carta, 8:9 (640x720), antes que el arte del disco |

Los dorsos son del motor: `book`, `snowflake`, `flame`, `leaf`, `moon`, `gear`, `sun` e `infinity`.

El informe de cobertura (`dwx/coverage.yaml`) lista, para `B.DRV`, las carpetas cuyos ficheros no se extraen (las
pantallas del duelo, el arte pequeño, las imágenes de los rivales en `MATCH/` y `WIN/`) y las otras unidades como pendientes. La música
y el vídeo no se extraen: dwe usa los suyos.

Con el disco a mano, `DWE_CARD_DISC=<imagen.cue> packages/tooling/dev.sh test --filter dwx` ejecuta el test con disco de
`tests/DuelExtractorsTests.cpp`: extrae el disco y carga el paquete con el cargador del duelo de cartas (301 cartas:
191 criaturas, 102 opciones, 8 de evolución; 159 mazos; 301 imágenes).
