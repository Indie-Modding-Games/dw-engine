# Crear una especie nueva, paso a paso

De una carpeta vacía a tu especie caminando en el juego. Hace falta el launcher con el juego instalado, una
herramienta 3D que exporte glTF binario (`.glb`), como Blender, y un editor de texto. Cada fichero se describe en
[especies](species.md); esta página es el orden en que hacerlos. El ejemplo es
[`sample.pebblemon`](https://github.com/Indie-Modding-Games/dw-engine/tree/main/packages/content/examples/species/sample.pebblemon),
un campeón inventado al que el rookie base puede evolucionar: empieza desde una copia suya.

Una especie trae solo tu propio trabajo: nunca datos, modelos, imágenes ni textos sacados del original
([política de assets](../legal/assets.md)).

## 1. Copia el ejemplo y elige un id

El id es `autor.nombre`: tu nombre o apodo, un punto y el nombre de la especie, cada parte en minúsculas, dígitos y
`_`. La carpeta tiene que llamarse exactamente como el id. Aquí es `myname.cragmon`:

```text
myname.cragmon/
  species.yaml       # obligatorio
  model.glb          # obligatorio
  contract.yaml      # obligatorio
  text/en.yaml       # obligatorio
  text/es.yaml       # opcional, uno por idioma
  evolution.yaml     # opcional
  chart.yaml         # opcional
  icon.png           # opcional
  sounds/*.ogg       # opcional
```

Copia la carpeta del ejemplo, renómbrala y cambia el id dentro de `species.yaml` por el mismo texto.

## 2. Los datos: `species.yaml`

```yaml
format: 1
id: myname.cragmon
level: 4                  # 0 huevo, 1 bebé, 2 en entrenamiento, 3 rookie, 4 campeón, 5 definitivo, 6 mega
type: 1
size: { radius: 90, height: 180 }
stats: { hp: 900, mp: 600, offense: 110, defense: 160, speed: 80, brains: 120 }
care:
  hunger_hours: [7, 12, 18]
  energy_cap: 60
  energy_usage: 2
  poop_timer: 20
  poop_size: 6
  favorite_food: meat
  weight: 25
  view: { x: 600, y: 200, z: -2000 }
```

`format`, `id` y `level` son obligatorios; el resto lleva los valores del ejemplo hasta que lo ajustes. `stats` son
las estadísticas hacia las que sube una evolución a ella, `size` es su cuerpo para las colisiones (que cuadre con tu
modelo) y `care` sus horas de hambre, energía y baño. Añade `moves:` (como mucho 16 ids de técnica) para elegir sus
técnicas, y `requires:` con los ids de otras especies sin las que no puede estar. `specialties: [3]` elige sus
especialidades (fuego si no se pone), y `finisher:` le da un remate propio, nombrado en sus textos
([especialidades y remate](species.md#especialidades-y-remate)).

`care: { free: true }` crea un compañero sin cuidados: nunca tiene hambre (rechaza la comida, que se queda en la
bolsa; las medicinas y los objetos de evolución siguen funcionando), sueño, cansancio, enfermedad ni heridas, nunca
necesita el baño, mantiene la disciplina en 100 y nunca se enfurruña. Felicitar y Regañar salen en gris. Sigue
envejeciendo y muere de vejez como siempre. Si no se pone, `free` es falso y los cuidados son los de cualquier otra
especie.

El estilo chibi del juego (activo por defecto) dibuja un modelo que no es del juego original con las proporciones del
original, la cabeza más grande y los miembros más cortos, conservando su tamaño. Si tu modelo ya está estilizado,
añade `chibi: false` y se dibuja siempre como lo hiciste; el ajuste chibi del jugador sigue decidiendo para los demás
modelos. El registro del juego dice qué decidió el estilo para tu modelo (`chibi style: .../<autor>/<nombre>/model ...`).

## 3. El modelo: `model.glb`

Una malla con skin sobre un solo esqueleto, exportada como glTF binario. Mantén el tamaño de los modelos del juego: el
ejemplo mide 180 unidades, y `size` en `species.yaml` debe cuadrar con el tuyo. La textura va dentro del `.glb`, como
PNG de 2048 × 2048 como mucho (una mayor se rechaza al instalar el zip); 1024 × 1024 sobra para un compañero, y hasta
512 × 512 el juego la afila con su escalador.

El compañero reproduce cinco animaciones, con estos nombres y números:

| Animación | Cuándo se reproduce |
|---|---|
| `anim_00` | Quieto |
| `anim_01` | Quieto, cansado, con sueño, herido o enfermo |
| `anim_02` | Caminando |
| `anim_03` | Caminando, cansado, con sueño, herido o enfermo |
| `anim_04` | Corriendo |

Está cansado desde 80 de cansancio. Las animaciones de caminar y correr pueden quedarse en el sitio: si los clips del
modelo no tienen movimiento de raíz, el juego mueve al compañero a sus propias velocidades de caminar y correr, en el
campo y en combate. Cualquier otro clip que reproducen los compañeros del juego es opcional: añádelo con el mismo nombre
y número y el juego lo reproduce; si falta, el juego reproduce una copia del clip más cercano que tenga el modelo. La
copia de un clip en bucle hace una sola pasada donde el clip del juego termina (*una vez*), así una escena que espera al
clip sigue. Los ticks van a 20 por segundo; la columna del compañero inicial dice cuánto dura su clip y si va en bucle
(*bucle*) o termina (*termina*), una buena guía para el tuyo.

| Animación | Cuándo se reproduce | Compañero inicial | Sin ella |
|---|---|---|---|
| **Campo** | se para junto al jugador y muestra su primera necesidad, o su ánimo si no tiene ninguna | | |
| `anim_05` | Contento (31 de felicidad o más) | 67, termina | `anim_00` |
| `anim_07` | Descontento (felicidad por debajo de -30) | 93, termina | `anim_00` |
| `anim_14` | Herido o enfermo | 21, bucle | `anim_01` |
| `anim_15` | Con hambre | 97, termina | `anim_01` |
| `anim_16` | Con ganas de ir al baño | 45, termina | `anim_01` |
| `anim_17` | Con sueño | 51, termina | `anim_01` |
| `anim_18` | Cansado | 21, bucle | `anim_01` |
| `anim_19` | Enfurruñado | 11, bucle | `anim_00` |
| **Cuidados** | | | |
| `anim_08` | Come: una comida que acepta, un montón de caca | 51, termina | `anim_00` una vez |
| `anim_09` | Se tumba a dormir | 25, termina | `anim_01` una vez |
| `anim_10` | Se agacha: el baño, una caca en el suelo | 51, termina | `anim_01` una vez |
| `anim_11` | Se alegra: elogiado, una comida que le gusta, el bostezo antes de dormir, el final de una evolución o de un renacer | 51, termina | `anim_05`, si no `anim_00` una vez |
| `anim_12` | Se asusta: regañado, tras una caca en el suelo, el estallido antes de evolucionar o al morir | 41, termina | `anim_07`, si no `anim_01` una vez |
| `anim_13` | Rechaza una comida | 41, termina | `anim_07`, si no `anim_00` una vez |
| `anim_25` | Regañado justo después de rechazar o de una caca en el suelo | 10, se queda en su último tick | `anim_12`, `anim_07`, si no `anim_01` |
| **Gimnasio** | | | |
| `anim_22` | Aprende en el curso de inteligencia | 25, termina | `anim_00` una vez |
| `anim_27` | Levanta peso en el curso de PV | 21, bucle | `anim_00` |
| `anim_12`, `anim_37`, `anim_46` | Medita (PM), se protege (defensa), golpea (ataque) | como abajo | como abajo |
| **Muerte** | el fundido, la disolución y los tiempos son efectos | | |
| `anim_44` | Se levanta por última vez, cuando muere sin vidas | 21, termina | `anim_00` una vez |
| `anim_28` | Renace, como el nuevo bebé | 21, termina | `anim_11`, `anim_05`, si no `anim_00` una vez |
| **Combate** | | | |
| `anim_33` | En guardia | 17, bucle | `anim_00` |
| `anim_34` | En guardia, débil: PV a un quinto o menos, envenenado, aturdido, aplastado | 21, bucle | `anim_01` |
| `anim_35` | Camina, débil | 17, bucle | `anim_03`, si no `anim_02` |
| `anim_36` | Camina | 13, bucle | `anim_04`, si no `anim_02` |
| `anim_37` | Bloquea un golpe | 9, termina | `anim_00` una vez |
| `anim_40` | Recibe un golpe | 41, termina | `anim_01` una vez |
| `anim_41` | Recibe un golpe por la espalda | 41, termina | `anim_40`, si no `anim_01` una vez |
| `anim_42` | Pose de victoria | 51, termina | `anim_11`, `anim_05`, si no `anim_00` una vez |
| `anim_43` | Cae, fuera de combate | 21, termina | `anim_01` una vez |
| `anim_46` a `anim_61` | La técnica de la ranura 1 a 16 de sus `moves`; un remate se queda en su primer tick mientras carga | 25 a 41, termina (8 ranuras) | `anim_46`, si no `anim_00` una vez |

Una evolución reproduce `anim_12` en la forma vieja y `anim_11` en la nueva; la ruptura del cuerpo, la luz y la cámara
son efectos, no clips. No se pide ningún otro número de clip.

El juego encuentra cada clip por el número de sus `extras` de glTF, así que cada animación los lleva. La de reposo del
ejemplo, a 20 ticks por segundo, de 2 ticks, en bucle para siempre:

```json
{ "name": "anim_00",
  "extras": { "id": 0, "ticksPerSecond": 20, "tickCount": 2, "frameCount": 2, "endsInLoop": true,
              "loops": [{ "firstTick": 0, "lastTick": 1, "count": 255 }] } }
```

- Hornea una clave por tick (en Blender, pon la escena a 20 fps y exporta con *Always Sample Animations*):
  `tickCount` y `frameCount` son entonces el número de fotogramas.
- Un clip en bucle necesita `endsInLoop: true` y un último bucle que termine en su último tick; `count: 255` es para
  siempre.
- Solo claves lineales o escalonadas; sin shape keys.

En Blender, pon a cada acción estos valores como propiedades personalizadas y exporta con *Include › Custom
Properties* activado: acaban en los `extras` de la animación. Una lista como `loops` se pone más fácil desde la
consola de Python de Blender:

```python
action = bpy.data.actions["anim_00"]
action["id"] = 0
action["ticksPerSecond"] = 20
action["tickCount"] = action["frameCount"] = 20
action["endsInLoop"] = True
action["loops"] = [{"firstTick": 0, "lastTick": 19, "count": 255}]
```

## 4. El contrato: `contract.yaml`

Dice qué esqueleto y qué animaciones tiene el modelo:

```yaml
model: model.glb
skeleton: "myname:cragmon"
joint_parents: [-1, 0, 1, 1]
animations: [anim_00, anim_01, anim_02, anim_03, anim_04]
```

`skeleton` es tu id con dos puntos. `joint_parents` tiene una entrada por hueso del skin, en el orden del skin: el
índice de su hueso padre, o `-1` para la raíz. Este script (Python 3, nada que instalar) imprime las dos listas a
partir de tu modelo, para pegarlas:

```python
import json, struct, sys

data = open(sys.argv[1], "rb").read()
gltf = json.loads(data[20:20 + struct.unpack("<I", data[12:16])[0]])
joints = gltf["skins"][0]["joints"]
parent = {child: n for n, node in enumerate(gltf["nodes"]) for child in node.get("children", [])}

def parent_joint(joint):
    node = parent.get(joint)
    while node is not None and node not in joints:
        node = parent.get(node)
    return -1 if node is None else joints.index(node)

print("joint_parents:", [parent_joint(j) for j in joints])
print("animations:", [a.get("name") for a in gltf.get("animations", [])])
```

```sh
python3 contract_lists.py myname.cragmon/model.glb
```

## 5. Los textos: `text/<idioma>.yaml`

`text/en.yaml` es obligatorio; añade `de`, `es`, `fr`, `ja`, `ko`, `pt`, `ru` o `zh` si quieres. Un idioma sin
fichero muestra el texto en inglés.

```yaml
name: "Cragmon"
description: "Un campeón de piedra que vigila los caminos de montaña."
finisher: "Triturarrocas"      # solo con un finisher: en species.yaml
```

## 6. Opcional: evolución, tabla e icono

`evolution.yaml` la conecta con otras especies. Las especies base se nombran por su id sin autor (`agum` es el rookie
base); las tuyas y las de otros modders, por su id completo. Esta arista deja que el rookie base evolucione en ella:

```yaml
from:
  - species: agum
    requires: { stats: { defense: 100, brains: 100 }, care_mistakes: { max: 3 }, weight: 25, battles: { min: 5 } }
    priority: 40
```

Usa `to:` para las especies en las que evoluciona. `requires` admite `stats`, `care_mistakes: {max}`, `weight`,
`discipline`, `happiness`, `battles: {min | max}` y `techniques`; una `priority` más alta pone la arista antes que las
demás de la misma especie. Una arista cuyo otro extremo no está instalado simplemente se deja fuera.

Un Mega (`level: 6`) se alcanza igual, con una arista desde un ultra: ese ultra revisa otra vez a las 120 horas de su
contador, y los `requires` de tu arista deciden si evoluciona ([niveles](species.md#niveles)):

```yaml
from:
  - species: mgdr
    requires: { stats: { offense: 400, speed: 350 }, care_mistakes: { max: 5 }, battles: { min: 50 } }
```

`chart.yaml` coloca su casilla en la tabla de evoluciones junto a otra especie:

```yaml
near: agum
```

`icon.png` es el icono de la tabla: 32x16 píxeles, el icono normal en la mitad izquierda y el iluminado en la derecha,
16x16 cada uno. Sin él, la casilla toma prestado el icono de la especie junto a la que está.

## 7. Opcional: sonidos

Sin sonidos tu especie toma prestados los genéricos. Para darle los suyos, pon archivos Ogg Opus en la carpeta y
nómbralos en `species.yaml` por clave de sonido ([las claves y qué toca cada una](species.md#sonidos)):

```yaml
sounds:
  like: piyo                  # opcional: una especie base cuyos sonidos suenan donde no tienes uno
  happy: sounds/happy.ogg     # voz: contento, animando, la pose de victoria
  cry: sounds/cry.ogg         # cuerpo: la pose de victoria, animando
  step: sounds/step.ogg       # común: andar y correr
```

- **Los eventos.** Voces: `sleep`, `happy`, `scolded`, `refuse`, `complain`. Cuerpo: `cry`, `charge`, `attack`.
  Comunes: `step`, `eat`, `hit`, `fall`, `poop`. Dale un archivo a cualquiera; el resto toca el sonido de la especie
  de `like`, o el genérico.
- **`like` solo** (`sounds: { like: piyo }`) le da todos los sonidos de esa especie base.
- **Un clip que no hiciste** sigue sonando: la copia que lo sustituye (paso 3) suena el sonido del evento en su
  primer tick, así que un archivo `happy` se oye aunque no haya clip contento.
- **Cuándo suena.** Un sonido suena en el tick de un clip que lo marca, en los `extras` de la animación (en Blender:
  una propiedad personalizada de la acción, como `loops`). Para los pasos, marca los ticks en que un pie toca el suelo
  en los clips de andar y correr:

  ```python
  bpy.data.actions["anim_02"]["sounds"] = [{"tick": 3, "sound": "step"}, {"tick": 11, "sound": "step"}]
  ```

- **El formato y los límites.** Ogg Opus, mono o estéreo, como mucho 1 MB y 10 segundos, grabado a 8–48 kHz, nombres
  de archivo con `a-z`, `0-9`, `_` y `/`. Por ejemplo, `ffmpeg -i happy.wav -c:a libopus -b:a 48k sounds/happy.ogg`.
- **Obra tuya.** Graba o crea los sonidos tú; nunca los recortes del juego original ni del trabajo de otros
  ([política de assets](../legal/assets.md)).

## 8. Comprímela en zip

El zip lleva la carpeta de la especie en su raíz (o directamente los ficheros de la carpeta). Solo ficheros `.yaml`,
`.glb`, `.png` y `.ogg`; como mucho 256 ficheros y 64 MB.

```sh
zip -r myname.cragmon.zip myname.cragmon
```

En Windows, clic derecho en la carpeta y *Enviar a › Carpeta comprimida (en zip)*. No comprimas una carpeta padre que
tenga la de la especie un nivel más abajo.

## 9. Instálala en el launcher

Abre la pestaña **Especies** del launcher y suelta el zip en el recuadro, o pulsa **Instalar desde .zip…**. El
launcher lo revisa en el momento: la carpeta con el nombre de su id, `format: 1`, un id y un nivel válidos, los
ficheros obligatorios, un `.glb` de verdad, sus texturas de 2048 × 2048 como mucho y los archivos de `sounds`. Si algo
falla, el mensaje dice qué parte (por ejemplo `folder:not-the-id`); corrígelo e instala de nuevo, lo que reemplaza la
copia anterior.

Una especie instalada queda encendida y va la última en el orden de carga. Usa el interruptor para apagarla y las
flechas para moverla: cuando dos especies declaran la misma arista de forma distinta, gana la que carga después.

## 10. Juega y lee el informe de carga

Pulsa **Jugar** y empieza o carga una partida: el juego carga las especies encendidas. Al volver a la pestaña
**Especies**, su **Informe de carga** dice qué se dejó fuera la última vez y por qué:

| Nota | Qué significa | Qué hacer |
|---|---|---|
| `disabled` | La carpeta no se pudo leer, o falta una especie que `requires` | Lee el motivo: un error de YAML, una clave que el formato no conoce, un fichero por encima de los límites |
| `pruned` | Un extremo de una arista no está instalado | Instala la otra especie o quita la arista |
| `conflict` | Otra especie declara la misma arista de otra forma | Mueve después en el orden la que debe ganar |
| `fallback` | La especie de un compañero guardado no está instalada | Instálala de nuevo; la partida la conservó |
| `fallback` (`species_sound`) | Un archivo de sonido no sonó, o `like` no nombra una especie base: suena el siguiente | Lee el motivo: un archivo que falta, que no es Ogg Opus o que pasa los límites |

"Todo se cargó" significa que el juego lo tomó todo.

## 11. Mírala en el juego

- **La forma rápida.** En una partida, pulsa Ctrl+Shift+F9 a la vez para abrir el menú de desarrollo y usa
  *Evolucionar*: tu especie está en la lista. Camina para ver las animaciones de reposo, caminar y correr.
- **La forma de verdad.** Cría la especie de su arista `from:` (el rookie base en el ejemplo) hasta que cumpla los
  requisitos de `evolution.yaml`, y deja que evolucione.

Si se queda quieta sin mover el cuerpo, falta una animación o no tiene `id` en sus `extras`; si el modelo se ve
enorme, diminuto o girado, compara su tamaño y orientación con el `model.glb` del ejemplo y exporta de nuevo. Cambia
la carpeta, comprímela e instálala otra vez: el siguiente arranque del juego toma la versión nueva.

## 12. Opcional: haz un huevo

Un huevo deja que tu bebé nazca cuando un compañero renace ([huevos](species.md#huevos)). Es una carpeta de especie
más, con nivel 0, `text/en.yaml` y un `evolution.yaml` que nombra al bebé:

```yaml
# myname.cragegg/species.yaml
format: 1
id: myname.cragegg
level: 0
stats: { hp: 100, mp: 120, offense: 8, defense: 8, speed: 8, brains: 8 }   # el bebé nace con estas
shell: 1                  # sin egg.png: a qué huevo base se parece, 0 a 3
```

```yaml
# myname.cragegg/evolution.yaml
to:
  - species: myname.cragling   # una especie de nivel 1
```

Todos los huevos son el mismo huevo que los base, y el tuyo trae solo su pintura. Para un aspecto propio, añade un
`egg.png` de 128x64: su cáscara envuelta en el huevo como un mapa del mundo ([la piel del
huevo](species.md#la-piel-del-huevo) explica la distribución y trae una plantilla para pintar encima). El juego la pone
en el huevo de la caja, en la escena del renacer y en los pedazos que salen volando al nacer, y dibuja con ella su icono
de la caja. No añadas un `model.glb`: el lanzador rechaza un huevo que lo tenga (`model.glb:egg`), y un `egg.png` que no
sea un PNG de 128x64 (`egg.png:size`, `egg.png:not-png`). Comprímelo e instálalo como cualquier especie; tras una
muerte, la caja de huevos lo ofrece después de los cuatro huevos base.
