# Clima

El clima del campo es una mejora del motor y solo un aspecto: nunca cambia una regla. Un paquete le puede añadir dos
cosas como datos: climas propios y los refugios donde se para la lluvia y la nieve. Ambos siguen las capas de
paquetes de siempre ([paquetes e ids](packs.md)): el archivo de un paquete más alto sustituye al de uno más bajo. El
clima base está descrito en [clima](../modules/game/weather.md).

## Climas propios

`field/weather_kinds.yaml` (esquema `field_weather_kinds.schema.json`) lista climas hechos de datos: un aspecto hecho
con los campos de los climas base, un velo plano opcional, partículas que caen y un sonido en bucle.

```yaml
kinds:
  - id: digital_storm
    dresses: storm              # se ve en lugar de la tormenta...
    maps: [gcan*]               # ...en estos mapas (ids, o prefijos acabados en *)
    look: { cloud_cover: 0.9, storm: 1, wind: 0.4 }
    veil: { colour: [0.1, 0.9, 0.5], alpha: 0.12, blend: additive }
    particles: { shape: streak, colour: [0.4, 1, 0.7], alpha: 0.8, per_screen: 60, size: 2, fall: 140, drift: 20 }
    sound: sound/weather/digital_storm
  - id: ash
    look: { cloud_cover: 0.6, fog: 0.3 }
    particles: { shape: dot, colour: [0.55, 0.55, 0.55], per_screen: 50, size: 1.5, fall: 12, drift: 6, sway: 5 }
```

- `id`: minúsculas, dígitos y `_`, que no sea el nombre de un clima base.
- `look`: los campos del aspecto base a toda fuerza, de 0 a 1 (`cloud_cover`, `rain`, `snow`, `sunshine`, `fog`,
  `storm`, `wind`); un campo que falta vale 0. Dibujan los efectos del clima base (nubes, lluvia, nieve, niebla, rayos,
  viento), iluminan los modelos y el suelo como los base y aparecen y se van con el clima que visten.
- `veil`: un color plano sobre el mapa, mezclado por `alpha` (por defecto) o `additive`.
- `particles`: `shape` es `dot`, `streak`, `leaf` o `petal`; `per_screen` cuántas por ancho de pantalla del original a
  toda fuerza, `size` en píxeles del original, `fall` y `drift` en píxeles por segundo hacia abajo y a la derecha,
  `sway` el vaivén de lado a lado. De noche se ven más tenues y se paran bajo los refugios.
- `sound`: un sonido de los paquetes que suena en bucle mientras se ve el clima, más alto cuanto más fuerte.
- `dresses` y `maps`, juntos: dónde el clima propio ocupa el lugar del clima base. Las tiradas, el pronóstico y la
  partida guardada siguen con el clima base: un paquete puede cambiar cómo se ve una tormenta en un sitio, nunca cuándo
  llega. Sin ellos el clima solo se ve donde se fuerza: `--weather ash` lo fuerza en todos los mapas con clima (sobre
  un cielo nublado cuando no viste ninguno), para probarlo.

## Refugios

`field/weather_shelters.yaml` (esquema `field_weather_shelters.schema.json`) lista rectángulos del fondo de un mapa, en
píxeles del fondo desde su esquina superior izquierda, donde se paran la lluvia, la nieve y las partículas propias: el
suelo bajo un techo o un alero. Las salpicaduras nunca caen sobre las capas de profundidad del fondo (paredes, techos,
árboles delante), con o sin refugio. El paquete del juego los tiene para la plaza y las calles de la ciudad.

```yaml
shelters:
  - maps: [twna*]
    rects:
      - { x: 20, y: 300, width: 116, height: 116 }
```
