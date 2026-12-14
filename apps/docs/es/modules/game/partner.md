# partner

El cuidado del partner (`dwe::game::partner`, capa `game`): hambre, sueño, baño, enfermedad y heridas, felicidad y
disciplina, cansancio, vida, edad, muerte y renacer, y el entrenamiento. Lo que hacía el original está en la
[ficha de cuidado](../../reference/care.md); este módulo lo implementa con el ruleset `original` y dice abajo,
regla a regla, dónde coincide y dónde no.

No dibuja, no guarda partidas, no lanza guiones ni conoce el inventario: la sesión le da el reloj, las órdenes como
structs de efecto y lo que necesita del resto del juego (`CareContext`, `SleepContext`), y lee el estado y los
eventos. Depende solo de `core`, `assets` y `ruleset`.

## Uso

```cpp
auto ruleset = dwe::ruleset::loadRuleset(vfs, "original", dwe::game::partner::partnerSectionChecks());
auto rules = dwe::game::partner::loadPartnerRules(*ruleset);
auto species = dwe::game::partner::loadSpeciesTable(vfs, *ruleset);   // tablas digimon y raise
dwe::game::partner::Partner partner{*rules, *species, seed};
partner.lineage().start("agu", stats, clock);

// Cada tick: el reloj avanza y el partner pasa por cada fotograma cruzado.
const auto advance = clock.advanceFrames(frames);
partner.tick(clock, advance, {.tamerIdle = idle, .scriptIdle = noScript, .area = area});
for (const auto& event : partner.takeEvents()) { /* UI, guardado, guiones */ }

// Órdenes del tamer.
if (!partner.hunger().refuses({.item = id, .check = RefusalCheck::FavoriteOnly})) {
    partner.hunger().eat(foodEffectOf(id), clock);
}
partner.mood().scold();
partner.mood().praise();
if (partner.rest().canSleep()) {
    partner.rest().sleep(clock, {.hasPillow = pillow, .area = area});   // mueve el reloj a la hora de despertar
}
partner.toilet().useToilet();
partner.health().cure({.injuryPercent = 100, .sicknessPercent = 20});    // venda
partner.activities().skipHours(hours, clock);                                 // descansar; la sesión mueve el reloj después
partner.activities().applyBattle(consecuencias, clock);  // la batalla ya lo calculó (BattleAdapter) con los números de `battle`
auto gains = partner.activities().train({.place = "trn", .course = "hp"}, clock);           // +1 hora
partner.growth().addStatGains(evolutionGains);                                           // cada ganancia, 999 como mucho
```

- **Partes.** `Partner` guarda el estado (`PartnerCore`: reglas, especie, números aleatorios, estado, eventos), corre
  `tick` y da una parte por asunto, cada una una vista ligera sobre ese estado: `hunger()` (`PartnerHunger`), `toilet()`
  (`PartnerToilet`), `rest()` (`PartnerRest`), `mood()` (`PartnerMood`), `health()` (`PartnerHealth`: enfermedad,
  vidas, vida restante), `activities()` (`PartnerActivities`: combates, entrenamiento, horas saltadas), `growth()`
  (`PartnerGrowth`: lo que escriben otros sistemas) y `lineage()` (`PartnerLineage`: partida nueva, carga, evolución,
  renacer). `PartnerSchedule` y `PartnerDays` son pasos propios de las partes.
- **Tiempo.** `tick` recorre los fotogramas que cruzó el reloj y aplica cada regla en el fotograma del día en que la
  aplica el original (`frameOfDay % N == 0`), así que avanzar un día de golpe es lo mismo que jugarlo (hay un test).
  Dormir, combatir y entrenar mueven el reloj con sus propias cuentas, como el original, y no recorren los
  fotogramas que saltan.
- **Órdenes.** Comer (`FoodEffect`), curar (`CureEffect`), regañar, elogiar, dormir, baño y orinal portátil, comer
  caca (`eatPoop`, para las especies que lo hacen), dejar la caca de la escena del campo (`leaveWildPile`, con sus
  efectos, y `finishWildPoop`, el nivel del tamer), descansar (`skipHours`), combate (`BattleConsequences`, con los
  números de la sección `battle`) y entrenamiento (`TrainingRequest`). El inventario es dueño de la tabla de objetos; la sesión traduce un objeto a su
  efecto. Las ganancias de stats que vienen de fuera (evolución, combate) van por `addStatGains`, que aplica el tope de
  cada ganancia (`care.limits.stat_gain_max`) y el de cada stat; `setStats` pone los stats tal cual, sin tope (el HP
  y el MP tras un combate). La vida que dan o quitan los objetos va por `addLifetime`.
- **Eventos** (`EventKind`, `takeEvents`; `pendingEvents` los mira sin sacarlos): necesidades que empiezan, ventana de hambre cerrada, error de cuidado (con su causa),
  caca en el suelo (con su tamaño, para `PoopPiles`), rechazo, `Slept` (al despertar) y `NewDay` (cada medianoche
  cruzada jugando, durmiendo, combatiendo o entrenando), entrenado, vida perdida, muerte, renacer, evolución (`Evolved`, al cambiar de especie con `changeSpecies`), cambio del nivel
  del tamer (ya tirado; la sesión lo limita a 0..10), barra de virus llena y regañina en el peor momento.
- **Tope de las ganancias.** Toda ganancia de un stat se queda en 999 como mucho (desviación aprobada,
  2026-10-20): el entrenamiento, las comidas y chips (`FoodEffect::permanentGain`), la herencia al renacer y
  `addStatGains` pasan por la misma función. HP y MP siguen llegando hasta 9999 sumando ganancias. Se aceptan sus dos
  efectos (decidido por el responsable de diseño, 2026-10-20): un objeto de +1000 da +999, y la media con los stats de
  referencia de una evolución sube 999 como mucho. La vuelta de la forma virus no pasa por aquí: `setStats` y después
  el tope de cada stat (ver abajo).
- **Muerte y renacer.** El partner emite `Died` (valor 1 si fue natural); la sesión juega la muerte y llama a
  `rebirth(clock, nivelDelTamer)`.
- **Linaje.** `PartnerState::lineage` guarda todas las formas que alcanzó cada vida, en orden, una entrada por vida; un
  renacer abre una entrada nueva y conserva las anteriores. Se registra siempre y se guarda en `lineage` (una partida de
  antes carga sin ninguno). `lineage().hasEverBeen(species)` dice si alguna vida fue esa especie, y `formsInForce()` da
  las formas de la vida actual que siguen vigentes: volver a una forma anterior deja fuera las alcanzadas después.
- **Evolución.** El partner lleva los contadores (`EvolutionCounters`) y avisa de la barra de virus; el módulo de
  evolución decide y la sesión aplica el resultado con `changeSpecies`, `addStatGains` o `setStats`. La copia de la
  forma virus (`VirusBackup`) guarda la forma y los stats de antes, como el original guarda la forma en la variable de
  guion `PSTAT_SUKAMON_BACKUP_DIGIMON` y los stats en `sukaBackup*` (decidido por el responsable de diseño,
  2026-10-20: la forma va con el partner). Al volver de la forma virus la sesión pone los stats reconstruidos con
  `setStats` y los deja en el tope de cada stat de `care.limits` (9999 HP y MP, 999 el resto), sin el tope por
  ganancia (`packages/session`: `EvolutionAdapter`).
- **Plazos de las necesidades.** `needDeadlinesOf(estado, reglas.care, reloj)` (`need_deadlines.hpp`) dice, para
  cada necesidad que tiene, cuántos frames faltan para que haga un daño duradero si nadie la atiende: el baño hasta que
  se hace encima, el hambre hasta que se cierra la ventana, el sueño hasta la hora de despertar, la herida hasta que
  enferma y la enfermedad hasta que pierde una vida; el cansancio no tiene plazo. Ninguna regla lo lee: lo usa la
  burbuja apilada del HUD (mejora, [ui.md](../../architecture/ui.md#estado-del-campo)) para ordenarlas.
- **Cacas.** `PoopPiles` guarda las cacas del mundo como el original: delante del partner, a un paso al azar si la
  casilla está ocupada, 16 por mapa y 100 en total, reutilizando las más antiguas.
- **Guardado.** `toYaml`/`fromYaml` con `PartnerStateVersion` (`state_yaml.hpp`); la sesión los envuelve en un
  `SectionSerializer` con sus migraciones. La versión 2 añade la forma a la copia de la forma virus:
  `addVirusBackupSpecies` sube una partida de la versión 1, que no la tenía, con la forma vacía. `PoopPiles::slots()`/`restore()` para las cacas. `toilet.wild_poop_due` (una caca que espera su escena
  del campo) es opcional: una partida de antes no lo tiene y no tiene ninguna esperando.

## Datos

- `rules/original/care.yaml` ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/ruleset_care.schema.json)): todos los números del
  cuidado, cada uno con la función del decomp de la que sale, los nombres de las estrategias y las `quirks`.
- `rules/original/life.yaml` ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/ruleset_life.schema.json)): vida, vidas, infelicidad y
  renacer (cómo se elige el huevo y la herencia).
- `rules/original/training.yaml` ([esquema](https://github.com/Indie-Modding-Games/dw-engine/blob/main/packages/content/schemas/ruleset_training.schema.json)): aptitudes, niveles,
  bonus, lugares y cursos.
- Tablas del disco del usuario, por rol del ruleset: `digimon` (nivel) y `raise` (horario de comida, energía, baño,
  comida favorita, patrón de sueño, aptitud y peso), leídas con `assets::loadDigimonTable` y `loadRaiseTable`.
- Los huevos, especies de nivel 0 ([especies](../../modding/species.md#huevos)): `loadSpeciesTable` añade a la tabla de
  especies cada huevo del catálogo cuyo bebé es una especie de nivel 1, primero los cuatro del paquete del juego y ocho
  como mucho; `PartnerLineage::eggs` se los da a la caja de huevos y a la escena del renacer.

Las tablas pequeñas que en el original están en el código (`SLEEP_PATTERN`) son constantes de reglas en los YAML, con
su cita. Los stats de los bebés al renacer son los stats de las especies huevo del paquete del juego.

## Estrategias

La lógica que se puede rediseñar va detrás de `StrategyRegistry` (ver
[rulesets](../../architecture/rulesets.md)); `original` es la del juego:

| Ruta | Interfaz | Qué decide |
|---|---|---|
| `care.strategies.care_mistakes` | `CareMistakeRule` | Si una necesidad desatendida cuenta como error de cuidado |
| `care.strategies.sickness_roll` | `SicknessRoll` | Si las horas sin dormir le enferman esta hora |
| `care.strategies.item_refusal` | `ItemRefusalRule` | Si rechaza un objeto |
| `life.rebirth.baby_choice` | `RebirthChoice` | En qué bebé renace |
| `training.gain_formula` | `TrainingGainFormula` | Cuánto da una sesión |

**El renacer es una estrategia** porque es la regla que más probablemente cambie un rediseño: el original elige un
bebé al azar (`rand() % 4` en `dooa.c`) y un mod puede querer que dependa de la especie muerta, de los errores o de
una elección del jugador. La herencia de stats (un % por nivel del tamer, solo con muerte natural) son números en
`life.yaml`; la elección del huevo es lógica y por eso va detrás de una interfaz que recibe el partner muerto.
`PartnerLineage::rebirth` usa el huevo de la caja si quedan vidas; sin ellas solo si `life.rebirth.random_egg_without_lives`
es `false` (en el original es `true`: el huevo sale al azar). La opción «Elegir el huevo al perder las vidas»
lo apaga ([game.md](../apps/game.md#opciones-de-reglas)).

## Rasgos

Los [rasgos de especie](../../architecture/rulesets.md#rasgos-traits) del compañero están en `PartnerCore::traits`
(`PartnerTraits`: los rasgos que valen con la forma de la que viene cada uno, y sus efectos sumados), que se leen con
`Partner::traits()`. `PartnerLineage::refreshTraits` los calcula a partir de `formsInForce()` y del nivel actual al
empezar, al restaurar, en cada cambio de especie (evolución, involución, eclosión) y al renacer; no se guarda nada de
ellos. Los ganchos de cuidado: `PartnerHunger` (`food_fill_percent`, y la felicidad de la comida), `PartnerActivities`
(cansancio y felicidad del entrenamiento), `PartnerHealth` (comida en mal estado, la tirada de cada hora
`SicknessRollStrategy::fallsSick` con el porcentaje del rasgo, la felicidad al enfermar), `PartnerSchedule`
(`sleep_later_hours` y el intervalo del baño), `PartnerToilet` y `needGaugesOf` (`toilet_interval_percent`), y
`PartnerCore::happinessChange`, por el que pasa la pérdida de felicidad de cada suceso de cuidado
(`happiness_loss_percent`). Tests: `tests/TraitTests.cpp`.

## Ventajas por nivel del jugador

Dos de las `tamer_perks` del conjunto de reglas ([conjuntos de reglas](../../architecture/rulesets.md)) actúan sobre el
compañero con sus propias llamadas, desde la sesión (`packages/session/src/SessionPerks.hpp`):
`move_regen_percent_per_hour` devuelve PV y PM con `PartnerRest::regainRest` por cada hora de juego que el jugador
camina, y `birth_lifetime_hours` suma vida a un huevo nuevo con `PartnerHealth::addLifetime` justo después de
`lineage().rebirth`. Tests: `packages/session/tests/SessionPerksTests.cpp`.

## Rarezas

Los bugs del original se corrigen sin bandera (issue #470; el original es solo una referencia mínima). Una rareza queda
por diseño detrás de una bandera de `quirks:`:

| Bandera | Rareza |
|---|---|
| `toilet_doubles_poop_interval` | Tras el baño o una caca en el suelo el aviso tarda el doble (solo la versión americana; la japonesa espera el intervalo una vez) |

Bugs corregidos de la ficha de cuidados:

| Bug del original | dwe |
|---|---|
| `handleSleeping` quita el hambre antes de mirarla: dormir con hambre nunca baja el peso | Mira el hambre primero: dormir con hambre resta `sleep.hungry_weight_loss` |
| `handleSleeping` suma las horas de sueño del patrón al contador de evolución, duerma lo que duerma | Suma las horas dormidas de verdad |
| `tickSicknessMechanics` guarda la probabilidad en un byte: una negativa da la vuelta y siempre acierta | Una probabilidad negativa es 0 |
| `setSleepTimes` tira `randomLimit(1)`, siempre 0: el horario del bebé nunca varía | Tira 0 o 1 hora más (`young_awake_variation_hours`) |
| `advanceBattleTime`: un combate que cruza la medianoche no suma edad, y la hora que acaba no suma hora de evolución | Suma el día de edad y la hora de evolución |
| `handleFood` siempre fija el bonus de entrenamiento: cualquier comida borra el que había | Solo una comida con bonus lo fija |
| `skipHours`, los combates y el entrenamiento cuentan el error de la ventana de hambre y luego `tickHungerMechanics` lo cuenta otra vez | Se cuenta una vez, al cerrarse la ventana |
| `skipHours` y `advanceBattleTime` suman intentos de enfermar por cada hora enfermo | Solo suben las horas enfermo |
| `skipHours` mira `(HOUR + hours % 4) == 0`: la vida por infelicidad solo baja a medianoche | Una vez por cada múltiplo de 4 horas cruzado |
| El `setFoodTimer` americano busca la comida siguiente desde la fijada antes de dormir y se salta las anteriores | Busca desde la hora de despertar, como la versión japonesa |
| `TRN_awardBrainsTrainingGains` pide el multiplicador del MP: la inteligencia usa la aptitud, la mejora del gimnasio y la práctica del MP | La inteligencia usa su propia aptitud |

Dos rarezas no tienen bandera: el contador muerto `subTiredness`, porque nada lo sube, y el año de 31 días del
entrenamiento, que se queda como hueco conocido sin bandera (decisión del responsable de diseño, 2026-10-20; ver la
tabla).

## Paridad con el original

Igual: hace lo mismo que el decomp. Corregido: un bug del original que dwe arregla. Desviación aprobada: distinto a propósito. Hueco: falta.

| Regla | Decomp | Nuestro | Test | Estado |
|---|---|---|---|---|
| Hora: evolución +1, vida −1; medianoche: edad +1 | `clock.c: tickGameClock` | `PartnerDays::stepClock`, `startDay` | `life_tests`: spends an hour, the day turns | Igual |
| Año: nivel del tamer ±1 | `clock.c: tickGameClock` | `startDay`, `care.year` | `mood_tests`: a new year | Igual |
| Orden de las reglas por fotograma | `partner_impl.c: tickConditions` | `Partner::tick` (`stepCare`) | `simulation_tests`: three days at once | Igual |
| Las reglas de cuidado y el baño solo corren en el estado normal del compañero, no en una escena de cuidado (comer, baño, montón); el reloj sigue | `partner.c: partnerTickNormal` (`PARTNER_STATE` 1 llama a `tickConditions` y `tickPoopingMechanic`) | `CareContext::partnerNormal` (la sesión lo quita con `FieldHolds::heldForCare`) | `hunger_tests`: care scene; `toilet_tests`: the urge runs only in the normal state... | Igual: comprobado contra el decomp (2026-11-01): el margen de las ganas no corre en una escena de cuidado ni con el jugador retenido, aunque ya esté en −1 |
| Horario de comida | `partner_impl.c: setFoodTimer` | `setFoodTimer`, `nextAdultMealHour` | `hunger_tests`: meal hours, baby every 2 | Igual |
| Comida al despertar: busca desde la última que fijó, sin día, y puede saltarse comidas | `partner_impl.c: handleSleeping`, `setFoodTimer` (rama de la versión americana) | `wakeUp` → `setFoodTimer` | `waking searches the next meal from the wake hour` | Corregido: la rama americana se salta comidas; dwe busca desde la hora de despertar, como la versión japonesa |
| Ventana de hambre y error de cuidado | `partner_impl.c: tickHungerMechanics` | `tickHunger`, `closeHungerWindow` | `hunger_tests`: unfed window | Igual |
| Energía y peso sin energía | `partner_impl.c: tickHungerMechanics` | `tickHunger` | `hunger_tests`: energy falls | Igual |
| Cansancio adelanta el hambre | `partner_impl.c: tickTirednessMechanics` | `tickTiredness`, `tickHunger` | `hunger_tests`: long tiredness | Igual |
| Comer: alimentado, sobrealimentado, favorita, tope | `partner_impl.c: partnerHandleFoodFeed`; `item.c: handleFood` | `eat`, `applyFood`, `answerHunger` | `hunger_tests` | Corregido: `handleFood` borra el bonus de entrenamiento con cualquier comida; dwe solo lo fija con una comida que lo tenga |
| Celebra al comer con hambre si come bastante o su favorita (clip 0xb) | `partner_impl.c: partnerHandleFoodFeed` | `answerHunger` → `EventKind::Cheered`; `FeedScene::cheer` | `hunger_tests`: a hungry partner cheers... | Igual |
| Rechazo de objetos; la marca de favorita dura un ofrecimiento; el chequeo de disciplina sigue al de la favorita | `partner_impl.c: partnerWillRefuseItem` | `OriginalItemRefusal` | `hunger_tests`, `mood_tests` | Igual |
| Horario de sueño | `partner_impl.c: setSleepTimes` | `setSleepTimes`, `scheduleNextSleep` | `sleep_tests`: pattern, baby | Corregido: el horario del bebé del original nunca varía (`randomLimit(1)`); dwe suma 0 o 1 hora |
| El cansancio adelanta el sueño | `partner_impl.c: tickSleepMechanics` | `tickSleep`, `cutAwakeTime` | `sleep_tests`: cut of 10 minutes | Igual |
| Penalización con sueño, sueño perdido | `partner_impl.c: tickSleepMechanics` | `tickSleep`, `missSleep` | `sleep_tests`: sleepy adult, misses its sleep | Igual |
| Dormir y recuperación | `partner_impl.c: handleSleeping`, `sleepRegen` | `sleep`, `regenerateWhileAsleep`, `wakeUp` | `sleep_tests` | Corregido: el original nunca baja el peso al dormir con hambre y suma las horas del patrón a la evolución; dwe mira el hambre primero y suma las horas dormidas |
| Hora protegida | `partner_impl.c: setImmortalHour`, `tickDeathCondition` | `inProtectedHour` | `life_tests`: death waits | Igual |
| Baño: aviso, margen, en el suelo | `partner_impl.c: tickPoopingMechanic`, `handleWildPoop`; `partner.c: tickWildPoop` | `tickPoop`, `poopOnGround`; con `CareContext::fieldScenes`, `wildPoopDue`, `leaveWildPile` y `finishWildPoop` para la escena del campo | `toilet_tests` | Igual |
| Baño y orinal portátil | `partner_impl.c: handleToilet`; `item.c: handlePortaPotty` | `useToilet`, `usePortableToilet` | `toilet_tests` | Igual |
| La casilla del baño solo manda al compañero si tiene ganas y no espera una caca en el suelo: la escena de la caca para al jugador desde su primer fotograma (estado 6), así que el baño ya no arranca a la vez que ella y la corta | `tamer.c: checkMapInteraction` (condición 8, `TAMER_STATE` 0); `partner.c: tickWildPoop` (`tamerSetState(6)`) | `PartnerToilet::goesToToilet`; la app: `FieldToilet::checkCell`, y `FieldPoop::update` no corre el fotograma en que el baño arrancó | `toilet_tests`: the urge runs only in the normal state... | Igual. Antes, con la caca pendiente (ganas a −1) y el jugador en la casilla, arrancaban las dos escenas en el mismo fotograma: la cámara iba al baño mientras la caca salía junto al jugador, y al acabar esta el baño seguía sin la retención de cuidados |
| Peso tras la caca | `partner_impl.c: handlePoopWeightLoss` | `loseWeightAfterPoop` | `toilet_tests`: the toilet gives | Igual |
| Cacas en el mapa | `partner_impl.c: createPoopPile` | `PoopPiles` | `toilet_tests`: piles | Igual |
| Comer caca | `partner_impl.c: handleEatingPoop` | `eatPoop` | `toilet_tests`, `health_tests` | Igual |
| Barra de virus | `partner_impl.c: tickConditions` | `tickVirusBar` | `toilet_tests`: sixteenth pile | Igual |
| Copia de la forma virus: forma y stats | `partner_impl.c: tickConditions` (`sukaBackup*`); variable de guion `PSTAT_SUKAMON_BACKUP_DIGIMON` | `PartnerState::virusBackup` (`VirusBackup`), versión 2 del estado | `toilet_tests`: sixteenth pile; `state_yaml_tests`: version 1 | Igual (2026-10-20): la forma se guarda con el partner y no en una variable de guion; las partidas de la versión 1 la cargan vacía |
| Enfermar por no dormir, por zona, por herida | `partner_impl.c: tickSicknessMechanics` | `tickSickness`, `OriginalSicknessRoll` | `health_tests` | Corregido: la probabilidad en un byte del original convierte una negativa en acierto; dwe la toma como 0 |
| Enfermedad sin tratar: vida | `partner_impl.c: tickSicknessMechanics` | `tickSickness`, `loseLife` | `health_tests`: twelve hours sick | Igual |
| Comida que enferma | `item.c: handleItemSickness` | `rollFoodSickness` | `health_tests`: a food | Igual |
| Venda y medicina | `item.c: handleStatusItems`, `handleMedicineHealing` | `cure` | `health_tests`: cures | Igual |
| Regañar y elogiar | `partner_impl.c: handlePraiseScold` | `scold`, `praise` | `mood_tests` | Igual |
| Límites | `partner_impl.c: tickConditionBoundaries` | `clampBoundaries` | `mood_tests`: within -100 and 100 | Igual |
| Enfado | `partner_impl.c: tickUnhappinessMechanics` | `tickSulking` | `mood_tests`: sulking | Igual |
| Zona que gusta o no | `partner_impl.c: tickTirednessMechanics` | `tickTiredness` | `mood_tests`: liked area | Igual |
| Qué le parece la zona: las listas de regiones del mapa frente a la región favorita de la especie | `map.c: loadMapSetup` | `areaResponseOf` (`area_response.hpp`); la sesión lo calcula al entrar en cada mapa | `area_response_tests` | Igual |
| Cansado | `partner_impl.c: tickTirednessMechanics` | `tickTiredness` | `mood_tests`: at 80 | Igual |
| Vida por infelicidad | `partner_impl.c: tickConditions` | `tickUnhappyLifetime`, `loseUnhappyLifetime` | `life_tests`: unhappy | Igual |
| Muerte natural | `partner_impl.c: tickDeathCondition` | `tickDeath`: espera al tamer libre (`tamerIdle`) y a que no corra ningún guion (`scriptIdle`); la vida que quita una enfermedad sin tratar, también | `life_tests`: natural death, death waits | Igual |
| Renacer y herencia | `evolution.c: reincarnatePartner`; `partner_impl.c: initializeReincarnatedPartner`; `dooa.c` | `rebirth`, `OriginalRebirthChoice` | `life_tests`: rebirth | Igual |
| Combate: tiempo, comida y caca | `tamer.c: advanceBattleTime` | `passBattleTime` (los pasos de caca salen de `toilet.poop_step_minutes`) | `a battle's minutes bring the meal closer ...`, `a battle across midnight ...` | Corregido: el original no suma edad a medianoche ni hora de evolución; dwe suma las dos |
| Combate que ya resolvió `packages/game/battle`: sus números y la cuenta horaria si acaba una hora | `tamer.c: startBattle`, `advanceBattleTime` | `applyBattle` (`BattleConsequences`), `passBattleTime` | `a battle the battle system settled ...`, `a settled battle that ends an hour ...` | Igual |
| Saltar horas | `partner_impl.c: skipHours` | `skipHours` | `activity_tests`: rest | Corregido: el original cuenta la ventana de hambre dos veces y suma intentos de enfermar; dwe la cuenta una vez y suma horas enfermo |
| Infelicidad al saltar horas | `partner_impl.c: skipHours` | `unhappyChecksWhileSkipping` | `activity_tests`: rest, once per four-hour mark | Corregido: el original solo resta a medianoche; dwe resta por cada múltiplo de 4 horas cruzado |
| Multiplicador de entrenamiento | `trn_reward.c: TRN_calculateTrainingMultiplier` | `OriginalGainFormula` | `training_tests` | Corregido: el original da a la inteligencia el multiplicador del MP; dwe usa la aptitud de inteligencia |
| Ganancias y cansado del todo | `trn_reward.c: TRN_award*TrainingGains` | `OriginalGainFormula` | `training_tests` | Igual |
| Tope de cada ganancia: 999 | `trn_reward.c: TRN_award*TrainingGains` (solo la primera ganancia de la sesión); sin tope por ganancia en `item.c: handleFood`, `evl.c: EVL_applyEvolution` y `partner_impl.c: setReincarnateStats` | `addStatGains`, `care.limits.stat_gain_max` | `stat_gain_tests` | Desviación aprobada (2026-10-20): toda ganancia se queda en 999, también la de un objeto (un objeto de +1000 HP da +999), la media de la evolución (sube 999 como mucho) y la herencia; los dos efectos se aceptan |
| Tope de cada stat: 9999 y 999 | `item.c: addWithLimit`; `evl.c: EVL_clampBaseStats` | `addStatGains`, `care.limits` | `training_tests`: stop at 9999 | Igual |
| Vuelta de la forma virus: stats reconstruidos | `partner.c: callDigimonRoutine` (2); `evl.c: EVL_scaleBaseStats`, `EVL_clampBaseStats` | `setStats` y el tope de `care.limits` en `packages/session` (`EvolutionAdapter`) | `packages/session`: `back from the virus form ...` | Igual (2026-10-20): sin el tope de 999 por ganancia |
| Hora de entrenamiento | `trn_reward.c: TRN_advanceTrainingTime` | `passTrainingHour` | `training_tests`: takes an hour | Igual |
| Año de 31 días al entrenar | `trn_reward.c: TRN_advanceTrainingTime` (el día vuelve a 0 en 31; el reloj, en 30) | — (usa el reloj, 30) | — | Hueco conocido (2026-10-20): se queda así, sin bandera |
| Patrones de sueño | `partner_impl.c: SLEEP_PATTERN` | `care.sleep.patterns`, con su cita | `rules_tests`: the original's numbers | Igual (2026-10-20): constantes del ruleset |
| Stats fijos de los bebés del renacer | `partner_impl.c: initializeReincarnatedPartner`; `dooa.c: REINCARNATE_BABY_TYPE` | los huevos del paquete del juego `game:egg_1` a `game:egg_4` (`stats` y `to:`), con su cita | `species_tests`: los números y el orden del original | Mejora (2026-12-06): los huevos son especies, así que un huevo instalado se suma |
| Evoluciones al despertar | `partner_impl.c: handleSleeping` | — (`packages/game/evolution`: `Evolution::wakeUp`, que la sesión llama al despertar) | — | Fuera de este módulo |
| Técnicas tras renacer | `evolution.c: reincarnatePartner` | — (`packages/session`: `BattleAdapter` con el evento `Reborn`, `partner_moves.reborn_slot`) | — | Fuera de este módulo |

## Tests

Un test por regla de la ficha, en `hunger_tests.cpp`, `sleep_tests.cpp`, `toilet_tests.cpp`, `health_tests.cpp`,
`mood_tests.cpp`, `life_tests.cpp`, `activity_tests.cpp`, `training_tests.cpp` y `stat_gain_tests.cpp` (el tope de
cada ganancia, por cada camino que sube un stat), con especies de prueba inventadas (`partner_fixture.hpp`) sobre el
ruleset `original` del paquete `game`. Además:

- `rules_tests.cpp`: los números del original, los esquemas, valores que las comprobaciones rechazan, un valor del
  ruleset cambiado (la ventana de hambre) y una estrategia cambiada (sin errores de cuidado).
- `simulation_tests.cpp`: tres días de golpe, por horas y fotograma a fotograma dan el mismo estado y los mismos
  eventos; ocho días cuidados con la misma semilla dan el mismo partner, que vuelve igual de `toYaml`/`fromYaml`.
- `need_deadlines_tests.cpp`: el plazo de cada necesidad es el frame en que su regla hace el daño (un frame antes no
  pasa nada).
- `state_yaml_tests.cpp`, `species_tests.cpp` (tablas `digimon` y `raise`).
- `the user's disc, extracted: ...` (lento): con `DWE_CONTENT`, todas las especies del disco cargan, sus patrones de
  sueño existen, cada novato pasa un día y los cuatro huevos dan bebés con los stats del original.
