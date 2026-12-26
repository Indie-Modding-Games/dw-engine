# Contenido opcional

Todo lo que no es el juego base se puede quitar (plan D11): mods, especies instaladas, addons de UI y features
opcionales. Quitar o romper uno nunca detiene el juego ni rompe una partida, y el informe de carga dice qué quedó fuera
y qué hizo el juego en su lugar.

## Referencias y su plan B

El contenido nombra otro contenido por id. Cada tipo de referencia tiene un plan B escrito
(`packages/engine/modules/src/ReferenceFallback.cpp`), y cada nota del informe de carga lo nombra:

| Referencia | Cuando falta el destino | Tipo |
|---|---|---|
| `evolution_edge` | Se poda la arista | `pruned` |
| `model` | Lo dibuja un modelo suplente: su forma `drawn_as` o uno genérico | `fallback` |
| `map_spawn` | Se salta esa aparición; se anota al entrar al mapa (`dwx validate` da las de todo el pack) | `pruned` |
| `chart_cell` | La celda se oculta y el cuadro se vuelve a distribuir | `pruned` |
| `partner_species` | El compañero juega como la última forma instalada de su línea (o como el compañero de partida nueva si no hay ninguna) hasta que la especie vuelve | `fallback` |
| `ruleset_species` | Se deja fuera la fila del ruleset del mod que la nombra (en los rulesets del juego base es un error) | `pruned` |
| `species` | Solo se apaga esa especie | `disabled` |
| `mod` | Solo se apaga ese mod | `disabled` |
| `ui_addon` | Se usa la skin por defecto | `fallback` |
| `optional_feature` | Corre su objeto nulo y su menú se oculta | `disabled` |
| `save_data` | La partida lo guarda intacto y lo vuelve a escribir | `kept` |
| `species_sound` | Suena el sonido de la especie a la que se parece (`like`) o el genérico | `fallback` |

Dos contenidos que declaran la misma referencia de forma distinta son un `conflict`: gana el que carga después.

## El informe de carga

`--load-report <archivo>` hace que el juego escriba ahí el informe al arrancar y otra vez tras cada nota, así que el
archivo siempre tiene el último estado (`modules::LoadReport`). El launcher pasa `<datos>/load_report.yaml` junto con
`--species` y lo muestra en la pestaña Especies. Formato 2:

```yaml
format: 2
notes:
  - reference: mod
    kind: disabled
    what: "mods/broken_mod"
    why: "ruleset original: data/items.yaml: line 3: bad indent"
    fallback: "only that mod is turned off"
essentials:
  - what: "agum"
    why: "named by rules/original/new_game.yaml"
```

## Un mod que falla

Un mod cuyo manifiesto, dependencias o API no encajan se deja fuera al montar. Un mod que monta pero rompe el juego lo
encuentra la comprobación del montaje (`apps/game/src/core/content/ModProbe.cpp`): con cada conjunto de mods que el
montaje prueba se empieza una partida nueva en el ruleset elegido y en cada ruleset que un mod añade o cambia. Un mod
que la hace fallar se deja fuera como uno que no monta, y solo ese mod: los demás se prueban uno a uno. Sin mods no se
comprueba nada.

Un ruleset de mod que nombra una especie de la comunidad (`autor:nombre`) no instalada pierde solo esas filas
(`pruneAbsentSpecies`); una especie base que falta sigue siendo un error. Un mapa de mod cuyo hueco de NPC nombra una
especie que falta se salta esa aparición.

## Un addon de UI que falla

Un addon de UI que no carga devuelve la skin por defecto en el acto. Uno que carga pero cuyos scripts siguen fallando
mientras corre (tres fallos, `UiAddonFailuresBeforeFallback`) también, con el aviso `ui_notice.reason.failing` y una
nota `ui_addon`. La elección del jugador se queda guardada, así que el addon se vuelve a probar en el próximo arranque.

## Partidas

Una partida conserva lo que este juego no sabe leer, en ambos sentidos:

- Las secciones que ningún sistema registra (de un mod, de un juego más nuevo) se conservan y se escriben sin cambios.
- Un compañero cuya especie no está instalada juega con un suplente; la partida conserva la especie y su línea.
- Un huevo nunca se guarda: la caja de huevos ofrece los huevos instalados ahora, y el bebé que nació es la especie
  del compañero como cualquier otra. Un huevo cuyo bebé falta se deja fuera de la caja (`disabled`).
- Las pilas de la bolsa cuyos objetos no tiene ningún paquete esperan en la sección `items_set_aside`, que un juego
  más viejo deja intacta, y vuelven a la bolsa cuando el objeto vuelve a estar.

Una partida o sección de una versión de formato más nueva se rechaza, nunca se lee a medias.

## Imprescindibles

Lo que el juego base necesita se calcula, no se lista: cada id de especie que los paquetes propios del motor nombran en
`rules/`, `map/` y `story/` (`apps/game/src/core/content/EssentialContent.cpp`). Se escriben como `essentials` en el
informe de carga; el launcher no quita ni apaga una especie que esté ahí. Un ruleset base que nombra una especie que
falta es un error; en un mod es un aviso y la fila se deja fuera.

## El test de caos

`apps/game/tests/core/content/ChaosTests.cpp` quita o rompe al azar el contenido opcional (un mod con una especie y un
mapa, un mod de modo de juego, una especie instalada) con semillas fijas. Cada vez el juego monta, empieza una partida
nueva, carga una partida hecha con todo, juega un minuto y vuelve a guardar; al final, con todo de vuelta, la partida
está entera. Corre con contenido suplente en el CI (el paso `Chaos test`, ctest `game.chaos`) y con el disco extraído
cuando `DWE_CONTENT` está definido.
