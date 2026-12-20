# Añadir un mapa nuevo

Un paquete de mod puede traer mapas que el juego original no tiene y conectarlos con los demás por sus salidas. El
editor de mapas (`dwe-mapper`, [módulo](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#nuevo-mapa)) los crea en el paquete destino: el
paquete base no se toca. Qué ficheros son y qué pide el juego: [Mapas que añade un
paquete](../formats/maps.md#mapas-que-añade-un-paquete).

## 1. Abrir el contenido y elegir el destino

Compila el editor desde [dw-mapper](https://github.com/Indie-Modding-Games/dw-mapper) (su README tiene los pasos) y ábrelo:

```sh
dwe-mapper --content <carpeta de contenido> --mods <carpeta de mods>
```

En «Archivo → Destino» elige el paquete de mod donde irá el mapa, o crea uno con «Nuevo paquete de mod…» (igual que
en [Editar un mapa con el mapper](maps.md#2-elegir-dónde-se-guarda)).

## 2. Crear el mapa

«Mapas → Nuevo mapa…»:

- **Id:** el nombre dentro del paquete (`a-z`, `0-9` y `_`). El mapa será `<paquete>:<id>`.
- **Nombre:** lo que el juego enseña al entrar. Se escribe en español y, hasta que alguien lo traduzca, igual en
  inglés.
- **Zona:** el nombre de zona con el que se agrupa en la lista.
- **Plantilla:**
  - **Copia de un mapa:** parte de un mapa que ya existe (su cámara, su colisión y sus NPC). Sus imágenes no se copian:
    los datos nuevos dicen `assets_from: <mapa>` y el juego las toma de allí. Marca «copiar sus imágenes» si vas a
    cambiar el fondo. Las salidas del original se vacían, salvo que marques conservarlas.
  - **En blanco:** un suelo libre del tamaño que elijas (en fichas de 128 px, hasta 35 fichas) visto desde arriba. El
    fondo es un PNG tuyo, que se copia en el paquete (tiene que medir fichas enteras y tener como mucho 256 colores),
    o unos cuadros grises para empezar.
- **Conectar con:** una salida de otro mapa (por ejemplo, una que no use la ciudad) y la salida del mapa nuevo por la
  que se vuelve. Las dos quedan conectadas. Si una salida no tenía celdas, el editor le pone una puerta de dos celdas
  y la llegada unas celdas hacia dentro; puedes moverlas después.

«Crear» escribe los ficheros, vuelve a leer el contenido y abre el mapa nuevo. La salida del otro mapa queda escrita
como parche en el mismo paquete.

## 3. Ajustarlo

Edita el mapa nuevo como cualquier otro ([Editar](maps.md#3-editar)): la colisión, las salidas, los NPC. Ctrl+S lo
guarda entero en su propio `data.yaml` (es del paquete; no hace falta parche). Para conectar más salidas abre el
**Mundo** (tecla M) y arrastra con Mayús de un mapa a otro: el grafo enseña también si algún camino quedó roto, solo
de ida o con la llegada dentro de una pared.

«Mapas → Renombrar mapa…» y «Mapas → Borrar mapa…» solo valen para los mapas que el paquete añadió. Borrar pide que
antes ningún camino lleve al mapa.

## 4. Comprobarlo y jugarlo

```sh
dwx validate --with <carpeta de contenido>/base <carpeta de mods>/<id del paquete>
```

Da como error un mapa sin entrada, una entrada sin datos o un mapa sin fondo. Después arranca el juego con el mismo
`--mods`; para ir directo al mapa nuevo:

```sh
dwe-game --mods <carpeta de mods> --new-game --start <paquete>:<id>,<salida>
```

## Historia

Un mapa que añadió el paquete toma su historia de `map/<paquete>/<id>/story.lua`, junto a su `data.yaml`. Es un módulo
Lua normal (sin cabecera `dwx lua`; corre con la [versión de API](lua-api.md) del paquete) que devuelve dos claves,
ambas opcionales:

```lua
local story <const> = story

return {
  on_enter = function()          -- la cabecera del mapa: cada vez que el jugador entra
    story.set_bgm(12)            -- la fuente de la música (0xFF: silencio)
    if story.trigger(20) then
      story.set_var(3, 1)
    end
  end,
  sections = {
    [0xFE] = function()          -- al entrar, después de on_enter, como los mapas del original
      return story.ENDED
    end,
    [0x10] = function()          -- un NPC con script_id 0x10, o una celda de colisión de valor 0x10
      story.warp_to("twna01", 1, 0xFF)
      return story.ENDED
    end,
  },
}
```

- **`on_enter`** es la sección de cabecera del mapa: el original guarda una por mapa en `story/000.lua`, y un mapa
  añadido la guarda aquí. Antes de llamarla el juego apunta las secciones del mapa a este módulo, así que el campo
  corre `sections[0xFE]` al entrar, `sections[n]` cuando el jugador habla con un NPC cuyo `script_id` es `n` y las
  secciones de las celdas de colisión (51–79 al pisar, 80–109 al confirmar), como en cualquier mapa. Ahí elige la
  música, decide con disparadores y variables qué NPC aparecen (`story.spawn_npc`) y prepara lo que el mapa necesite.
- **Música:** `story.set_bgm(fuente)` en `on_enter`, con una fuente como la de los mapas del original (1–28; la
  variante de día o de noche llega sola, [audio](../architecture/audio.md)). Sin ella el mapa sigue con la música que
  sonaba. El `sound_id` de la entrada es el banco de sonidos del mapa, del que toca `story.play_sound(8, sonido)`.
- **Ir a otros mapas:** `story.warp_to(mapa, salida, llegada)` acepta el id de un mapa (`"twna01"`,
  `"<paquete>:<nombre>"`) o el número del original. Donde una variable deba guardar un mapa, `story.map_number(id)` da
  su número en esta sesión; no lo guardes nunca en una partida, porque depende de los paquetes montados.
- Las secciones del mapa son las del script `0x8000 + <número del mapa>`. Un mapa sin `story.lua` entra sin ninguna
  sección propia.

Renombrar o borrar el mapa en el mapper mueve o borra su `story.lua` con el resto de su carpeta.

## NPC y marcas de la entrada

Un mapa añadido trae sus NPC en su `data.yaml`. Otro paquete puede añadir NPC a cualquier mapa con `npcs_add` en un
[parche](../formats/maps.md#parches): registros enteros que van después de los del dato, hasta 8 en total. Una entrada
de `data/maps.yaml` también puede decir lo que el original guarda en tablas propias ([marcas de la
entrada](../formats/maps.md#marcas-de-la-entrada)): `concave: true` (un enemigo tras una pared no se une a un combate),
`mist: true` (la niebla de las pantallas con niebla) y `arena: <n>` (la arena en la que se lucha una copa en este
mapa).

## Partidas guardadas

Una partida guardada en un mapa añadido cuyo mod no está montado carga en el inicio del campo, con un aviso
([guardar y cargar](../architecture/save-and-load.md#4-errores)).

## Transporte en pájaro

Un destino del transporte en pájaro (`rules/<id>/bird_transport.yaml`) puede ser un mapa añadido. Su `map` es el id y
`section` la sección que corre el viaje en lugar de `travel_section`; el paquete añade esa sección al script del
transportista con un [parche](story.md#parches-por-sección) y salta allí por id:

```yaml
destinations:
  - { map: "my_mod:cave", entry: 0, trigger: 900, cost: 1500, section: 0x1300 }
```

```lua
[0x1300] = function()
  story.warp_to("my_mod:cave", 0, 0)
  return story.ENDED
end,
```

El menú enseña el nombre del mapa de `data/maps.yaml`, la entrada sigue yendo a `entry_variable` y el bloqueo de la
historia nunca cierra un mapa añadido. `dwx script-warps` sigue ambos: un `story.warp_to` o un destino que nombra su
mapa por id toma el número que le da la tabla de mapas, y `field/script_warps` escribe el id; un id que ningún pack
tiene es un error.
El destino de un mapa añadido puede usar los triggers extra de la historia (800 en adelante, ver
[capacidad](story.md#capacidad)); uno en un mapa del original se queda en los 0 a 799 de la base.

## Lo que aún no se puede

El panel de eventos del mapper solo lista los scripts numerados del original.
