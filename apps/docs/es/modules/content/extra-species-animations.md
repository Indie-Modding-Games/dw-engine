# Animaciones de las especies extra

Las especies que los conjuntos de reglas añaden como compañero ([evoluciones extra](../game/extra-evolutions.md) y el
[contenido oculto](../game/evolution.md#contenido-oculto)) nunca se criaron en el original, así que a sus modelos les
faltan la mayoría de los clips que toca un compañero. Esta página lista, para cada una, todos los clips que el juego
pide a un compañero y cómo los consigue ahora. Panjyamon, Gigadramon y MetalEtemon no están: el original ya los cría
(con un objeto) y sus modelos traen todos los clips de compañero salvo el renacer (28), como 30 formas de compañero del
original.

## Qué faltaba

- **Los 49 modelos de enemigo y de jefe** traen su espera, caminar, correr, enfurruñarse y sus clips de combate y de
  técnicas, y ninguno de cuidado, de gimnasio ni de gestos: comer (8), alegrarse al elogiarlo (11), asustarse al
  regañarlo (12), rechazar (13), contento y descontento (5, 7), dormir (9), el baño (10), hambre, enfermo, sueño y
  cansancio (14 a 18), los ejercicios del gimnasio (21 a 25, 27) y el renacer (28). El campo tocaba en su lugar la
  espera o el caminar, o se quedaba con el clip que mostraba; Myotismon y Machinedramon tenían sustitutos a mano (otro
  clip propio para cada uno).
- **Un remate puesto en una ranura vacía** de la fila de un enemigo (`moves` en `all_species`) no tiene clip de técnica:
  el luchador se quedaba quieto mientras salía el ataque.
- **Los 11 modelos de personaje** ya tenían sus clips de compañero hechos con una receta, pero a cuatro les faltaba el
  renacer (28), porque a su donante también le falta.

## Cómo se rellena cada hueco

En este orden, por clip:

1. **Su propio clip**, cuando el modelo lo tiene. Las recetas de enemigo conservan todos los suyos (`keep: all`).
2. **Reasignación** desde una forma de compañero del original (`digimon/<id>/animations.yaml` del paquete del juego,
   [clips de compañero](../engine/animation.md#clips-de-compañero)): aquella de la que la especie copia la crianza
   cuando el esqueleto es el mismo (`bones: same`) y, si no, la más parecida con un mapa de huesos (tronco, cabeza,
   brazos, piernas y cola al hueso del donante que hace lo mismo; los que quedan fuera, como una cola larga o una capa,
   siguen a su padre).
3. **Movimiento hecho** sobre su propia espera, con los tiempos de un donante (`mode: procedural`), para los dos sin
   ninguna forma de compañero parecida (Tankmon y Otamamon).
4. **Sustituto** del parche del conjunto de reglas (`clips`, id que falta → id que toca): el remate de una ranura vacía
   toca la primera técnica de la especie (46) y, donde al donante le falta el renacer (28) o lo tiene como pose
   quieta, toca la alegría (11). Un sustituto también reemplaza un clip propio de la especie que no se mueve (el
   renacer de Meteormon).

Ningún clip queda para el respaldo del campo (el más cercano de los cinco clips que tiene todo compañero), y ninguno
es un fotograma congelado: lo comprueba la prueba de contenido de abajo.

## Inventario

Lo hace `packages/tooling/extra_species_animations.py` a partir del contenido extraído del usuario (`--content` o
`DWE_CONTENT`): vuelve a lanzarlo tras cambiar una receta o un parche, y `--check` falla si la página está desfasada o
queda algún clip sin clip. *Faltan en su modelo* es lo que tenía la especie antes (su propio modelo, una pose quieta cuenta como falta); *Rellenados* dice
cómo se toca ahora cada uno de esos clips, y *Quedan* los que siguen sin clip. Los clips de técnica son del 46 en
adelante, uno por ranura de la fila de técnicas.

<!-- generated: packages/tooling/extra_species_animations.py -->

60 especies, 1557 clips que faltan en sus propios modelos; 0 sin clip.

### Clips que reproduce el compañero

| Id | Clip | Modelos propios sin él |
|---|---|---|
| 0 | reposo | 0 |
| 1 | reposo cansado | 11 |
| 2 | andar | 3 |
| 3 | andar cansado | 60 |
| 4 | correr | 10 |
| 5 | contento | 59 |
| 7 | descontento | 59 |
| 8 | comer | 60 |
| 9 | tumbarse a dormir | 60 |
| 10 | agacharse (caca) | 60 |
| 11 | alegría (elogio) | 59 |
| 12 | asustarse (regaño) | 59 |
| 13 | rechazar | 60 |
| 14 | herido | 60 |
| 15 | hambre | 60 |
| 16 | necesita el baño | 60 |
| 17 | sueño | 60 |
| 18 | cansado | 60 |
| 19 | enfurruñarse | 11 |
| 21 | gimnasio 1 | 60 |
| 22 | gimnasio 2 | 60 |
| 23 | gimnasio 3 | 60 |
| 24 | gimnasio 4 | 60 |
| 25 | gimnasio 5 (regaño fuerte) | 60 |
| 27 | trabajo de gimnasio | 60 |
| 28 | renacer | 57 |
| 33 | en guardia | 11 |
| 34 | en guardia débil | 11 |
| 35 | andar débil | 11 |
| 36 | andar en combate | 11 |
| 37 | bloqueo | 11 |
| 40 | recibe un golpe | 11 |
| 41 | golpe por detrás | 11 |
| 42 | pose de victoria | 11 |
| 43 | cae | 11 |
| 44 | se levanta | 11 |

### Por especie

| Especie | Etapa | Donante | Cómo | Faltan en su modelo | Rellenados | Quedan |
|---|---|---|---|---|---|---|
| `vand` Myotismon | Perfecto | `devi` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `yanm` Yanmamon | Novato | `kabu` | mapa de huesos | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 | 0 |
| `gotu` Gotsumon | Novato | `gabu` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 49→46 | 0 |
| `flar` Flarerizamon | Novato | `agum` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `waru` WaruMonzaemon | Perfecto | `monz` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 50→46 | 0 |
| `ykag` SnowAgumon | Novato | `gabu` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `hyog` Hyogamon | Campeón | `ogre` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `pcsc` PlatinumSukamon | Campeón | `scum` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `doku` Dokunemon | Novato | `kune` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `sima` ShimaUnimon | Campeón | `unim` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `tank` Tankmon | Campeón | `andr` | movimiento hecho | 22 | movimiento hecho: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 50→46 | 0 |
| `redv` RedVegiemon | Campeón | `vegi` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `jmoj` J-Mojyamon | Campeón | `moja` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `nise` NiseDrimogemon | Campeón | `dori` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `gobr` Goburimon | Novato | `gabu` | mapa de huesos | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `tuti` MudFrigimon | Campeón | `yuki` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 51→46 | 0 |
| `psyc` Psychemon | Novato | `gabu` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `modo` ModokiBetamon | Novato | `beta` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 51→46 | 0 |
| `toya` ToyAgumon | Novato | `agum` | mismo esqueleto | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `pidd` Piddomon | Campeón | `ange` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `arur` Aruraumon | Novato | `palm` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 51→46 | 0 |
| `gere` Geremon | Campeón | `nume` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `varm` Vermilimon | Campeón | `mono` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 54→46 | 0 |
| `fuga` Fugamon | Campeón | `ogre` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `tkka` Tekkamon | Perfecto | `giro` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 50→46 | 0 |
| `mris` MoriShellmon | Campeón | `shel` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `gard` Guardromon | Campeón | `andr` | mapa de huesos | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `mcho` Muchomon | Novato | `penm` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 50→46 | 0 |
| `icem` Icemon | Novato | `gabu` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 49→46 | 0 |
| `akat` Akatorimon | Campeón | `coca` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `tuka` Tsukaimon | Novato | `pata` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `sham` Sharmamon | Novato | `gabu` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `clea` ClearAgumon | Novato | `agum` | mismo esqueleto | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `zass` Weedmon | Campeón | `vegi` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `icdv` IceDevimon | Campeón | `devi` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 51→46 | 0 |
| `dkrz` Darkrizamon | Novato | `agum` | mapa de huesos | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `sndy` SandYanmamon | Novato | `kabu` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 49→46 | 0 |
| `sngb` SnowGoburimon | Novato | `gabu` | mapa de huesos | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28 | 0 |
| `blmr` BlueMeramon | Campeón | `mera` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 54→46 | 0 |
| `grur` Gururumon | Campeón | `garu` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `sabd` Saberdramon | Campeón | `bird` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 52→46 | 0 |
| `soul` Soulmon | Campeón | `bake` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `gole` Rockmon | Campeón | `yuki` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 52→46 | 0 |
| `otam` Otamamon | Novato | `beta` | movimiento hecho | 21 | movimiento hecho: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 48→46 | 0 |
| `geco` Gekomon | Campeón | `agum` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 28; sustituto: 50→46 | 0 |
| `tent` Tentomon | Novato | `kabu` | mapa de huesos | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 51→46 | 0 |
| `wrse` WaruSeadramon | Perfecto | `mgsd` | mismo esqueleto | 22 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 50→46 | 0 |
| `inse` Meteormon | Novato | `agum` | mismo esqueleto | 21 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27; sustituto: 28→11 | 0 |
| `muge` Machinedramon | Perfecto | `tyra` | mapa de huesos | 20 | retarget: 3 5 7 8 9 10 11 12 13 14 15 16 17 18 21 22 23 24 25 27 | 0 |
| `anlg` Analogman | — | `andr` | mapa de huesos | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 60 | 0 |
| `jiji` Jijimon | — | `mtma` | mapa de huesos | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 | 0 |
| `tens` Market Manager | — | `mame` | mapa de huesos | 48 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59 | 0 |
| `tono` ShogunGekomon | — | `etem` | movimiento hecho | 46 | movimiento hecho: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 58 59; sustituto: 28→11 | 0 |
| `scud` King of Sukamon | Campeón | `scum` | mismo esqueleto | 44 | retarget: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 | 0 |
| `jure` Cherrymon | — | `vegi` | movimiento hecho | 44 | movimiento hecho: 1 2 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 | 0 |
| `hagu` Hagurumon | — | `elec` | movimiento hecho | 42 | movimiento hecho: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53; sustituto: 28→11 | 0 |
| `brik` Tinmon | — | `ogre` | movimiento hecho | 46 | movimiento hecho: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57; sustituto: 28→11 | 0 |
| `tirs` Master Tyrannomon | — | `tyra` | mismo esqueleto | 44 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 | 0 |
| `brak` Brachiomon | — | `mono` | mapa de huesos | 46 | retarget: 1 3 4 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 28 33 34 35 36 37 40 41 42 43 44 46 47 48 49 50 51 52 53 54 55 56 57 | 0 |
| `puti` DemiMeramon | Bebé | `tuno` | mismo esqueleto | 34 | retarget: 1 3 5 7 8 9 10 11 12 13 14 15 16 17 18 19 21 22 23 24 25 27 33 34 35 36 37 40 41 42 43 44 46; sustituto: 28→11 | 0 |

<!-- end generated -->

## Pruebas

- `apps/game/tests/partner_species_clips_tests.cpp` (con `DWE_CONTENT`): cada especie que `todas`, `todas_oculto` y
  `todas_oculto_mega` dejan entrar como compañero recibe, por los pasos del campo (receta, sustitutos, respaldo), un
  clip para cada clip del conjunto y cada técnica de su fila que se mueve y no es su espera, el respaldo no rellena nada,
  y sus clips propios siguen como los trae el disco. Las formas de compañero del original no tienen receta ni sustituto,
  y conservan sus clips.
- `packages/engine/animation/tests/clip_synthesis_tests.cpp`: `keep: all` solo hace los clips que le faltan al modelo,
  ninguna técnica del donante y ningún mapa de efectos; con `DWE_CONTENT`, cada receta hace todos los clips que tiene su
  donante.

## Límites

- Una reasignación mueve a la especie como a su donante: una libélula aletea como Kabuterimon, un duende se alegra como
  Gabumon. Los huesos sin equivalente (la capa de Myotismon, los cañones de Machinedramon, la cola de un lagarto) se
  quedan en reposo bajo su padre.
- Las dos especies de movimiento hecho mueven el cuerpo, la cabeza y los brazos con formas sencillas, como los modelos
  de personaje procedurales.
