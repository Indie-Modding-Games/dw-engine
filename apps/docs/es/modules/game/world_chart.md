# world_chart

El mapa del mundo sin pantalla (`dwe::game::world_chart`, capa `game`): lo que dibujan los paquetes, lo que el jugador conoce y todo lo que la pantalla pregunta mientras se mueve. Depende de `core` y `assets`. Lo dibuja [la pantalla del juego](../apps/game.md#mapa-del-mundo).

## El archivo del mapa

Cada paquete puede llevar un `world_map/chart.yaml` (esquema `world_chart.schema.json`). Un punto es `[x, y]` en unidades del dibujo de la isla, que mide 160 x 100, con la y hacia el sur; una caja es `[x, y, ancho, alto]`.

| Sección | Qué guarda |
|---|---|
| `zones` | Las zonas: `id`, `name` (una posición de `main.map_names` o la clave de un texto), `about`, `main` (el lugar que la representa de lejos), `at` (dónde está su punto) y `outlines`, un polígono por parte |
| `places` | Los puntos de cerca: `id`, `zone`, `at`, `name`, `services`, y `below` o `inside` con el lugar del que cuelgan |
| `roads` | De un lugar a otro por `path`. `kind`: `walk`, `maze`, `mine`, `tunnel`, `boat`, `bird`, `lift`, `fall`, `inside` |
| `maps` | Dónde está cada mapa: `{place, at}`. Varios mapas pueden compartir lugar |
| `lands` | Lo que enseña el nivel del mundo: `name`, `about`, `at`, `box` y la ruta `seaway` que lleva hasta allí |
| `pictures` | El dibujo: `image`, `box` y, para el detalle, `tiles` |

`services` es lo que buscan los filtros: `toilet`, `shop`, `save`, `bird`, `arena`, `restaurant`, `cards`, `training`, `boat`, `drinks`, `fishing`, `play`.

Un `maze` se dibuja, pero ninguna ruta lo cruza. Un `fall` va en un solo sentido. Un `bird` sale solo de la parada desde la que vuela el jugador.

`packages/tooling/art/make_world_chart.py` escribe el archivo a partir de los datos del propio dibujo.

### Dibujos y piezas

Un dibujo es una textura del paquete sobre su `box`. Con `tiles: {columns, rows, from_scale}` tiene además piezas con detalle, llamadas `<image>_<columna>_<fila>`; la pantalla carga solo las que enseña, y solo a partir de `from_scale` píxeles por unidad. Hay dos texturas más, opcionales: `<image>_sea`, blanca donde el dibujo es agua, que toma el color de mar de la piel, y `<image>_clouds`, que se dibuja encima desde lejos.

La isla es un dibujo propio del equipo, hecho a partir de un terreno creado para este mapa: nada en él sale del disco. Sus 28 archivos ocupan 5,6 MB en KTX2, y el mayor 0,6 MB.

## Un paquete añade al mapa

El mapa base se une con el de cada paquete que se juega ahora, en el orden de los paquetes. Lo que tiene el mismo `id` lo reemplaza; dos caminos son el mismo si coinciden sus extremos y su tipo, y un mapa se muda a su último sitio. Las imágenes grandes van debajo de las pequeñas, así el mar de una capa queda bajo la isla. Una capa que nombra un lugar o una zona que nadie tiene se deja fuera con un aviso, y el resto del mapa sigue.

Un paquete montado pero no activo no añade nada: `activeChart(layers, packActive)` hace esa única pregunta por cada paquete.

Este mapa cuelga una cueva propia debajo de un lugar del mapa base:

```yaml
zones:
  - {id: ember_cave, name: ember_map.cave, about: ember_map.cave_about, main: ember_hall, at: [13, 62]}
places:
  - {id: ember_hall, zone: ember_cave, at: [13, 62], name: ember_map.hall, services: [save], below: betl04}
roads:
  - {from: betl04, to: ember_hall, kind: lift, path: [[11.16, 58.76], [13, 62]]}
maps:
  ember01: {place: ember_hall, at: [13, 62]}
pictures:
  - {image: world_map/ember_ground, box: [6, 55, 14, 12]}
```

Un paquete que añade una tierra en `lands` lejos de la isla abre el nivel del mundo, por encima del de la isla.

## Lo que el jugador conoce

`RoadNetwork::known(mapas visitados, mapa actual)` da los lugares y zonas de los mapas en los que ha estado, y lo que queda a un camino de ellos. Lo demás es niebla (`fogOver`: una máscara de cuatro puntos por unidad, limpia alrededor de lo conocido y más fina sobre lo siguiente) y no tiene nombre.

`route` es el camino más corto por lugares conocidos, en unidades del mapa. `nearestIn` elige el lugar de una zona con el camino más corto.

## Cámara

`Frame` dice cómo cabe el mapa en una pantalla, `View` desde dónde se ve y `Camera` lo mueve. La escala de inicio encaja la isla; por debajo de 0,66 de ella el mapa está en el nivel del mundo, y por encima de 2, en el de zona. Lo más cerca que llega enseña el dibujo píxel a píxel. El zoom deja quieto el punto bajo el cursor y se alcanza en los fotogramas siguientes; un arrastre sigue con el 93,5 % de su velocidad en cada fotograma a 60 Hz; pasado un borde, el arrastre va más lento y la vista vuelve.

## Moverse por el mapa

`Browser` guarda la cámara y la `Selection`: lo que el jugador señala y lo que ha elegido. `point` recibe el puntero y `step` las flechas o la palanca, que van al punto más cercano hacia ese lado y lo traen a la vista. `enter` entra en una tierra o una zona y abre de cerca la ficha de un lugar; `back` cierra la ficha, luego sube de nivel, y avisa cuando ya no queda de dónde volver. `goHome` va al jugador y `find` a lo que encontró una búsqueda.

`Plan` guarda la meta y el camino hasta ella. La meta de una zona es su lugar más cercano, elegirla otra vez la quita, y termina cuando el jugador llega. `Filters` guarda lo que busca: `passes` dice qué puntos siguen encendidos. `searchChart` no distingue mayúsculas ni tildes, y `lettersAfter` da las letras que pueden seguir, para quien escribe sin teclado.

## Nombres

`placeLabels` prueba los sitios alrededor de cada punto, primero las zonas con más mapas. Un nombre solo va donde su propio punto es el más cercano, y nunca sobre el edificio de otra zona. De los sitios libres toma el que menos tapa los caminos (`LabelGround`). El nombre de una zona puede tapar una parada pequeña si no hay nada mejor, nunca un punto grande, una marca ni otro nombre; si tampoco cabe, espera a que el jugador se acerque. Dos puntos con el mismo nombre comparten uno.
