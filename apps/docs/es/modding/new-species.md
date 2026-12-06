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
```

Copia la carpeta del ejemplo, renómbrala y cambia el id dentro de `species.yaml` por el mismo texto.

## 2. Los datos: `species.yaml`

```yaml
format: 1
id: myname.cragmon
level: 4                  # 1 bebé, 2 en entrenamiento, 3 rookie, 4 campeón, 5 definitivo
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
técnicas, y `requires:` con los ids de otras especies sin las que no puede estar.

## 3. El modelo: `model.glb`

Una malla con skin sobre un solo esqueleto, exportada como glTF binario. Mantén el tamaño de los modelos del juego: el
ejemplo mide 180 unidades, y `size` en `species.yaml` debe cuadrar con el tuyo. La textura va dentro del `.glb`.

El compañero reproduce cinco animaciones, con estos nombres y números:

| Animación | Cuándo se reproduce |
|---|---|
| `anim_00` | Quieto |
| `anim_01` | Quieto, cansado o enfermo |
| `anim_02` | Caminando |
| `anim_03` | Caminando, cansado o enfermo |
| `anim_04` | Corriendo |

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

`chart.yaml` coloca su casilla en la tabla de evoluciones junto a otra especie:

```yaml
near: agum
```

`icon.png` es el icono de la tabla: 32x16 píxeles, el icono normal en la mitad izquierda y el iluminado en la derecha,
16x16 cada uno. Sin él, la casilla toma prestado el icono de la especie junto a la que está.

## 7. Comprímela en zip

El zip lleva la carpeta de la especie en su raíz (o directamente los ficheros de la carpeta). Solo ficheros `.yaml`,
`.glb`, `.png` y `.ogg`; como mucho 256 ficheros y 64 MB.

```sh
zip -r myname.cragmon.zip myname.cragmon
```

En Windows, clic derecho en la carpeta y *Enviar a › Carpeta comprimida (en zip)*. No comprimas una carpeta padre que
tenga la de la especie un nivel más abajo.

## 8. Instálala en el launcher

Abre la pestaña **Especies** del launcher y suelta el zip en el recuadro, o pulsa **Instalar desde .zip…**. El
launcher lo revisa en el momento: la carpeta con el nombre de su id, `format: 1`, un id y un nivel válidos, los cuatro
ficheros obligatorios y un `.glb` de verdad. Si algo falla, el mensaje dice qué parte (por ejemplo
`folder:not-the-id`); corrígelo e instala de nuevo, lo que reemplaza la copia anterior.

Una especie instalada queda encendida y va la última en el orden de carga. Usa el interruptor para apagarla y las
flechas para moverla: cuando dos especies declaran la misma arista de forma distinta, gana la que carga después.

## 9. Juega y lee el informe de carga

Pulsa **Jugar** y empieza o carga una partida: el juego carga las especies encendidas. Al volver a la pestaña
**Especies**, su **Informe de carga** dice qué se dejó fuera la última vez y por qué:

| Nota | Qué significa | Qué hacer |
|---|---|---|
| `disabled` | La carpeta no se pudo leer, o falta una especie que `requires` | Lee el motivo: un error de YAML, una clave que el formato no conoce, un fichero por encima de los límites |
| `pruned` | Un extremo de una arista no está instalado | Instala la otra especie o quita la arista |
| `conflict` | Otra especie declara la misma arista de otra forma | Mueve después en el orden la que debe ganar |
| `fallback` | La especie de un compañero guardado no está instalada | Instálala de nuevo; la partida la conservó |

"Todo se cargó" significa que el juego lo tomó todo.

## 10. Mírala en el juego

- **La forma rápida.** En una partida, pulsa Ctrl+Shift+F9 a la vez para abrir el menú de desarrollo y usa
  *Evolucionar*: tu especie está en la lista. Camina para ver las animaciones de reposo, caminar y correr.
- **La forma de verdad.** Cría la especie de su arista `from:` (el rookie base en el ejemplo) hasta que cumpla los
  requisitos de `evolution.yaml`, y deja que evolucione.

Si se queda quieta sin mover el cuerpo, falta una animación o no tiene `id` en sus `extras`; si el modelo se ve
enorme, diminuto o girado, compara su tamaño y orientación con el `model.glb` del ejemplo y exporta de nuevo. Cambia
la carpeta, comprímela e instálala otra vez: el siguiente arranque del juego toma la versión nueva.
