# Simulaciones con `dwe-sim`

`dwe-sim` juega escenarios de los sistemas del juego muchas veces, sin ventana ni gráficos, y da un informe con
la distribución de lo que mide cada uno: para comparar el balance de dos rulesets, o el efecto de cambiar un valor,
sin jugar a mano. El código está en [`apps/sim`](../modules/apps/sim.md).

## Uso

```sh
dwe-sim --list
dwe-sim --scenario clock --runs 10
dwe-sim --content <contenido> --ruleset original --scenario clock --runs 1000 --seed 7 --threads 8 \
        --days 30 --speed 3600 --set clock.frames_per_minute=10 --out informes/
dwe-sim --scenario ruleset-diff --param against=original --set care.hunger.window_minutes=45
```

| Opción | Qué hace | Por defecto |
|---|---|---|
| `--scenario <nombre>` | El escenario que se juega (`--list` los enumera) | Obligatoria |
| `--content <carpeta>`, `--mods <carpeta>` | Los paquetes, montados igual que en el juego (`packages/content`) | `content` |
| `--species <carpeta>` | Las carpetas de especies instaladas, como el `--species` del juego ([especies](../modding/species.md)) | Ninguna |
| `--dev-assets` | Monta también los assets de desarrollo del `dev-assets.yaml` de la carpeta actual o de la de datos del usuario, la misma que la del juego, con la imagen del disco a través de `dwx` ([assets de desarrollo](../architecture/development-assets.md)) | Apagado |
| `--ruleset <id>` | El ruleset con el que se juega | `original` |
| `--runs <n>` | Cuántas partidas | 100 |
| `--seed <n>` | La semilla base: cada partida usa la suya, derivada de esta y de su número | 1 |
| `--threads <n>` | Hilos; el resultado es el mismo con cualquier número | Uno por hilo del procesador |
| `--days <n>` | Días de juego que juega cada partida | 1 |
| `--speed <x>` | El avance rápido del reloj (`GameClock::setSpeed`) | 3600: 60 horas de juego por segundo real (1 es un minuto de juego por segundo, 60 una hora) |
| `--set <sección>.<ruta>=<valor>` | Cambia un valor del ruleset sin tocar sus ficheros; se repite. Pasa las mismas comprobaciones que el panel de ajuste | |
| `--param <clave>=<valor>` | Un parámetro del escenario; se repite | |
| `--out <carpeta>` | Escribe `<escenario>.md`, `<escenario>-runs.csv` y `<escenario>-summary.csv` | Solo Markdown por la salida estándar |

El informe dice el ruleset, las partidas, la semilla, los días, la velocidad y los `--set`; da para cada métrica la
media, la desviación, el mínimo, los percentiles 5, 25, 50, 75 y 95 y el máximo, y un histograma. No incluye el número de
hilos: el informe de una semilla es el mismo en cualquier máquina, así que dos informes se comparan con un `diff`.

## Escenarios

| Escenario | Qué mide |
|---|---|
| `battle` | Juega un combate por partida entre `--param partner=<especie>` y `--param enemies=<especie>[,<especie>...]` (de uno a tres) de la tabla de Digimon, sin órdenes del tamer, y mide `victory`, `defeat`, `fled` y `unfinished` (la media es la proporción), `seconds` y `partner_hp_percent`. Los stats son inventados: `stats` (ataque, defensa, velocidad e inteligencia; por defecto 100 por nivel), `hp` (por defecto el triple), `mp` (por defecto 9999: en el original un luchador sin MP espera para siempre), `discipline` (50) y `frame_limit` (diez minutos de combate) |
| `clock` | Juega el reloj `--days` días a `--speed` en fotogramas de duración desigual, como un bucle de juego, y comprueba que cruza los mismos minutos, horas y días que avanzar esos fotogramas de golpe (`mismatch` es 0). Es lo que necesitan las reglas que van cada hora o cada día: el avance rápido da lo mismo que jugar |
| `raisings` | Cría un partner desde `--param from=<forma>` (por defecto el primer bebé del renacer) durante `--days` días con cuidados al azar en cada nivel (`--param max_stat=<n>`, 300 por defecto, es lo más que un nivel suma a cada stat; HP y MP, por 10), a través de las reglas de [evolución](../modules/game/evolution.md): `final_level`, `evolutions` y una métrica por forma a la que puede llegar, 1 en la que acaba. No es un modelo de cómo cría un jugador ni prueba las especiales de dormir o regañar: muestra a qué formas llegan las reglas y las tablas con cuidados parejos, y cómo lo mueve un valor ajustado. Necesita las tablas extraídas (`--content`) |
| `ruleset-diff` | Lista cada valor en que el ruleset (con sus `--set`) difiere de `--param against=<id>` (por defecto `original`) |
| `care` | Cría un partner `--days` días con un cuidador de guion y da la vida del primer partner (`lifespan_days`), las muertes, los errores de cuidado, las enfermedades, el peso y los stats del final (`final_*`) |

### `care`

Cría un partner con las reglas de `packages/game/partner` y el reloj del ruleset. Cada minuto de juego, a cualquier `--speed`, el
cuidador mira al partner y hace una sola cosa: le da de comer si tiene hambre (la carne del original: energía 12 y peso
+1, si no la rechaza), lo lleva al baño si lo necesita, lo acuesta si tiene sueño o, a su hora del día, lo entrena. Si
muere, renace con el nivel del tamer que llevan los eventos. Este escenario no hace evolucionar al partner: sigue en su especie toda
su vida, así que la vida de un novato es la suya entera (15 días); la evolución la mide `raisings`. Los stats del
principio son de sustitución (HP y MP 100, el resto 10).

| `--param` | Qué cambia | Por defecto |
|---|---|---|
| `species` | La especie del principio (id de las tablas `digimon` y `raise`) | `agum` |
| `feed`, `toilet`, `sleep` | Si el cuidador da de comer, lleva al baño y acuesta (`true` o `false`) | `true` |
| `train_sessions` | Sesiones seguidas cada día; 0 no entrena | 2 |
| `train_hour` | La hora del día a la que entrena | 10 |
| `train_place`, `train_course` | El lugar y el curso (`training.yaml: places`) | `trn`, `hp` |
| `tamer_level` | El nivel del tamer al empezar | 1 |

Un parámetro que no conoce o un valor que no puede usar detiene la simulación con el motivo.

Ejemplo con el disco del usuario extraído, `dwe-sim --content <contenido> --scenario care --runs 100 --days 30
--seed 7 --param sleep=false --param toilet=false` (resumido): sin acostarlo ni llevarlo al baño, cada partner muere a
los 2 días de enfermedades sin tratar y errores, y se suceden 10 muertes en 30 días.

| metric | runs | mean | deviation | min | p5 | p25 | p50 | p75 | p95 | max |
|---|---|---|---|---|---|---|---|---|---|---|
| lifespan_days | 100 | 2 | 0 | 2 | 2 | 2 | 2 | 2 | 2 | 2 |
| deaths | 100 | 10 | 0 | 10 | 10 | 10 | 10 | 10 | 10 | 10 |
| care_mistakes | 100 | 255 | 0 | 255 | 255 | 255 | 255 | 255 | 255 | 255 |
| sicknesses | 100 | 11 | 0 | 11 | 11 | 11 | 11 | 11 | 11 | 11 |
| weight | 100 | 29.27 | 1.58022 | 26 | 27 | 28 | 29 | 30 | 32 | 33 |
| final_hp | 100 | 425.28 | 29.6183 | 388 | 388 | 410 | 420 | 472 | 472 | 472 |
| final_offense | 100 | 19.12 | 3.92245 | 12 | 12 | 18 | 20 | 24 | 24 | 24 |

Con el cuidador completo (`--days 14`, sin `--param`), las 100 crianzas acaban igual: 0 errores, 0 enfermedades, 0
muertes, peso 15 y HP 2340 (100 + 28 sesiones de 80). La vida no varía porque sin evolución no hay nada que la cambie.

## Añadir un escenario

Un escenario es **un fichero** en `apps/sim/scenarios/` con una función que devuelve su `ScenarioInfo`: se declara en
`SimScenario.hpp` y se añade a la lista de `scenarios/BuiltInScenarios.cpp`. CMake recoge todos los ficheros, y
`dwe-sim` puede usar todos los módulos de `packages/game/`.

```cpp
// apps/sim/scenarios/evolution_scenario.cpp
#include <dwe/game/evolution/...>
#include <RulesetRandom.hpp>
#include <SimScenario.hpp>

namespace dwe::sim {
namespace {

class RaisingScenario final : public Scenario {
public:
    // Una vez: lee la sección del ruleset, las tablas y los parámetros.
    core::Result<void> setup(const ScenarioContext& context) override { /* context.rules, context.files, ... */ }

    // Cada partida, en cualquier hilo: solo lee lo que preparó setup. Toda la aleatoriedad sale de la semilla.
    [[nodiscard]] core::Result<Metrics> run(std::uint64_t seed) const override {
        ruleset::Random random{seed};
        // ... mil días de crianza con el reloj a context.speed ...
        return Metrics{{.name = "species_a", .value = 1.0}, {.name = "species_b", .value = 0.0}};
    }

    // Opcional: tablas para el informe.
    [[nodiscard]] std::vector<ReportTable> tables() const override { return {}; }
};

} // namespace

ScenarioInfo raisingsScenario() {
  return {
      .name = "raisings",
      .description = "Raises a partner from its egg and counts what it becomes.",
      .create = [] { return std::make_unique<RaisingScenario>(); },
  };
}

} // namespace dwe::sim
```

Reglas:

- **Lo mismo para una semilla.** `run(seed)` solo depende de la semilla y de lo que preparó `setup`: nada de estado
  compartido que cambie, ni de relojes reales. Así el informe es el mismo con cualquier número de hilos.
- **Las mismas métricas en el mismo orden** en cada partida. Para un histograma de resultados (en qué Digimon acaba
  una crianza, quién gana un combate), una métrica por resultado con 0 o 1: la media es la proporción.
- **El tiempo con `GameClock`** a `context.speed`, y `context.days` días, para que el avance rápido sea lo que se
  prueba y no un atajo.
- **Las reglas del ruleset.** El escenario lee las secciones de `context.rules` con las funciones de su sistema, así
  que `--set` y `--ruleset` le llegan solos.
- Un test en `apps/sim/tests/` que juegue el escenario con pocas partidas con el contenido de sustitución de los tests.
