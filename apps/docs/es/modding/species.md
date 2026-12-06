# Especies

Una especie es una carpeta: sus datos, su modelo, sus textos y sus aristas de evolución viajan juntos, y el launcher
la instala desde un zip. Las especies del juego base usan las mismas carpetas (fase A5, abajo). El
ejemplo es `packages/content/examples/species/sample.pebblemon`, un campeón inventado al que el rookie base puede
evolucionar.
Para hacer la tuya de cero a jugarla, sigue [una especie nueva, paso a paso](new-species.md).

Una especie trae solo su propio trabajo. Nunca lleva datos, imágenes ni textos del original
([política de assets](../legal/assets.md)); puede nombrar una especie base por su id (`agum`) para evolucionar desde
ella.

## La carpeta

```text
sample.pebblemon/          # el nombre de la carpeta es el id de la especie
  species.yaml             # obligatorio: el id, el nivel y las stats
  model.glb                # obligatorio: el modelo (glTF binario)
  contract.yaml            # obligatorio: el esqueleto y las animaciones del modelo
  text/en.yaml             # obligatorio: el nombre en inglés
  text/<idioma>.yaml       # opcional: de, es, fr, ja, ko, pt, ru, zh
  evolution.yaml           # opcional: las aristas desde y hacia otras especies
  chart.yaml               # opcional: dónde va en la tabla de evolución
  icon.png                 # opcional: el icono de la tabla, 32x16 (normal y encendido, 16x16 cada uno)
```

Solo se leen archivos `.yaml`, `.glb`, `.png` y `.ogg`; una carpeta tiene como mucho 256 archivos y 64 MB.

- **Ids.** `autor.nombre`, cada parte en minúsculas, dígitos y `_`. En el juego la especie es `autor:nombre`, el
  mismo id de contenido que un paquete da a lo que añade ([paquetes e ids](packs.md)).
- **`species.yaml`.** `format: 1`, `id`, `level` (1 a 5, rookie es 3) y opcionalmente `type`, `size`, `stats`,
  `care`, `moves` (como mucho 16) y `requires` (otras especies que necesita).
- **`text/<idioma>.yaml`.** `name` y `description`. Un idioma sin archivo muestra el texto en inglés.
- **`evolution.yaml`.** Listas `from:` y `to:` de `{species, requires, priority}`. `requires` admite `stats`,
  `care_mistakes: {max}`, `weight`, `discipline`, `happiness`, `battles: {min | max}` y `techniques`. Cuando dos
  especies declaran la misma arista de forma distinta, gana la que carga después y el informe de carga lo dice.
- **`chart.yaml`.** `near: <especie>`: la celda va al hueco libre de la caja de su nivel más cercano a esa especie.

## Las especies base

`dwx extract` escribe cada especie del disco del jugador como su propia carpeta, `digimon/<id>/` en el paquete base,
con un id sin autor (`agum`); nada del disco está en el repositorio. Ya no hay ninguna tabla con una fila por especie.

```text
digimon/agum/
  species.yaml      # el formato de carpeta más `original` (número, nombre, archivo y huesos del disco) y `battle`
  evolution.yaml    # `requirement` (la fila del disco) y `paths` (sus casillas de origen y destino)
  chart.yaml        # `cell`: su lugar en el gráfico original
  skeleton.yaml     # `bones`
  text/en.yaml      # `name`
  model.glb, contract.yaml, texture.png, texture_meta.yaml
```

Otros paquetes añaden archivos a la carpeta de una especie base: una traducción su `text/<lang>.yaml`, el paquete del
juego su `animations.yaml` (cómo se hacen sus clips de compañero) y `flame.yaml` (la franja de llama de las especies
de fuego).

Al abrir los paquetes del motor, las carpetas se juntan en memoria en las tablas que leen los sistemas
(`data/digimon`, `data/raise`, `data/evolution`, `data/evolution_chart` y los nombres, `species.digimon_names.<id>`),
como un paquete generado `species`. El juego guarda ese catálogo cocinado en `<data>/cache/species/<hash>/`, con el
hash de todos los archivos de especie como clave, y lo lee de ahí mientras nada cambie. El mismo hash va en el saludo
del cooperativo: un anfitrión rechaza a un invitado con otro catálogo.

Los números del disco solo quedan donde los datos del original aún los usan (personajes de mapa, variables de
historia, scripts de historia antiguos). `species::OriginalIndex` es el único mapa entre un número y un id. Los
scripts de historia nombran especies por id: `story.load_species_model("agum")`; un número aún carga, a través de ese
índice.

## Instalar

La pestaña **Especies** del launcher instala un zip (con la carpeta en su raíz, o la carpeta misma), activa y
desactiva especies, las ordena y las quita. Las guarda en `<data>/species/<id>/` con un `load_order.yaml`, y arranca
el juego con `--species <data>/species`. El juego también se puede arrancar a mano con `--species <carpeta>`.

## Cuando falta algo

Cada especie es opcional y se puede quitar sin romper una partida (plan D11). Al arrancar, el juego escribe el informe
de carga (`--load-report`, el `<datos>/load_report.yaml` del launcher), que la pestaña del launcher muestra; cada tipo de
referencia y su plan B está en [Contenido opcional](../architecture/optional-content.md):

| Falta | Qué hace el juego | Tipo de nota |
|---|---|---|
| Una carpeta que no se lee, o una especie que `requires` | La especie se deja fuera | `disabled` |
| Un extremo de una arista | La arista se deja fuera | `pruned` |
| La misma arista declarada dos veces, distinta | Gana la posterior | `conflict` |
| La especie del compañero guardado | El compañero juega como la última forma instalada de su línea, y la partida guarda la especie para cuando vuelva | `fallback` |
| El icono | La celda toma prestado el icono de la especie junto a la que está | — |

Una forma criada de una especie quitada se queda en la partida tal cual y vuelve a contar cuando la especie vuelve.
