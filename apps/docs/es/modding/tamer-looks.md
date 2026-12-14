# Aspecto del domador

Un paquete puede vestir al domador: piezas por ranura que cambian el modelo del domador al cargarlo. Todo es dato, en
`data/tamer_looks`, compuesto pieza a pieza como las otras tablas ([paquetes e ids](packs.md)). Sin la tabla, o sin
nada elegido, el domador es el modelo base.

## Al jugar

Si los paquetes traen piezas, la página de aspecto se abre tras las preguntas del inicio de una partida nueva (también
una Nueva partida+) y más tarde con el botón **Aspecto** de la página del jugador. Arriba y Abajo eligen una ranura,
Izquierda y Derecha (o un clic) cambian su pieza, y Enter o Esc guardan el aspecto; con mando, la palanca y el botón de
aceptar o cancelar. Cada cambio se ve al momento en el domador en el campo. Solo se muestra una ranura con piezas; el
primer y el último paso de cada ranura es el del domador base.

El aspecto se guarda con el domador (el `look` de la sección `tamer`, un mapa de ranura a id de pieza); una partida
guardada sin él carga con el domador base. El `plus_keeps` de un ruleset dice si una Nueva partida+ lo conserva
([Nueva partida+](../modules/apps/game.md#nueva-partida)).

## La tabla

```yaml
parts:
  - id: my_pack:red_shirt
    slot: shirt                 # body, skin, hairstyle, hair_colour, face, shirt, trousers, shoes o backpack
    name: my_pack.red_shirt     # clave de texto de su nombre en la página
    recolor:
      - { from: "#204080", to: "#802020", range: 24, materials: [shirt] }
  - id: my_pack:no_backpack
    slot: backpack
    name: my_pack.no_backpack
    hide: [backpack]            # materiales del modelo base, por nombre, que no se dibujan
  - id: my_pack:cap
    slot: hairstyle
    name: my_pack.cap
    add: my_pack:models/cap     # un modelo con el esqueleto del domador; sus primitivas se suman a las del domador
  - id: my_pack:tall
    slot: body
    name: my_pack.tall
    model: my_pack:models/tall  # dibuja al domador con este modelo, con el mismo esqueleto y animaciones que el base
```

Una pieza lleva cualquiera de `model`, `add`, `hide` y `recolor`. Se aplican en este orden: el `model` puesto (el de la
última ranura que tenga uno), luego cada `add`, luego cada `hide` y luego cada `recolor`.

- `recolor` mueve cada texel que esté a `range` o menos (por canal, de 0 a 255, 0 por defecto) de `from` en la
  diferencia hasta `to`, así se conserva el sombreado. Con `materials` solo cambian las imágenes de esos materiales;
  sin él, todas.
- `add` necesita el mismo esqueleto que el modelo del domador (los mismos nodos y articulaciones); una pieza que no se
  puede añadir se deja fuera con un aviso en el log y se lleva el resto del aspecto.
- Un peinado y su color son dos ranuras: `hairstyle` añade u oculta y `hair_colour` cambia el color.

El código del motor es `apps::TamerLookBook` (packages/field_scene: `TamerLooks.hpp`, `dressModel`), la página es
`ui/tamer_look` (`TamerLookController`) y el esquema es `tamer_looks.schema.json`. Las pruebas usan solo piezas
neutras (`TamerLooksTests.cpp`); el juego base no trae piezas.
