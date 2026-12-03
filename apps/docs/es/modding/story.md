# API de historia

Los scripts de eventos del juego original llegan al motor como módulos Lua que `dwx extract` escribe en
`story/<n>.lua` ([formato](../formats/scripts.md#lua)). Cada orden del script es una llamada a la tabla `story`. Esta
página dice cómo se llaman esas funciones y las claves de sus textos, que es lo que un mod ve y puede reemplazar.

> Estado: la partida publica `story` en su VM de historia y `LuaApiVersion` es **1.4.0**: un mod la usa desde su
> script de entrada y sus eventos ([API de Lua](lua-api.md)), y los disparadores y variables caben lo que diga el
> ruleset ([capacidad](#capacidad)).
>
> **CAMBIO DE CONTRATO (2026-10-23).** `story.play_sound(ranura, sonido)` toca el sonido de la ranura (0 y 1, los
> bancos del sistema; 8, el del mapa) y sigue sin esperar; `story.set_bgm(fuente)` pone la música de la fuente (la
> reinicia aunque sea la misma; `0xFF` la para) y `story.stop_bgm(operando)` la para
> ([audio](../architecture/audio.md#64-los-efectos-en-detalle)). Antes eran marcadores que no sonaban; con ellas
> `LuaApiVersion` sube de 1.2.0 a **1.3.0**.

## Nombres

Una función de `story` se llama como la orden del listado (`story.show_textbox`, `story.play_sound`), salvo las de esta
tabla, que la API renombra con el vocabulario del motor (especie, compañero, NPC, variable). El listado YAML
(`script/dg/<n>.yaml`) conserva los nombres originales: es el contrato con `dw1fe` y no cambia.

| Orden del listado | Función de `story` | Qué hace |
|---|---|---|
| `store_digimon_type` | `store_partner_species` | Guarda la especie del compañero en una variable |
| `store_digimon_value` | `store_species_type` | Guarda en una variable el tipo (campo `type` de `data/digimon`) de la especie que hay en otra |
| `load_digimon` | `load_species_model` | Carga el modelo de una especie |
| `set_digimon` | `spawn_npc` | Aparece el NPC de un hueco del mapa, si es de esa especie |
| `call_digimon_routine` | `call_partner_routine` | Ejecuta una rutina fija del compañero |
| `unload_digimon` | `unload_species_model` | Descarga el modelo de una especie |
| `set_pstat` | `set_var` | Da un valor a una variable de la historia |
| `add_to_pstat` | `add_to_var` | Suma a una variable de la historia |
| `reduce_pstat` | `reduce_var` | Resta a una variable de la historia |
| `copy_pstat` | `copy_var` | Copia una variable de la historia en otra |

Los operandos se renombran igual: el operando `digimon` se llama `species` y el operando `pstat`, `var`, en los
comentarios del Lua.

Las entidades que no son NPC son constantes de `story`: `story.PLAYER` (el personaje del jugador, `tamer` en el
listado) y `story.PARTNER` (el compañero).

La tabla vive en un solo sitio, `packages/formats/src/script/story_api_names.cpp`, y las palabras que ningún nombre generado
puede contener, en `ForbiddenNameWords` (`packages/formats/include/dwe/formats/script/story_api_names.hpp`). Un test recorre
todas las órdenes y sus operandos, y los tests del conversor y del disco miran cada módulo generado.

## Claves de texto

Un `show_textbox` o un `set_selection` no lleva su texto en el Lua: lleva una clave, y el texto está en
`text/<idioma>/story_<n>.yaml`.

- La clave es `story_<n>.text.<offset>`: `<n>` es el id del script con tres cifras (`000` para `MAPHEAD.SCN`, que el
  juego carga como script 0; `001`–`221` para los de `DG.SCN`, el mismo número que el `script_id` de los NPC de un
  mapa) y `<offset>` el de la orden en el listado, con cuatro cifras hexadecimales. Ejemplo: `story_049.text.04c0`.
- En el fichero de textos la clave va sin el prefijo del fichero: `text.04c0: "..."`.
- `dwx extract` escribe el inglés (`text/en/`). Un idioma sin la clave usa el inglés.

## Parches por sección

Para cambiar un evento no hace falta copiar el `story/<n>.lua` entero. Un paquete trae `story/patches/<nombre>.lua`
(el nombre es libre) que devuelve el script que parchea y sus secciones:

```lua
-- story/patches/puerta_abierta.lua de un mod
return {
  script = 49,
  sections = {
    -- Sustituye la sección 0x51 del script 49.
    [0x51] = function()
      story.set_trigger(203)
      return story.ENDED
    end,
    -- Envuelve la 0x52: hace algo antes y deja que la original siga.
    [0x52] = function(original)
      story.set_var(5, 1)
      return original()
    end,
  },
}
```

- Cada función recibe `original`, la sección que sustituye (o `nil` si el script no la tiene: un parche también puede
  añadir secciones nuevas). Las secciones que el parche no nombra siguen siendo las del script.
- `return original()` deja que la original corra entera, esperas y saltos incluidos. Para hacer algo **después**,
  guarda lo que devuelve y devuélvelo al final: `local r = original(); story.set_var(5, 2); return r`. Así un
  `return story.ENDED` de la original sigue acabando el script.
- Una sección devuelve `story.ENDED` (acaba el script) o nada (vuelve a quien la llamó), como las del script.
- El parche corre en el entorno de su paquete (sandbox y cuota de memoria del paquete) con la misma API `story`.
- Si dos paquetes parchean la misma sección, gana el que está más arriba en la pila (capa y prioridad del
  `pack.yaml`) y el log lo dice. `original` es siempre la sección del script, no la del parche que perdió.
- Un parche que no carga (Lua que no compila, sin `script`, una sección fuera de 0–65535) se deja fuera con un error
  en el log y el juego usa la sección del script. `dwx validate` comprueba que el Lua compila. También avisa de
  un `story.entity_walk_to(PLAYER, x, z, correr, ...)` dirigido a menos de medio paso (11 unidades andando, 26
  corriendo) de un borde de su celda de 100 unidades: la caminata solo termina en esa celda, y en el original una así
  podía dejar al jugador girando en el sitio para siempre. El aviso da el centro de la celda, que siempre es seguro.
- Los números de sección son los del script: en el Lua generado aparecen como `[0x0051] = routines.at_...`.
- Con el juego abierto y el [canal de control](../guides/remote-control.md#edición-de-mapas-en-vivo), `reload_map`
  hace que los módulos y los parches se vuelvan a leer de los paquetes en la siguiente sección que corra: un parche
  nuevo o un `story/<n>.lua` editado valen sin reiniciar, y los disparadores, las variables y la sesión siguen igual.
  No se recarga mientras corre una sección.
- `dwx script-warps` ([warps de script](../architecture/script-warps.md#desde-el-lua)) aplica los parches igual
  que el juego antes de sacar los cambios de mapa, así que un `story.warp_to` de un parche llega a
  `field/script_warps`. El recorrido solo sigue lo que sabe leer: `original()` como en una subrutina
  (`return original()`, o `if original() == ENDED then return ENDED end` y seguir), no guardado en una variable
  (`local r = original()`). Arriba se pueden nombrar números (`local Whamon <const> = 5`); otros locales y funciones
  propias del parche no (escribe la prueba en línea, con `if` anidados). Un parche así corre bien en el juego, pero
  `dwx script-warps` falla y nombra el fichero del parche y su línea.
- Un parche no ve las `routines` del módulo: corre en su propio entorno. Si una sección necesita código compartido del
  script (el `return routines.at_0100()` del Lua generado), el parche trae su copia como rutina privada: arriba,
  `local routines = {}` y después `function routines.<nombre>() ... end` (sin parámetros y sin `original`). Dentro del
  parche, `routines.<nombre>` es siempre la suya; una que el parche no define es un error de `dwx script-warps` con
  su línea (en el juego fallaría al correr). Las secciones que el parche no toca siguen usando las del módulo. Así
  guarda el editor de mapas una sección editada:

  ```lua
  local routines = {}

  function routines.at_0100()
    story.set_var(5, 2)
    return story.ENDED
  end

  return {
    script = 900,
    sections = {
      [0x51] = function(original)
        story.set_trigger(73)
        return routines.at_0100()
      end,
    },
  }
  ```

## Editar eventos con el mapper

El [editor de mapas](../modules/apps/mapper.md#eventos) escribe estos parches por ti:

1. Abre el contenido y el mapa, elige el paquete de mod en «Archivo → Destino» y enciende la capa **Eventos** (tecla
   0). El panel «Eventos» lista lo que hace el mapa al entrar, al pisar o pulsar en cada celda de disparo y al hablar
   con cada NPC, con la sección que corre y el parche que la da, si lo hay.
2. Un clic en un evento (en el panel o en el lienzo) abre su sección. En «Estructura», elige una línea y cambia sus
   campos: el texto de un diálogo, el número de un disparador, la condición de un `if`. La paleta añade comandos y
   la pestaña «Lua» deja escribir la sección a mano. Ctrl+Z deshace.
3. Ctrl+S guarda `story/patches/<paquete>_<script>.lua` con las secciones cambiadas (y las rutinas que usan, como
   rutinas privadas) y las líneas de texto en el `text/<idioma>` del paquete. Si ya había un parche del paquete para
   ese script, se edita ese.
4. Con el juego abierto y conectado ([En vivo](../modules/apps/mapper.md#en-vivo)), «Probar» pone la historia del
   juego en el estado que la sección necesita, recarga el mapa, lleva al jugador al evento y enseña lo que cambió.

Si el cambio añade o mueve un `story.warp_to`, vuelve a sacar `field/script_warps` con `dwx script-warps` (el editor
lo hace solo si sabe dónde está `dwx`, en «Archivo → Ajustes…»). Si cambia qué NPC coloca una cabecera de mapa
(script 0), escribe también `field/npc_spawns` con `--spawns`, para que el cooperativo los muestre llegar e irse al
momento. Antes de publicar, `dwx validate` sobre el mod.

## Editar escenas con la línea de tiempo

Una escena (el jugador anda, la cámara le sigue, alguien habla) se edita mejor en el tiempo que línea a línea. En el
editor de sección, «Línea de tiempo» abre la [sección como pistas](../modules/apps/mapper.md#secuencias): una por
personaje, la cámara, los textos, el sonido, las esperas y el resto del estado.

1. Mueve el cursor por la regla para ver a cada uno en el mapa donde estaría en ese cuadro (20 por segundo). Los
   bloques con rayas son estimados: el editor no sabe cuánto tarda el jugador en leer un texto ni cuánto dura una
   animación.
2. Cambia la escena: arrastra el rombo del final de un movimiento en el mapa para cambiar adónde va, el borde de un
   `delay` para alargarlo, «Antes» y «Después» para cambiar el orden, o añade órdenes en el cursor (clic derecho en el
   mapa: «Andar aquí», «Cámara aquí»). Recuerda que andar no espera: si lo que sigue tiene que esperar a que llegue,
   hace falta un `wait_for_entity`.
3. Ctrl+Z deshace cada paso; Ctrl+S guarda la sección en el parche del paquete, como cualquier otra edición.
4. Con el juego conectado, «Reproducir» arranca la sección guardada y «Reproducir desde aquí» la arranca en la orden
   elegida, con todos colocados donde estarían, sin guardar nada. Pausa y «+1 cuadro» para ir despacio; «Seguir al
   juego» lleva el cursor a la orden por la que va. Si el desvío entre el juego y el modelo es grande, mira el
   bloque estimado de antes.

## Nombres de disparadores y variables

La historia trabaja con números (disparadores 0–799, variables 0–255). `story/names.yaml` del paquete `game` da una
etiqueta a los que el motor usa para algo (medallas, objetos de la página del jugador, música…), para que las
herramientas los muestren por nombre ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/story_names.schema.json)):

```yaml
triggers:
  364: medal_00
variables:
  245: music_mode
```

Un mod puede traer su propio `story/names.yaml` (gana por ID, entero). Los nombres no cambian nada del juego.

## Capacidad

El original tiene 800 disparadores (0–799) y 256 variables (0–255) de un byte, y marca «criado» a cada especie con
el disparador `0x200 + número`, solo para las 63 primeras. Un ruleset amplía todo eso en su sección `story`, con
`capacity` (el original no añade nada):

```yaml
capacity:
  extra_triggers: 64           # disparadores 800–863
  extra_variables: 4           # variables 256–259
  extra_variable_max: 100000   # el valor más alto de una variable extra (las del original siguen en variable_max)
  extra_raised:                # «criado» para las especies a partir de la 63
    first_trigger: 800         # la especie 63 usa el 800, la 64 el 801…
    species: 32                # cuántas especies cubre; tiene que caber en los disparadores extra
```

- Lo añadido se numera a continuación de lo del original, así que los números del original no cambian. Las órdenes
  de la historia (`set_var`, `add_to_var`, `copy_var`…) limitan cada variable a su rango: 0–`variable_max` las del
  original y 0–`extra_variable_max` las extra.
- Límites: 65 536 disparadores extra y 4 096 variables extra. `extra_raised` tiene que quedar dentro de los
  disparadores extra; una especie fuera de todos los rangos se sigue marcando aparte, como antes.
- **Partidas guardadas.** La sección `story` del guardado está en la versión 2: `triggers` tiene todos los
  disparadores (bytes en hexadecimal) y `extra_variables`, las variables extra. Una partida de la versión 1 se
  carga sin cambios. Si se carga con un ruleset más pequeño (sin el mod que amplió la capacidad), lo que no cabe se
  descarta, con un aviso en el log cuando había algo puesto.
