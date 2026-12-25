# Capas de un mapa

El mapa de un paquete puede traer su imagen terminada en capas en vez de un solo fondo: el suelo a cada hora, lo que
tapa a los personajes, las piezas que se mueven, la luz de las lámparas y los planos de detrás y de delante. Un mapa
sin `layers.yaml` funciona como siempre, y un paquete puede tener de los dos.

```
map/<paquete>/<mapa>/data.yaml              el mapa, como siempre
map/<paquete>/<mapa>/background_day.png     su imagen reducida, de 255 colores
map/<paquete>/<mapa>/layers.yaml            las capas
map/<paquete>/<mapa>/layers/<nombre>.webp   sus imágenes (también se lee .png)
```

- `background_dusk.png` y `background_night.png` no hacen falta. La imagen reducida es la que enseña un juego más
  antiguo, y la que usa el juego, con un aviso en el registro, cuando no puede leer las capas.
- Los nombres llevan minúsculas, cifras y `_`, sin carpeta ni extensión.
- Todos los sitios y medidas van en **píxeles del fondo**, 128 por casilla, desde la esquina superior izquierda.
- `dwx validate` lee el archivo, decodifica sus imágenes y dice cuál falta o no encaja.
- Un mapa con capas es una [imagen terminada](../modding/packs.md): se enseña tal como está dibujada.

```yaml
hours:
  day: {picture: day}
  dusk: {relight: dusk, top: 1.00}
  night: {relight: night, top: 1.23}
cover: {picture: cover, near: 1500, far: 5200}
lights:
- {id: lamps, picture: lamps, strength: {day: 1, night: 1.32}, flicker: 0.05, speed: 0.7}
pieces:
- {picture: pieces, box: [120, 300, 64, 80], from: [0, 0], depth: 2210, move: swing, pivot: [152, 302], amount: 2.5}
- {picture: pieces, box: [400, 520, 90, 60], from: [64, 0], foot: [445, 578], move: sway, pivot: [445, 578], amount: 3}
far:
- {picture: sky, factor: 0.1, drift: [2, 0], repeat: true}
front:
- {picture: mist, factor: 1.2, opacity: {day: 0.6, night: 1}, breathe: 0.15}
points:
- {kind: fireflies, box: [100, 200, 500, 300], count: 24, hours: [night]}
```

## Horas

La imagen de día mide de una a cuatro veces el mapa; los mapas propios usan dos. El suelo es la imagen terminada menos
lo que se mueve y lo que cuelga por delante. Cada una de las otras horas es de una de estas dos formas:

- `relight` y `top`: una imagen de luz con la misma forma, como mucho del tamaño de la de día. La mitad basta en casi todos los
  mapas; con el tamaño de la de día no se marcan los bordes de sus sombras en nieve, arena o suelos lisos. En cada canal de los
  valores guardados, de 0 a 1, `hora = clamp((día + 0.08) * top * luz² - 0.08)`, con la luz repartida con filtro
  bilineal y elevada al cuadrado después. `top` va de 1 a 6.
- `picture`: una imagen entera del tamaño de la de día, para los mapas donde la pequeña se queda corta. Las
  piezas y los planos sin imagen de esa hora siguen necesitando su luz: `relight` y `top` van a su lado.

Sin `hours`, el suelo son los fondos con los que el mapa se dibuja de todos modos: lo que va encima (lo que tapa, las
piezas, los planos, el agua) se añade a ellos.

Un mapa con solo `day` se ve igual a todas las horas. Una hora se funde en la siguiente como en cualquier otro mapa.
Donde se puede dar un número por hora (`strength`, `opacity`), la hora que no se nombra sigue como la anterior.

## Lo que tapa

`cover` es lo que puede tapar a un personaje, una sola imagen para todas las horas, de una a cuatro veces el mapa y sin
pérdida: el alfa es cuánto tapa, con bordes suaves si quiere, y el rojo su profundidad de vista, 0 en `near` y 255 en
`far`. El juego vuelve a dibujar los píxeles del propio suelo sobre el personaje, así que la imagen no lleva colores.
Los cuadros de 32 píxeles sin nada no se dibujan. Hay que guardarla conservando el color bajo los píxeles
transparentes (`exact` en libwebp). Nunca tapa una pieza, solo a los personajes: la lámina de una pieza lleva solo lo
que se ve de ella.

Un mapa con `cover` ya no dibuja los sprites de sus `objects`, que estaban recortados de la imagen vieja. `keeps: [4, 23]`
dibuja esos de todos modos, por su puesto en `objects.instances`: una puerta que se abre, un ascensor. El juego los sigue
escondiendo, moviendo y animando como antes.

## Luces

Lo que un grupo de lámparas añade al suelo en luz lineal, `lineal(con ellas) - lineal(sin ellas)`, guardado en sRGB. Las
imágenes de las horas llevan las lámparas encendidas, `strength` veces la imagen a cada hora; el juego solo suma la
diferencia cuando su nivel no es 1, así que una lámpara en reposo es la propia imagen terminada. `flicker` es cuánto se
aparta el nivel, de 0 a 1, y `speed` cuántas veces por segundo. Un mapa lleva cuatro como mucho: las lámparas que nunca
cambian por separado van en uno. `on: false` las deja apagadas; con `trigger`, están encendidas mientras ese disparador de
la historia esté puesto.

Con `apart: true` las imágenes de las horas van sin esas lámparas y el juego las suma enteras, `strength` veces: las líneas
finas que brillan siguen nítidas sobre una imagen de luz pequeña, y una lámpara apagada no quita nada. Pon `strength` 0 en
las horas en que está apagada. Arden, quietas, también con la vida del mapa apagada. `dwx validate` avisa de una que nunca
se puede encender.

## Piezas

`box` es dónde está la pieza y `from` su esquina superior izquierda en la lámina, cuyos píxeles son los de la imagen de
día; sin `from`, la lámina va encima del mapa. `depth` es su profundidad de vista; `foot`, el píxel donde toca el suelo,
la calcula con la cámara. Una pieza con una sola imagen recibe la luz de la hora en el sitio donde descansa. Un mapa
tiene 64 piezas en movimiento como mucho; las `still` no cuentan.

| `move` | Qué hace | `amount` | Necesita |
|---|---|---|---|
| `still` | nada | | |
| `swing` | va y viene girando sobre `pivot` | grados | `pivot` |
| `sway` | se dobla desde `pivot`, que no se mueve | píxeles en la punta | `pivot` |
| `spin` | gira sin parar sobre `pivot` | | `pivot` |
| `bob` | sube y baja | píxeles | |
| `drift` | va y vuelve | píxeles, `[x, y]` | |
| `turn` | pasa los fotogramas de la lámina, uno al lado del otro hacia la derecha | | `frames`, de 2 a 64 |

`speed` es veces por segundo y `phase`, de 0 a 1, en qué punto del movimiento empieza. Un `turn` de muchos fotogramas, o
anchos, puede llevarlos en filas, con `columns`, cuántos van en cada una: algunos teléfonos no aceptan imágenes de más de
4096 píxeles de ancho.

Tres claves hacen que una pieza reaccione. Con `trigger` solo se mueve mientras ese disparador de la historia esté puesto,
y si no, frena hasta pararse: una válvula en el `story.lua` del mapa pone el disparador, y la rueda gira y sus lámparas se
encienden. Con `shy`, en píxeles, un jugador que se acerca más que eso la manda igual de lejos y fuera de la vista, y
vuelve un rato después de que se vaya: peces, pájaros, cangrejos. Con `object`, el puesto de un sprite en los
`objects.instances` del mapa, la pieza hace de ese sprite: se ve solo cuando el juego lo enseñaría y va adonde un guion lo
mueva, con lo que tapa. Un edificio que llega al crecer la ciudad, un cofre que desaparece, un ascensor. `unless` es lo
contrario: la pieza se ve solo mientras ese sprite no está, como el suelo que un edificio deja vacío. Una pieza puede
llevar las dos, de dos sprites. Ninguna cambia por dónde se camina.

Un `turn` cuyos fotogramas son las direcciones a las que algo puede mirar, en el sentido del reloj, puede llevar
`faces`, un nombre: una veleta, un letrero, un catalejo. Un
[parche de la historia](../modding/story.md#piezas-que-miran-a-un-lugar) dice a cuántos grados mira ese nombre, contados
desde el primer fotograma, y la pieza gira hasta ahí por el lado corto en cosa de segundo y medio, se pasa un poco y
vuelve. Espera a llevar un segundo a la vista, para que se la vea girar. En otro mapa con el mismo nombre, o más tarde
en el mismo, gira desde donde se la vio por última vez. Mientras no haya nada que mirar da vueltas a su `speed`. Enseña
una sola dirección cada vez, nunca una mezcla de dos, así que hacen falta 32 fotogramas para que se vea suave.

## Planos

Los planos `far` van detrás del suelo, desde el más lejano, y se ven donde la imagen de día es transparente. Los `front`
van por encima de los personajes.

| Clave | Qué es | Si falta |
|---|---|---|
| `factor` | Cuánto se desliza por cada píxel del suelo: menos de 1 está más lejos y más de 1 más cerca | 1 |
| `scale` | Sus píxeles por píxel del fondo | los que la tienden sobre el mapa si tiene su forma, y si no, los de la imagen de día |
| `offset` | A qué distancia del centro del mapa está, `[x, y]` | `[0, 0]` |
| `drift` | Píxeles por segundo, `[x, y]` | `[0, 0]` |
| `repeat` | Si continúa hacia los lados | `false` |
| `horizon` | La fila del fondo donde una capa plana de nubes se junta con la lejanía; cuanto más cerca está una fila, más despacio se desplaza | el plano va de una pieza |
| `opacity` | De 0 a 1, un número o uno por hora | 1 |
| `breathe` | Cuánta de su opacidad va y viene | 0 |

Un plano está en su sitio cuando la cámara está en el centro del mapa, así que tiene que ser más grande que el mapa en
`(mapa - pantalla) * |1 - factor|`.

Un techo de nubes, o un mar de ellas visto desde arriba, es una sola capa plana: lo cercano pasa más rápido que lo
lejano. Con `horizon` cada fila lleva el `drift` completo en la fila de la imagen más lejana al horizonte y nada en el
horizonte, que queda fuera de la imagen. La imagen es esa capa desenrollada: una fila que va a la mitad de velocidad se
guarda el doble de ancha, desde el centro de la imagen hacia los lados. Un plano así se repite y solo se desplaza hacia
los lados.

## Puntos

`fireflies` (luciérnagas), `dust` (polvo) y `leaves` (hojas), hasta 200 en una caja (`box`), a las horas de `hours` o a
todas.

## Agua

`water` es el agua viva del mapa: olas, red de luz en el fondo, anillos y destellos. Sus medidas son unidades de medio
personaje (175 del mundo) y sus sitios, píxeles del fondo.

| Clave | Qué es | Si falta |
|---|---|---|
| `shore` | La imagen de la orilla, sin pérdida y con colores exactos | hace falta |
| `kind` | `sea` (mar): olas que llegan y rompen, dibujadas sobre `bed`; `lake` (lago): olas pequeñas; `river` (río): las lleva `flow`; `still` (quieta) | hace falta |
| `level` | La altura de la superficie sobre el suelo | hace falta |
| `along` | El largo de orilla donde el azul está lleno | hace falta |
| `bed` | El mapa sin su agua, una imagen o una por hora | solo lo necesita `sea` |
| `flow` | Píxeles por segundo, `[x, y]` | `[0, 0]` |
| `stands` | Lo que está de pie en el agua, `[x, y, radio]` | nada |
| `calm` | Tramos de orilla adonde no llegan las olas, `[x0, y0, x1, y1]` | ninguno |
| `glint` | Dónde cae la luz del sol o de la luna, `[x, y]` | en ningún sitio |
| `seed` | Otro número, otras olas | 1 |

En `shore`, el rojo es a qué distancia está la línea de la orilla, `(unidades + 6) / 14`, más dentro del agua; el verde
es la subida en tierra, hasta 6, y la profundidad en el agua, hasta 3; el azul es en qué punto de la orilla está el
píxel, hasta `along`; la transparencia es dónde se ve el agua. Todos en una sala ven las mismas olas: salen de `seed` y
del reloj común.

## Agua que corre

`flows` mueve el agua pintada que no es plana: una cascada que baja, un remolino que gira. Las imágenes de cada hora
conservan esa agua pintada y quieta; con esto, el juego la dibuja otra vez encima, en movimiento. Un mapa tiene 16 como
mucho.

```yaml
flows:
  mask: flows
  falls:
  - {picture: fall_1, box: [236, 144, 70, 114], speed: 100}
  whirls:
  - {picture: whirl_1, centre: [695, 494], radius: [80, 65], eye: [694, 508], speed: 0.125}
```

`mask` es una imagen con la forma del mapa, sin pérdida y con colores exactos: el rojo es dónde se ve el agua, con bordes
suaves y nada donde algo está delante, y el verde es cuánta luz tiene ahí, 128 si es la de su imagen. Una cascada o un
remolino sin nada en la máscara es un error.

Cada imagen es solo el agua, desenrollada de modo que su borde derecho sigue en el izquierdo, porque a lo largo es hacia
donde va el agua. En una cascada eso es hacia abajo, y hacia abajo en la imagen es a lo ancho de la cascada, de izquierda
a derecha; `length` es cuántos píxeles de la cascada cubre, la altura de su `box` si se omite, y `speed` va en píxeles por
segundo. En un remolino, a lo largo es una vuelta, en el sentido del reloj desde la derecha, y hacia abajo es desde `eye`,
donde se ve el fondo del embudo, hasta el borde, cuyo centro es `centre` y cuyo tamaño a lo ancho y a lo alto es
`radius`; `speed` va en vueltas por segundo, y un número menor que 0 lo gira al revés.

Usan el mismo reloj que el agua, y se quedan quietas, como están pintadas, cuando la vida del mapa está apagada. La
imagen de luz de una hora tiene que ser suave donde está la máscara, o las líneas pintadas a esa hora se quedan atrás.

Esquema: `packages/content/schemas/map_layers.schema.json`. Lector: `parseMapLayers` y `loadMapLayers` en
`packages/engine/assets`.
