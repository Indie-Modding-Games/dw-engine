# API de historia

Los scripts de eventos del juego original llegan al motor como módulos Lua que `dwx extract` escribe en
`story/<n>.lua` ([formato](../formats/scripts.md#lua)). Cada orden del script es una llamada a la tabla `story`. Esta
página dice cómo se llaman esas funciones y las claves de sus textos, que es lo que un mod ve y puede reemplazar.

> Estado: la partida publica `story` en su VM de historia y `LuaApiVersion` es **1.10.0**: un mod la usa desde su
> script de entrada y sus eventos ([API de Lua](lua-api.md)), y los disparadores y variables caben lo que diga el
> ruleset ([capacidad](#capacidad)).
>
> **CAMBIO DE CONTRATO (2026-10-23).** `story.play_sound(ranura, sonido)` toca el sonido de la ranura (0 y 1, los
> bancos del sistema; 8, el del mapa) y sigue sin esperar; `story.set_bgm(fuente)` pone la música de la fuente (la
> reinicia aunque sea la misma; `0xFF` la para) y `story.stop_bgm(operando)` la para
> ([audio](../architecture/audio.md#64-los-efectos-en-detalle)). Antes eran marcadores que no sonaban; con ellas
> `LuaApiVersion` sube de 1.2.0 a **1.3.0**.
>
> **CAMBIO DE CONTRATO (2026-12-11).** `story.warp_to(mapa, salida, llegada)` acepta también el id de un mapa
> (`"twna01"`, `"<paquete>:<nombre>"`) además del número del original, y `story.map_number(id)` da el número de un mapa
> en esta sesión. Los mapas que añade un paquete corren su propio módulo de historia ([mapas
> nuevos](new-maps.md#historia)). Con ellas `LuaApiVersion` sube de 1.4.0 a **1.5.0**.
>
> **AÑADIDO (2026-12-11).** Llegan las [órdenes de servicio](#órdenes-de-servicio) (`teach_brains_move`,
> `clear_island_poop`, `wind_evolution_check`, `evolve_partner`, `pack_mounted`). Con ellas `LuaApiVersion` sube de
> 1.5.0 a **1.6.0**.
>
> **AÑADIDO (2026-12-12).** Llegan las órdenes del [dialecto extendido](#dialecto-extendido). Con ellas
> `LuaApiVersion` sube de 1.6.0 a **1.7.0**.
>
> **AÑADIDO (2026-12-23).** Llegan las [órdenes de figuras](#figuras) y la [vista entera](#vista-entera). Con ellas
> `LuaApiVersion` sube de 1.7.0 a **1.8.0**.
>
> **AÑADIDO (2026-12-25).** Un parche dice adónde miran las [piezas que miran a un lugar](#piezas-que-miran-a-un-lugar)
> (`faces`, `story.hours`, `story.shows_facing`). Con ellas `LuaApiVersion` sube de 1.9.0 a **1.10.0**.

## Nombres

Una función de `story` se llama como la orden del listado (`story.show_textbox`, `story.play_sound`), salvo las de esta
tabla, que la API renombra con el vocabulario del motor (especie, compañero, NPC, variable). El listado YAML
(`script/dg/<n>.yaml`) conserva los nombres originales: es el contrato con `dw1fe` y no cambia.

| Orden del listado | Función de `story` | Qué hace |
|---|---|---|
| `store_digimon_type` | `store_partner_species` | Guarda el número de la especie del compañero en una variable; 255 para una especie sin número (la de un paquete) |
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

La tabla vive en un solo sitio, `packages/formats/src/script/ScriptStoryApiNames.cpp`, y las palabras que ningún nombre generado
puede contener, en `ForbiddenNameWords` (`packages/formats/src/ScriptStoryApiNames.hpp`). Un test recorre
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
  `pack.yaml`) y el log lo dice. `original` es siempre la sección del script (o su reescritura, abajo), no la del
  parche que perdió.
- Un paquete que reescribe la historia (una expansión que cambia muchos eventos) pone sus secciones en `rewrites` en
  vez de `sections`: `return { script = 49, rewrites = { [0x51] = function() ... end } }`. Una reescritura ocupa el
  lugar de la sección del propio script, así que los parches `sections` de todos los paquetes, debajo o encima en la
  pila, siguen corriendo sobre ella y la reciben como `original`: la reescritura cambia el evento y los arreglos y
  mejoras de los otros paquetes la siguen envolviendo. Una reescritura no tiene `original` (`function()`; un parámetro
  es un error). De dos reescrituras de una sección gana la más alta, como con `sections`. Un parche puede tener las dos
  tablas; `dwx script-warps` y el editor de mapas leen ambas.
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
  (`local r = original()`). Arriba se pueden nombrar números (`local Whamon <const> = 5`) y compartir código con
  `local function say(key) ... end`, si cada llamada da valores que se conocen antes: números, textos, sumas de ellos
  o la opción de una elección. La opción puede probarse en varios `if`, y una
  prueba puede agrupar otras: `(a and b) or (c and d)`. Otros locales no (escribe la prueba en línea). Un parche así corre bien en el juego, pero
  `dwx script-warps` falla y nombra el fichero del parche y su línea. El mapa de un `story.warp_to` puede ser un
  número o el id de un mapa (`story.warp_to("my_mod:cave", 1, 0xFF)`): el id toma el número que le da la tabla de
  mapas, y uno que ningún pack tiene falla.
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

El [editor de mapas](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#eventos) escribe estos parches por ti:

1. Abre el contenido y el mapa, elige el paquete de mod en «Archivo → Destino» y enciende la capa **Eventos** (tecla
   0). El panel «Eventos» lista lo que hace el mapa al entrar, al pisar o pulsar en cada celda de disparo y al hablar
   con cada NPC, con la sección que corre y el parche que la da, si lo hay.
2. Un clic en un evento (en el panel o en el lienzo) abre su sección. En «Estructura», elige una línea y cambia sus
   campos: el texto de un diálogo, el número de un disparador, la condición de un `if`. La paleta añade comandos y
   la pestaña «Lua» deja escribir la sección a mano. Ctrl+Z deshace.
3. Ctrl+S guarda `story/patches/<paquete>_<script>.lua` con las secciones cambiadas (y las rutinas que usan, como
   rutinas privadas) y las líneas de texto en el `text/<idioma>` del paquete. Si ya había un parche del paquete para
   ese script, se edita ese.
4. Con el juego abierto y conectado ([En vivo](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#en-vivo)), «Probar» pone la historia del
   juego en el estado que la sección necesita, recarga el mapa, lleva al jugador al evento y enseña lo que cambió.

Si el cambio añade o mueve un `story.warp_to`, vuelve a sacar `field/script_warps` con `dwx script-warps` (el editor
lo hace solo si sabe dónde está `dwx`, en «Archivo → Ajustes…»). Si cambia qué NPC coloca una cabecera de mapa
(script 0), escribe también `field/npc_spawns` con `--spawns`, para que el cooperativo los muestre llegar e irse al
momento. Antes de publicar, `dwx validate` sobre el mod.

## Editar escenas con la línea de tiempo

Una escena (el jugador anda, la cámara le sigue, alguien habla) se edita mejor en el tiempo que línea a línea. En el
editor de sección, «Línea de tiempo» abre la [sección como pistas](https://github.com/Indie-Modding-Games/dw-mapper/blob/main/docs/es/mapper.md#secuencias): una por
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

## Órdenes de servicio

Órdenes que los scripts del original no tenían, para la historia propia de un paquete (un pueblo que vende servicios,
una escena que cambia al compañero). Corren en una sección como cualquier otra orden y no esperan.

| Función | Qué hace | Devuelve |
|---|---|---|
| `story.teach_brains_move()` | El compañero aprende la técnica que el curso de inteligencia le enseñaría después, como si la tirada ganara siempre; una técnica de peso 0 no se enseña nunca | el id de la técnica, o `nil` si el curso ya no tiene nada para él |
| `story.clear_island_poop()` | Desaparecen todas las cacas de la isla | nada |
| `story.wind_evolution_check()` | El compañero vive las horas que le faltan para su próxima revisión de evolución: salen de su vida y suman a su edad; el reloj, los cuidados y los stats quedan igual. La revisión corre en el siguiente frame | `"wound"`, `"no_check"` (sin revisión por delante, ya cumplida o con una evolución en espera) o `"no_life"` (las horas acabarían con su vida; no cambia nada) |
| `story.evolve_partner(id)` | El compañero evoluciona a la especie de ese id, también la de un paquete (`"my_mod:my_species"`), como la evolución de una escena | `true` si evolucionó; una especie desconocida es un error |
| `story.pack_mounted(id)` | Si hay montado un paquete con ese id | `true` o `false` |

```lua
if story.pack_mounted("my_mod") and story.money() >= 1000 then
  story.reduce_money(1000)
  story.clear_island_poop()
end
```

## Puestos

Un puesto es un mostrador que solo vende sus propios objetos, en cualquier cantidad con la caja de cantidad de la
tienda, al valor de cada objeto y sin el descuento de bebé. Los puestos son una lista en la sección `shop` del ruleset
(`rules/<id>/shop.yaml`), cada uno una lista de ids de objeto, también de un paquete:

```yaml
stalls:
  - [giant_meat]
  - [supercarrot, my_mod:radish]
```

Una sección abre uno con la rutina 264 del motor y el lugar del puesto en esa lista en la variable 254; el script
espera hasta que el jugador lo deja (salir de la lista deja el puesto, y una compra vuelve a la lista):

```lua
story.set_var(254, 1) -- var, value
story.call_routine(264)
```

Un número que la lista no tiene se cierra en el acto (el registro lo dice). Los puestos del propio juego son las ventas
de la granja de carne (`story/patches/meat_farm_207.lua`): con la opción `bulk_trades` encendida (por defecto), una vez
dada la carne del día, «Comprar» abre el puesto 1 (las verduras) o el 0 (la Carne Gigante) en vez de vender de una en
una; apagada, la granja es la del original. La rutina 261 responde 1 a la mejora 3 (cambios en lote) mientras la opción
está encendida.

## Añadidos a los mapas del original

Una entrada, un personaje o un evento que un pack pone en un mapa del original pregunta antes si los añadidos están
encendidos. La rutina 261 responde 1 a la mejora 5, y 0 mientras las opciones que cambian las reglas del original
(sobres de cartas, técnicas potenciadas, recoger cacas, bits de combate y raros errantes) están todas en su lado
clásico, como las dejan el [estilo Clásico](../architecture/game-variants.md#clásico-o-retail) y Clásico Mejorado:

```lua
story.set_var(254, 5) -- var, value
story.call_routine(261)
if story.var(254) == 1 then
  -- la entrada
end
```

La mejora 6 es la opción Mapas de la isla (`map_art`): 1 mientras los mapas renovados estén puestos. La respuesta cambia
en cuanto el jugador cambia la opción, así que se pregunta a la entrada y nunca a la salida. En cooperativo decide el
anfitrión: el invitado recibe la respuesta de la opción del anfitrión al unirse, vea los dibujos que vea.

## Entrevista de la partida nueva

La apertura hace las preguntas del original, cuya última respuesta elige el primer compañero. Un paquete puede hacer
las suyas con `data/new_game_interview.yaml` ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/new_game_interview.schema.json)):
el saludo, los nombres y las líneas del final siguen siendo las del original; solo cambian las preguntas.

```yaml
axes:                      # cada eje elige su rasgo con más puntos
  - [fire, ice]
  - [bold, calm]
questions:                 # se hacen en orden
  - id: element
    intro: my_mod.element_intro   # opcional: una línea antes de las opciones
    prompt: my_mod.element        # la primera fila de las opciones
    answers:                      # 2 o 3
      - {text: my_mod.warm, points: {fire: 2}}
      - {text: my_mod.cold, points: {ice: 2}}
results:                   # la cuadrícula: rasgos -> primer compañero
  - {id: fire_bold, traits: [fire, bold], partner: agum}
  - {id: ice_calm, traits: [ice, calm], partner: my_mod:pebble}
```

- Los textos son claves de la tabla de textos del paquete (`localization/<idioma>/my_mod.yaml`).
- Un empate en un eje se lo lleva el rasgo al que dio puntos la respuesta más reciente, y luego el primero de la lista.
  Gana el resultado con todos sus rasgos elegidos (el de más rasgos si hay varios); si no hay ninguno, el que más
  coincide. Un empate lo gana el primero de la tabla.
- Los paquetes componen la tabla por entradas: un mod añade preguntas (`my_mod:<nombre>`, que se hacen después de las
  de abajo) y reemplaza resultados por id; sus `axes` reemplazan los de abajo. Sin la tabla, o con una que no se lee
  (el log dice por qué), corren las preguntas del original.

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

## Registros y reclutas de paquete

Un añadido del motor para los paquetes cuya historia necesita más que los disparadores y variables del ruleset:

| Función | Qué hace |
|---|---|
| `story.wreg(n)` / `story.set_wreg(n, valor)` | Registros anchos 0–63, números enteros de 32 bits. Del 0 al 15 se guardan; del 16 al 63 son de usar y tirar y empiezan en 0 en cada carga |
| `story.items_with_keeper(objeto)` | Cuántos de ese objeto hay en la bolsa más los que guarda el guardián de objetos; solo los de la bolsa si no hay guardián |
| `story.recruited(id)` | Si la especie con ese id se unió a la ciudad |
| `story.set_recruited(id[, unida])` | La marca como unida (`true` por defecto) o no |

Una especie del rango de las reglas de la ciudad (`first_species`–`end_species`) se une con su disparador de recluta,
como hacen los scripts del original, así que `story.recruited("nume")` y el disparador coinciden. Cualquier otra
especie, también la de un paquete (`"my_mod:pebble"`), se guarda por id. Las dos viven en la sección `story_pack`
de la partida; una partida sin ella empieza sin ninguna.

`dwx script-warps` lee `story.recruited(id)` y `story.partner_species() == id` (o `~=`) en un `if`; cualquier otro
uso de las dos dentro de una condición es un error con su línea, y `story.set_recruited` no ejecuta nada que siga ([warps de script](../architecture/script-warps.md)).

### Dialecto extendido

Los scripts escritos para una extensión de 16 bits del intérprete del original (`ScriptDialect::Extended`,
[formato](../formats/scripts.md#dialecto-extendido)) se convierten a estas órdenes. Un paquete también puede llamarlas
a mano:

| Función | Qué hace |
|---|---|
| `story.copy_wreg(origen, destino)` | Copia un registro ancho en otro |
| `story.add_to_wreg(n, valor)` / `story.reduce_wreg(n, valor)` | Suma o resta a un registro ancho |
| `story.store_partner_species_wide(n)` | El número en el disco de la especie del compañero en el registro `n`; -1 para una especie sin número (la de un paquete) |
| `story.partner_species()` | El id de la especie del compañero (`"agumon"`, `"my_mod:pebble"`) |
| `story.load_species_model_wide`, `story.unload_species_model_wide`, `story.spawn_npc_wide`, `story.warp_to_wide` | Lo mismo que las órdenes sin `_wide` |
| `story.spawn_daily_item(objeto, columna, fila[, recogida[, mapa]])` | `spawn_item`, pero un sitio recogido queda vacío hasta el siguiente día del juego, con o sin `daily_pickups` en el ruleset. `mapa` (un id) lo pone solo en ese mapa; `recogida` no hace falta (un sitio es su mapa y su celda) |

#### Objetos por id

Toda orden o lectura que nombra un objeto acepta el número de objeto del original o el id de un objeto como texto:
`story.give_item`, `story.remove_item`, `story.spawn_item`, `story.spawn_chest`, `story.spawn_daily_item`,
`story.items` y `story.items_with_keeper`. Los objetos de un paquete no tienen un número fijo (el motor los numera
después de los del original, y el número depende de los paquetes montados), así que un script los nombra por id:

```lua
story.give_item("my_mod:claw", 1)
if story.items("my_mod:claw") >= 1 or story.items_with_keeper(39) >= 3 then
  story.remove_item("my_mod:claw", 1)
end
```

Un número solo encuentra los objetos del original; un id encuentra cualquiera. Un script convertido de un disco que
numera sus propios objetos después de los del original recibe sus ids cuando al conversor se le dan los ids de los
objetos por número (`LuaModuleName::items`, [formato](../formats/scripts.md#dialecto-extendido)); los números que no
nombra siguen siendo números.

### Figuras

Las [figuras](../formats/maps.md#figuras) de un mapa se nombran por su `id`, y `x` y `z` van en las unidades del mapa,
como en sus datos. Las órdenes solo cambian el mapa que tiene delante el jugador:

| Función | Qué hace |
|---|---|
| `story.figure_move_to(id, x, z)` | La figura se desliza hasta allí en línea recta a su `pace`. Se queda donde está si allí no cabe: hay una pared, otra figura o alguien |
| `story.figure_place(id, x, z)` | La pone allí de golpe; quien estuviera allí se aparta |
| `story.reset_figures()` | Devuelve todas las figuras del mapa a donde el mapa las tiene |
| `story.figures_moving()` | Si alguna figura sigue deslizándose. Las órdenes no esperan; `while story.figures_moving() do story.delay(1) end` sí |
| `story.ride_figure(id)` | Sienta al jugador en una figura [que se puede montar](../formats/maps.md#montar-una-figura). No pasa nada si se está moviendo o si otro jugador está encima |
| `story.leave_figure()` | Lo baja, junto a ella |
| `story.riding_figure()` | Si está sentado en alguna. Las otras dos se cumplen al final del tick: se pregunta después de un `story.delay(1)` |

En la partida de un invitado de cooperativo las órdenes se le piden al anfitrión, y la figura se mueve en todas las
partidas cuando llega su respuesta.

### Vista entera

`story.whole_view(true)` aleja la cámara hasta que se ve el mapa entero, en algo más de medio segundo, y
`story.whole_view(false)` la devuelve al jugador. También vuelve sola al terminar la sección o cambiar de mapa, así que
siempre se camina con el tamaño de costumbre. Un mapa que ya cabe en la pantalla no cambia.

```lua
story.whole_view(true)
story.delay(12)
story.show_textbox("my_mod.tower.view")
story.whole_view(false)
```

### Piezas que miran a un lugar

Un mapa en capas puede tener una pieza que mira a algún sitio por un nombre
([`faces`](../formats/map-layers.md#piezas)): una veleta, un letrero. Un parche de la historia dice adónde, en una tabla
`faces` de funciones por nombre, junto a sus `sections` o sola:

```lua
return {
  script = 12,
  faces = {
    weathercock = function()
      if story.trigger(300) then
        return nil -- nada que mirar: da vueltas
      end
      local day = (story.hours() - 6) // 24 -- un día que empieza a las seis
      return day % 2 == 0 and 90 or 225 -- grados, en el sentido del reloj desde el primer fotograma
    end,
  },
}
```

El juego pregunta cuando cambia el minuto o un disparador, así que la función lee la historia y el reloj y no cambia
nada: no hay nada que guardar, y los jugadores de una partida cooperativa ven lo mismo. No puede esperar. Una que falla es
un error en el log y la pieza da vueltas. De dos parches con el mismo nombre gana el más alto. `dwx script-warps`
no lee `faces`: nombra el parche y se detiene.

- `story.hours()` da las horas de juego enteras desde la medianoche del primer día.
- `story.shows_facing(nombre)` dice si el mapa que se ve tiene una pieza con ese nombre: con los dibujos clásicos, o en
  otro mapa, es falso, y una sección que hable de ella puede callarse.

## Lista de residentes de la ciudad

Por defecto la prosperidad cuenta el rango de números de especie del original (`rules/original/city.yaml`). El
ruleset de un paquete puede contar en su lugar una lista de residentes, cada uno con sus puntos:

```yaml
prosperity:
  mode: roster
  points_variable: 1
  residents:
    - { species: champ, points: 2 }
    - { species: "my_mod:pebble", points: 3 }
  # opcional, como en el modo de rango
  cup_variable: 3
  no_cup_from: 23
  registration_triggers: [37, 38, 39]
```

Un residente cuenta en cuanto `story.recruited(id)` es verdadero (en una lista toda especie se une por id). Los
puntos se rehacen al empezar o cargar una partida, antes de cada guardado y cuando `story.set_recruited` cambia a un
residente; en una de las variables del original la suma se queda en 255. La pestaña Ciudad de la página del jugador
enseña la lista, cada habitante por su id (`player.city.ids`), así que una especie de un pack sale con el icono y el
nombre de su propia casilla del gráfico en cuanto el gráfico la tiene.

## Estado de historia reservado

Los paquetes comparten los disparadores, las variables y los registros anchos. Un paquete dice cuáles usa su historia
en `story/reserved.yaml`, con números sueltos o rangos `[primero, último]` (los dos incluidos):

```yaml
triggers: [[717, 788], 900]
variables: [[9, 14]]
wide_registers: [[0, 3]]
```

Al empezar la sesión, dos paquetes montados que reclaman los mismos números dan un aviso en el log que nombra los dos
paquetes y el rango compartido. No se bloquea nada: la reserva es una promesa para otros autores, no un candado.

## Retos de residentes

Un añadido del motor para después del final, apagado salvo que un paquete traiga `data/resident_challenges.yaml`. Cada
medianoche después de terminar el juego, cada grupo abierto saca a uno de sus residentes que se unió a la ciudad
(`story.recruited`); la historia del paquete lo coloca y ofrece la pelea.

```yaml
rule:
  partner_percent: 25        # cada stat: la propia del retador o la del compañero más un 25 %, la mayor (máx. 9999)
  stages: same_or_lower      # same_or_lower (primero la etapa del compañero, luego hacia abajo; nadie con un bebé o en entrenamiento) o any
  no_items: true             # opcional: la bolsa queda cerrada en la pelea del retador (por defecto false)
pools:
  - { id: original }
  - { id: new, needs_all_recruited: true }   # cerrado hasta que se unan todos los residentes del grupo
residents:
  - { id: rook, species: rook, pool: original, reward: { item: meat, bits: 300 }, riddles: [moon] }
riddles:                     # opcional
  - { id: moon, prompt: riddles.moon, answers: [riddles.sun, riddles.moon_answer], correct: 2 }
```

- Cada grupo recorre sus residentes una vez por ciclo en orden aleatorio y nunca saca al del día anterior.
- Se compone por entradas como las otras tablas: un mod añade grupos y residentes o los sustituye por `id`.
- Se guarda en la sección `resident_challenges`; una partida sin ella empieza sin nadie fuera.
- Un residente con `riddles` plantea una de ellas, elegida cada día, antes de su pelea: `prompt` y `answers` son claves
  de texto y `correct` cuenta las respuestas desde 1. `story.arm_challenge` se rechaza hasta que se acierte; la
  respuesta se guarda con el día, y una partida anterior a las adivinanzas no tiene ninguna ese día.
- Con `no_items` la pelea armada empieza sin la bolsa del domador, como un combate de torneo: no se puede lanzar ningún
  objeto (`BattleRequest::noItems`, `game::battle::BattleSetup::noItems`); las demás peleas la conservan.

| Función | Qué hace |
|---|---|
| `story.challenger(grupo)` | El id del residente del grupo que está fuera hoy, o `nil` si no hay o ya se le venció |
| `story.arm_challenge(grupo)` | El siguiente combate sube las stats de cada enemigo de la especie del retador según la regla |
| `story.win_challenge(grupo)` | Da la recompensa y lo manda a casa por ese día |
| `story.lose_challenge(grupo)` | Lo marca como intentado; sigue fuera hasta medianoche |
| `story.challenge_riddle(grupo)` | La clave de texto del enunciado de la adivinanza de hoy, o `nil` si no hay o ya se acertó |
| `story.riddle_answer(grupo, n)` | La clave de texto de la respuesta `n` (desde 1), o `nil` |
| `story.solve_riddle(grupo, n)` | `true` si `n` es la respuesta correcta, lo que permite armar la pelea |

```lua
if story.challenger("original") == "rook" then
  if story.challenge_riddle("original") then
    -- plantea el enunciado con sus respuestas y luego:
    if not story.solve_riddle("original", elegida) then return end
  end
  story.arm_challenge("original")
  -- empieza el combate con el NPC y luego:
  -- story.win_challenge("original") o story.lose_challenge("original")
end
```
