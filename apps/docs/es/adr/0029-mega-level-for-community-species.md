# 0029. Un sexto nivel, Mega, solo para especies de la comunidad

- **Estado:** Propuesta
- **Fecha:** 2026-12-06

## Contexto

El original tiene cinco niveles, de bebé a ultra, y también los tenía el formato de carpeta de especie (`level` de 1
a 5). Los modders quieren una línea que llegue un paso más allá, rookie → champion → ultimate → mega. El motor ya tenía
un paso Mega, una opción del contenido oculto (`mega_step`), pero sus Megas son especies de nivel 5 con una marca,
decididas por ruleset, así que un paquete de especies no podía crear uno. Varios sistemas guardan valores por nivel
(ganancias del entrenamiento, probabilidades de victoria del torneo, filas prestadas, las cajas del árbol), y todos
deben seguir funcionando y guardar sus valores para el juego base.

## Decisión

`level: 6` es Mega, permitido solo para especies instaladas: el cargador de especies y el launcher lo aceptan, y una
especie del disco se queda en 5. A un Mega solo se llega por aristas: un ultra cuyos caminos llevan a un Mega vuelve a
revisar desde las horas `mega` de `evolution.yaml` (120) y elige como un campeón; al llegar se reinicia el contador, da
72 horas de vida y sube el nivel de jugador, los mismos números que el paso Mega, cuya sección sigue ganando cuando
está activo. Un Mega es el último paso. Donde una tabla tiene un valor por nivel y el original termina en 5, un Mega
toma el del ultra. El árbol pone los Megas en la caja Mega que el paso Mega ya dibujaba. El comportamiento está en
[species.md](../modding/species.md#niveles) y en [evolución](../modules/game/evolution.md#nivel-mega-especies-de-la-comunidad).

## Consecuencias

- Un paquete de especies crea un Mega con un número y una arista; no hace falta ningún ruleset.
- El juego base no cambia: ningún ultra base tiene un destino Mega, así que ninguno vuelve a revisar, y ninguna tabla
  pierde ni cambia un valor.
- Las partidas solo guardan ids de especie, así que el formato no cambia; el hash del catálogo del cooperativo ya
  cubre todo archivo de especie.
- Los enums de nivel ganan `Mega`, así que cada switch sobre ellos tiene que decir qué hace un Mega.
- Un Mega reutiliza los valores del ultra; un ruleset que quiera otros para los Megas necesitará claves nuevas.

## Alternativas descartadas

- **Megas de nivel 5 con una marca en species.yaml (como hace el paso Mega):** el árbol, el launcher y los menús no
  podrían saber el nivel de un Mega, y cada regla necesitaría la marca además del nivel.
- **Un ruleset por Mega:** una especie necesitaría un ruleset para estar completa, y dos paquetes no podrían añadir
  uno cada uno.
- **Activar el paso Mega para todo ultra:** cada ultra base empezaría a revisar a las 120 horas, un cambio en la
  previsión y los contadores del juego base.
