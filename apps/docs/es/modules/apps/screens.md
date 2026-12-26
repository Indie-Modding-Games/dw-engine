# screens

Los modelos de vista de las pantallas del juego (`dwe::screens`): qué enseñan la pantalla de combate, el HUD del campo
y el menú del compañero, sacado de la partida (`packages/session`) y de los sistemas (`packages/game/*`) sin decidir ninguna regla. Corre sin
ventana, así que sus tests no abren nada. El juego (`apps/game`) los publica a la UI y los documentos (`ui/battle`,
`ui/partner_menu` del paquete `game`) solo los dibujan.

## Cómo llega a la UI

Cada vista se convierte en ajustes de la UI (`settingsOf`) y `publish` cambia solo los que han cambiado y después sube
un ajuste de revisión (`battle.revision`, `partner.revision`, `bag.revision`). El documento redibuja cuando cambia la
revisión, así lee una vista completa y nunca media.

Las listas van como `<lista>.count` y `<lista>.<i>.<campo>` (`battle.fighter.0.hp`). Los textos van como claves:

- los nombres del original (especies, objetos, técnicas) son claves de las tablas de texto extraídas, por su índice
  en la tabla de datos (`NameKeys`: `main.digimon_names.NNNN`, `main.item_names.NNNN`, `main.move_names.NNNN`);
- las etiquetas que el original tiene (los comandos, `btl.command_names`; HP, MP, Ataque..., `main.stat_labels`;
  usar, mover, ordenar, tirar, `main.item_menu_labels`) también;
- lo demás son claves propias del juego en `localization/<idioma>/battle.yaml` y `partner_menu.yaml`, y la etiqueta de
  la moneda, `common.bits` (el `main.battle_ui_bits_labels` del original se deja como se extrajo en todas las
  traducciones, así la palabra del idioma para la moneda, «ビット» en japonés, sale de los textos del motor).

## Pantalla de combate

`battleViewOf(battle, names)` mientras dura el combate; `battleEndViewOf(result, aftermath, names)` al acabar.

| Ajuste | Valor | Qué es |
|---|---|---|
| `battle.fighter.<i>.{name,hp,max_hp,mp,max_mp,fainted,status,hp_bar}` | clave, números, booleanos, clave | El compañero (0) y los enemigos: nombre, barras, si ha caído, su estado (`battle.status.*`) y si el HUD enseña ahora su barra de HP. La del compañero se ve siempre; la de un enemigo, solo un rato tras recibir daño y sin barra de MP (`battle_main.c: BTL_renderEnemyHPBars`) |
| `battle.menu.<i>.{command,label,available,current}` | número, clave, booleanos | Las entradas que su inteligencia permite, en orden (`command_menu.c: BTL_renderCommandMenu`): el comando, su etiqueta (los comandos del original o el nombre de la técnica), si se puede elegir (el golpe final, solo con el indicador lleno) y si es la orden que sigue |
| `battle.menu.<i>.icon` | texto | El icono de BTLCOMND de la entrada: `command-<n>` (el número del comando, de huir a cambiar), `special-<tipo>` (una técnica, por el tipo de su efecto, 0 a 6) o vacío (el golpe final, que no tiene icono en la tira) |
| `battle.menu.{top,bottom,blink}` y la revisión `battle.menu.motion` | números, booleano | La tira de órdenes en movimiento (`command_menu.c: BTL_tickCommandMenu`, `screens::CommandMenuMotion`): sus bordes de arriba y de abajo en líneas del original (0 en el centro). Al abrirse con el rótulo «BATTLE» baja de -152/-120 a -100/-68 en 13 fotogramas, primero el borde de abajo (la tira se estira) y luego el de arriba; al acabar el combate sube igual al revés y el combate termina 16 fotogramas después (`BTL_isCommandMenuClosed`). `blink` cambia el icono de la orden señalada a su segundo cuadro cada 8 fotogramas, contados desde que se abre la tira y solo mientras se lucha (medido: el primer cambio con el temporizador en 56). En un combate de copa (`std_main.c: STD_addCommandMenu`, `CommandMenuMotion::openForMatch`) la tira aparece ya quieta al pie de la pantalla, de 68 a 100, sin deslizarse, con el nombre de la orden 14 líneas encima (`STD_renderMoveName`); al acabar se quita al instante (`STD_removeCommandMenu`); el aspecto original la coloca con la clase `match` de `#commands` (leído del decomp; Suposición: sin medir, no hay estado guardado de copa) |
| `battle.bars.{hp_x,mp_x}`, con la revisión `battle.menu.motion` | números | Las barras de HP y MP del compañero en movimiento (`battle_hud.c: BTL_tickPartnerStatusBars`, `screens::PartnerBarsMotion`): el borde izquierdo de cada una en píxeles del original desde el centro (`BTL_STATUS_BAR_X`: 160, fuera por la derecha, a 46 en su sitio). Siguen a la tira (`BTL_COMMAND_MENU_ACTIVE`): al abrirse entran por la derecha, la de HP en 7 fotogramas y la de MP desde el 3.º hasta el 9.º; se quedan, con el indicador del golpe final, durante la victoria y la caja final (antes dwe las escondía), y al subir la tira salen, primero la de MP y la de HP desde el 3.º fotograma, fuera en el 9.º. Igual al original; solo el aspecto original las desliza |
| `battle.shout.{shown,text,anchor_x,anchor_y,node_x,node_y,y,hop,scale}`, con la revisión `battle.shout.revision` | texto y números | El grito del jugador al dar una orden (`command_shout.c: BTL_drawCommandShout` y `BTL_renderCommandShout`, `screens::CommandShout`): el texto de la orden (`btl.shouts.*`, órdenes 1 a 7) o el nombre de la técnica (8 a 11, el golpe final usa su hueco). Se ancla sobre el nodo 4 del modelo del jugador (`FighterViews::playerNodeOnWindow`), en píxeles del original desde el centro: x limitada a ±140 contando la media anchura (12 px por letra), y a [-100, 100]. Crece de 0,2 a 1 en 4 fotogramas (`(f*2+2)/10`), dura 20 fotogramas y sigue la tabla de salto (sube hasta -40) o, si el nodo está por encima de -40, la de caída (baja hasta 40); sombra negra a +1,+1. Igual al original; no sale si ya no quedan rivales |
| `battle.finisher.{progress,goal,ready,charging,charge}` | números, booleanos | El indicador del golpe final (`battle_hud.c: BTL_renderFinisherGauge`) y su carga durante el aura (`command_menu.c: BTL_tickFinisherChargeup`) |
| `battle.revive_seconds` | número, -1 sin cuenta | Los segundos que le quedan al compañero caído para levantarse, desde que el original enseña la cuenta (`command_menu.c: BTL_renderDeathCountdown`) |
| `battle.bag.{available,open}`, `battle.item_in_flight` | booleanos | La bolsa del domador: si se puede abrir (no huyendo, no sin domador, sin otro objeto en el aire), si está abierta y si un objeto lanzado va de camino (`battle_tick.c: tamerTickBattle`, `main.c: tickThrownItem`). La UI no dibuja nada con `item_in_flight`: el original no tiene texto mientras vuela el objeto, así que la línea «¡Ahí va!» se quitó de las dos pieles |
| `battle.end.outcome` | clave | `battle.outcome.victory`, `fled` o `defeat` |
| `battle.end.<i>.{parts,name,amount,subject}` | texto, claves, número | Las líneas de la caja final (`battle_ui.c: handleBattleEndBox`), en el orden del original: objetos que sueltan los enemigos, herida, órdenes aprendidas, bonus de MP, técnica aprendida; luego las de dwe: vidas perdidas, objetos perdidos, quien se une a la ciudad. `parts` son las piezas de la línea separadas por `|`: una clave de texto, o marcas sueltas si empieza por `{` (`{color:7}` amarillo, `{color:1}` blanco, `{br}` fila, `{wait}` fila y espera). `name`, `subject` y `amount` rellenan las claves |
| `battle.end.gain.<i>.value` | número | Lo que ha ganado cada estadística (HP, MP, ataque, defensa, velocidad, cerebro) |
| `battle.end.stat.<i>.{value,max}` | números | Cada estadística antes de subir y su tope: la caja cuenta desde ahí y dibuja su barra contra el tope (`renderPostBattleStatsBox`) |
| `battle.end.bits`, `battle.end.money` | números | Los bits ganados y el dinero con ellos ya dentro: la caja del saldo cuenta hasta él (`tickBitBox`) |
| `battle.frame_seconds`, `battle.end.{count_delay_frames,wait_frames}` | números | Lo que dura un fotograma de combate y el ritmo de las cajas, del ruleset (`battle.hud`): la espera antes de contar y la de cada línea. Las cajas se cierran solas al acabar; un botón salta lo que corre y escribe la línea siguiente |

Con la bolsa abierta, el juego publica `bagViewOf(inventory, items, names, UseContext::Battle)` (los ajustes `bag.*`
de abajo): `usable` dice qué objetos se pueden lanzar en combate y `discardable` es siempre falso. La bolsa que se ve
es la del campo (`ui/partner_menu`, página de objetos, con `partner_menu.context = battle`): su Usar envía `bag_use`
cuando se han cerrado sus cajas y el combate lanza el objeto (QA-M19).

El juego añade `battle.phase` (`intro`, `fight`, `victory`, `end` o `closing`; `closing` es la tira de órdenes subiendo tras la caja final y la salida de los enemigos (`battle_main.c: BTL_deinitializeCombat`), sin entrada; `victory` es la victoria antes de la caja final, sin caja ni entrada: la espera de 0x29 fotogramas de `BTL_handleVictorySequence`, el sonido 0x18 y las poses del jugador (clip 0xb) y del compañero (clip 0x2a), hasta que ambas terminan; el port corta las poses a los 200 fotogramas de batalla si alguna no termina), y el documento envía `battle_command` (el número del comando),
`battle_charge`, `battle_close`, `battle_end_count` y `battle_end_counted` (la cuenta de la caja del final, para sus
sonidos), `battle_bag_open`, `battle_bag_close` y `battle_throw` (el número de la ranura)
([ui.md](../../architecture/ui.md)).

Con el aspecto original, el HP y el MP del compañero se dibujan con las cifras del original
(`battle_hud.c: BTL_renderNumber`: las de 7 × 11 de BI_IN, blancas y sin tinte, a la derecha en cuatro posiciones),
las mismas que el HUD del versus. Las coloca `ui/common/hud_digits.lua` y les da su imagen
`skins/original/theme.rcss`. El aspecto moderno escribe el número como texto.

### Apertura del combate

`BattleIntro` es la apertura del original paso a paso, a su ritmo de combate (20 frames por segundo): la marca de
enfado sobre cada enemigo mientras el original carga el combate (`btl.c: handleBattleStart`, `renderFleeBubble`),
el rótulo «BATTLE» con sus 155 piezas que llegan volando con su estela y parpadean al juntarse
(`battle_hud.c: BTL_renderBattleStartText`, `battle_setup.c: BTL_handleBattleIntro`) y su estallido
(`BTL_renderBattleStartTextBurst`). Las piezas salen de una semilla, así que una ruta ve siempre la misma apertura.
`battleIntroViewOf(intro, marcas)` y `settingsOf(vista, enemigos)` dan los ajustes que lee el documento, que redibuja
con `battle.intro.revision`. El juego los publica una vez por fotograma dibujado (no por tick: un fotograma lento que
hace varios ticks no redibuja varias veces) y el documento solo toca las piezas cuyo grupo cambió:

| Ajuste | Valor | Qué es |
|---|---|---|
| `battle.intro.step` | texto | `anger`, `banner`, `burst` o `done` |
| `battle.intro.anger.<i>.{shown,x,y}` | booleano, % | Si la marca del enemigo `i` se ve y dónde, en % de la ventana (su centro) |
| `battle.intro.anger.scale` | % | El tamaño de las marcas: crecen 5 frames y luego laten (`FLEE_BUBBLE_SCALE`) |
| `battle.intro.flash` | 0 a 2 | La paleta con la que parpadea el rótulo cuando todas sus piezas han llegado |
| `battle.intro.pieces` | texto | Las piezas que se ven, siete números cada una en píxeles de la pantalla de 320 × 240 del original: x, y, ancho, alto, textura (0 a 2), estela y 1 si la estela va a la izquierda |

Paridad del rótulo (medido en el original el 2026-11-04, `11_battle_agumon`):

| Regla | Decomp | Aquí | Test | Estado |
|---|---|---|---|---|
| Orden de llegada de las piezas: al preparar el rótulo cada pieza recibe su índice y luego, pieza a pieza, se cambia con la de una tirada `randomLimit(155)` (la pieza 0 medida queda con el índice 151; x 519, y −48, velocidad −96, deriva (−258, −72), estela 24, textura 1) | `battle_hud.c: BTL_initializeBattleStartTextBurst`, `BTL_shuffleBattleStartTextPieces` | `BattleIntroBanner::start`, `shufflePieces` | the banner is finished two frames after its pieces are in, and again once they burst | Igual en el orden de las tiradas; Suposición: las tiradas salen del generador propio de la apertura (`std::minstd_rand` con semilla), no del del combate, así que las piezas no coinciden una a una con el original |
| Fin del rótulo: `BTL_BATTLE_TEXT_FINISHED` se pone en el fotograma en que todas las piezas han llegado (empieza el parpadeo) y se lee al principio del siguiente, así que el estallido empieza dos fotogramas después; se vuelve a poner cuando no queda pieza dentro de la caja ±180 × ±140. El estallido medido dura 60 VSync, 20 fotogramas de combate | `battle_hud.c: BTL_isBattleStartTextFinished`, `BTL_renderBattleStartTextBurst`; `battle_setup.c: BTL_handleBattleIntro` | `BattleIntro::finished`, `stepBanner`, `BattleIntroBanner::stepBurst`, `burstCorner` | the banner is finished two frames after its pieces are in, and again once they burst (15 a 25 fotogramas) | Igual |

### Cuenta atrás del compañero caído

`deathCountdownLookOf(timer)` da el aspecto de la cuenta atrás que el original pone sobre el compañero caído
(`command_menu.c: BTL_initializeDeathCountdown`, `BTL_addDeathCountdown`, `BTL_tickDeathCountdown`,
`BTL_renderDeathCountdown`): la estrella de BI_IN y encima la cifra, 5 a 1. `deathCountdownTimerOf(combate)` cuenta
sus fotogramas desde el fotograma 20 del compañero en el suelo (`reviveCountdownShownAt`) y `deathCountdownAnchorOf`
la pone en el nodo 1 del compañero tal como se veía al aparecer. `BattleScreen` la publica con las barras de HP
(`battle.hp_bars.revision`):

| Ajuste | Valor | Qué es |
|---|---|---|
| `battle.death_countdown` | texto | Vacío si no se ve; si no, siete valores: x e y del ancla en % de la ventana, la cifra (5 a 1), la escala de la cifra y la de la estrella (1 tal cual), el giro en grados y la paleta de la estrella (0 a 2) |
| `battle.stun_signs` | texto | Vacío sin un luchador aturdido; si no, cuatro valores por cada cartel de aturdimiento que el campo dibuja sobre un luchador: izquierda, arriba, ancho y alto en % de la ventana (el cartel mide 40 x 44 píxeles de la pantalla de 240 líneas del original sobre el pie de su poste). El documento de batalla aparta de ellos las barras de los enemigos |

| Regla | Decomp | Aquí | Test | Estado |
|---|---|---|---|---|
| Aspecto fotograma a fotograma, medido el 2026-11-04 (`dw-original`): en el primer tick la estrella mide 40 × 40 (u 0x32, v 0x80 de la página 896, 256; centro 20, 20), escala 0x1000, CLUT y 0x1ed; la cifra 16 × 16 (centro 8, 8) a 0x1000. Paso = temporizador hasta 30 y luego `t % 31 + 1`. Pasos 2 a 4: la cifra +0x199 por paso; 5 a 7: −0x199; si no, 0x1000. Cada tercer paso hasta el 20 la estrella pasa a la paleta siguiente (13 → 14 → 15 → 13; seis cambios por ciclo, así que cada ciclo empieza en la 13). Desde el paso 21, ambas a `((100 − (paso − 20) × 5) << 12) / 100` y +0x40000 de giro por paso (64°); en el tick 26, 0x0B33 y 0x180000. La cifra es `(t + 29) / 30`: 5, 4, 3, 2 (u 0x50/0x68/0x58/0x68, v 0xa8/0x90/0x90/0x80) y luego 1 (0x58, 0x80); se dibuja por última vez en el tick 150 | `command_menu.c: BTL_initializeDeathCountdown`, `BTL_tickDeathCountdown`, `BTL_renderDeathCountdown` | `screens::deathCountdownLookOf`; `ui/battle/fighters/panels.lua: draw_death_countdown`; aspecto original: `#death-countdown` con los sprites `death-badge-*` y `death-digit-*` | the countdown pops its digit, then shrinks and spins away, a second each; the countdown's setting is empty while it does not show | Igual. El ancho 39 cuando la cifra pasa de 0x2000 no ocurre nunca (llega a 0x14CB). El aspecto moderno sigue con su texto (`#revive`) |
| Cuándo y dónde aparece: al fotograma 20 del compañero en el suelo (`DEATH_COUNTDOWN` 20) en su nodo 1 (`getEntityScreenPos(entity, 1)`), sujeto a x ±140 e y ±100 desde el centro (medido: 3, −56); avanza solo sin objeto lanzado en vuelo, como la cuenta del combate; revivir la quita (`item.c: handleRestore` → `BTL_removeDeathCountdown`) | `battle_setup.c: BTL_isBattleFinished`; `command_menu.c: BTL_addDeathCountdown`, `BTL_removeDeathCountdown` | `screens::deathCountdownTimerOf`, `deathCountdownAnchorOf`, `BattleScreen::publishHpBars` | the countdown shows from the partner's frame 20 on the ground until it is revived; the countdown stands on the partner's node, kept near the screen's middle | Igual. Suposición: el objeto hace su primer tick en el mismo fotograma en que se añade (temporizador 1 en el fotograma 20) |

### Números de daño

`DamageNumbers` son los números que saltan de los luchadores (`entity_text.c`): una cola por luchador de hasta 8, cada número a los pies de su luchador (`follow` lo lleva ahí en cada tick) y movido fotograma a fotograma al ritmo del combate (ver la fila en [battle.md](../game/battle.md#paridad-con-el-original)). `BattleScreen` añade los de cada fotograma y da un paso; tras la victoria siguen solos. `settingsOf(números)` da los ajustes que lee el documento, que redibuja con `battle.damage.revision`:

| Ajuste | Valor | Qué es |
|---|---|---|
| `battle.damage.numbers` | texto | Los números dibujados en el último fotograma, siete valores cada uno: x e y del ancla en % de la ventana, desplazamiento de la primera cifra desde ella en píxeles del original (x, y), valor, color (0 normal, 11 verde de curación o subida, 12 veneno) e icono (0 ninguno, 1 HP, 2 MP, 3 ataque, 4 defensa, 5 velocidad) |
| `battle.damage.advantages` | texto | Un valor por número de `battle.damage.numbers`, en su orden: 2 y 1 si la especialidad de la técnica del golpe tiene una ventaja grande o normal sobre la del defensor, -1 y -2 una desventaja, 0 ninguna (`game::battle::advantageOf`; las flechas de daño) |

### Barras de HP de los enemigos

`enemyHpBarOf` coloca y tiñe la barra de un enemigo (`battle_main.c: BTL_renderEnemyHPBars`): recibe dónde se ve el nodo 1 de su modelo (fracción de la ventana), la proporción de la ventana y su HP, y da la esquina de la barra desde ese punto en píxeles del original, el ancho del relleno y su tinte (ver la fila en [battle.md](../game/battle.md#paridad-con-el-original)). `BattleScreen` la calcula en cada tick para los enemigos cuya barra se ve (`Battle::hpBarShown`), así que sigue al enemigo, y la quita al acabar el combate. `settingsOf(barras)` da los ajustes que lee el documento, que redibuja con `battle.hp_bars.revision`; solo el aspecto original las enseña:

| Ajuste | Valor | Qué es |
|---|---|---|
| `battle.hp_bars` | texto | Las barras dibujadas en el último fotograma, nueve valores cada una: enemigo (1 a 3), x e y del ancla en % de la ventana, esquina de la barra desde ella en píxeles del original (x, y), ancho del relleno (0 a 50), tinte rojo y verde (128 tal cual, 255 el doble) y HP |
| `battle.markers` | texto | Las marcas de un combate de copa entre dos de la misma especie (`std_main.c: STD_initializeCombat` llama a `STD_initializePlayerMarker` solo entonces; `STD_renderPlayerMarker`), tres valores cada una: luchador (0 el compañero, «1P»; 1 el rival, «COM») y x e y del ancla en % de la ventana: el nodo 1 de su modelo movido a la derecha media radio de la especie a su profundidad; la esquina de la marca, 32 píxeles por encima. El aspecto original dibuja las burbujas de STDTIM (página 768, 0; CLUT 0, 481; 48 × 31 y 47 × 31); el moderno, una etiqueta con el texto. Leído del decomp; Suposición: sin medir (no hay estado guardado de copa) |

## Caja de vidas

`LivesBox` es la caja de vidas de una vida perdida (`murd.c: MURD_createLivesBox`, `MURD_tickLivesBox`,
`MURD_renderLivesBox`, `MURD_animateLivesBoxOut`, `MURD_removeLivesBox`) sobre la caja animada del original (`ui.c:
createAnimatedUIBox`, `renderUIBoxAnimated`), fotograma a fotograma al ritmo de la escena: su contorno gris crece
desde el compañero durante 5 fotogramas, la caja enseña un hueco por vida, con la recién perdida llena hasta el
fotograma 0xa, parpadeando de dos en dos hasta 0x1e y vacía después; al cerrarse encoge otros 5 fotogramas hacia el
compañero. Al abrirse suena el 0 y al empezar a cerrarse el 1, en el canal 0. Medido en el original (vida perdida
tras un combate): la caja se crea en el fotograma 0x23 de `MURD_tickScene`, el contorno se dibuja del 35 al 39, la caja
está en su sitio desde el 40 y `MURD_tickLivesBox` cuenta su fotograma desde ese mismo 40 (fotograma = escena − 39),
porque `renderUIBoxAnimated` la pone en su sitio tras dibujar el último contorno y `tickUIBox` la mueve desde el
siguiente; el corazón perdido parpadea así del 49 al 68 de la escena. El fundido de la escena (capa 0, 0 a 0xa0 del
0x5f al 0x87) oscurece también la caja: el documento baja su opacidad con `screen_fade`, como el HUD (Suposición:
opacidad 1 − fundido en vez de la resta del original). El documento `ui/lives_box` redibuja con `lives_box.revision`:

| Ajuste | Valor | Qué es |
|---|---|---|
| `lives_box.shown`, `lives_box.outline` | booleanos | Si la caja se ve, y si solo su contorno (mientras crece o encoge) |
| `lives_box.grow` | número | Cuánto ha crecido: 0 en el compañero, 1 en su sitio |
| `lives_box.anchor_x`, `lives_box.anchor_y` | números | El punto medio del compañero en pantalla, en porcentaje de la ventana |
| `lives_box.lives`, `lives_box.slots` | números | Las vidas que quedan tras perder una y los huecos (las vidas con las que se empieza) |
| `lives_box.lost_full` | booleano | Si la vida recién perdida se ve llena este fotograma |

El documento dibuja cada vida como la imagen del original (`life-N`, la celda llena o vacía de `ETCHI/LIFE.TIM`)
dentro de un hueco (`slot-N`) que `logic.lua` marca `empty` para una vida ida o que se apaga parpadeando, así un
aspecto puede dibujar su propia vida en el hueco y ocultar la imagen. El aspecto pixel dibuja así sus corazones y deja
la caja translúcida (`image-color` c0 en su marco) para que el compañero se siga viendo detrás, como tras la caja
translúcida del original. Antes dibujaba los corazones en la propia imagen bajo un `image-color` transparente, que
los ocultaba también: una vida perdida enseñaba tres huecos vacíos y ningún parpadeo, el reporte «no vi la animación
de muerte al perder las vidas» (2026-11-20).

## HUD del campo

`fieldHudViewOf(hora, compañero, shown)` es el estado del campo: la hora y el día, felicidad y disciplina, hambre,
sueño, baño, cansancio, herida y enfermedad, con lo que urge cada una (`urgency`: su puesto por el plazo de
`PartnerView::needDeadlines`, para la burbuja apilada), y HP y MP, solo con números y booleanos para que el juego la
compare en cada frame sin construir textos.
`fieldHudLabelSettings()` da las etiquetas, que se publican una vez. Los ajustes `hud.*`, sus unidades y cuándo se
actualizan son el contrato de datos de cualquier aspecto: están en [ui.md](../../architecture/ui.md#estado-del-campo).

## Menú del compañero

`partnerStatusViewOf(partner, names)` es la página de estado y `bagViewOf(inventory, items, names, context)` la bolsa
(`context` es `UseContext::Field` en el menú y `UseContext::Battle` en combate).

| Ajuste | Valor | Qué es |
|---|---|---|
| `partner.{name,age,weight,lives,hp,max_hp,mp,max_mp}` | clave, números | Lo que enseña la vista de estadísticas del original (`game_menu.c: renderDigimonStatsView`): nombre, edad en días, peso, vidas, HP y MP actuales y máximos |
| `partner.pool.<i>.{label,value,min,max}` | clave, números | Las barras de HP (0) y MP (1): el máximo de cada uno sobre 9999, no lo que le queda, como las dibuja el original debajo de los números (`game_menu.c: renderDigimonStatsView`, `renderDigimonStatsBar`) |
| `partner.stat.<i>.{label,value,min,max}` | clave, números | Las barras de ataque, defensa, velocidad y cerebro, sobre 999 |
| `partner.meter.<i>.{label,value,min,max,two_tone}` | clave, números, booleano | Felicidad, disciplina y virus, con sus límites del ruleset. Felicidad y disciplina son barras de dos tonos: la barra se llena del mínimo a la mitad del rango y vuelve a llenarse en otro color de la mitad al máximo (`game_menu.c: renderDigimonStatsView`) |
| `partner.condition.<i>.key` | clave | Lo que le pasa ahora (sueño, cansancio, hambre, baño, enfado, herida, enfermedad) |
| `partner.tiredness.{label,value,min,max}` | clave, números | Extra que el original no enseña: el cansancio (0–100, `PartnerState::tiredness`) como barra simple. La página lo dibuja con la opción `status_extras` ([extras de la ficha](#extras-de-la-ficha)) |
| `partner.care_mistakes` | número | Extra que el original no enseña: los errores de cuidado con este compañero (`careMistakes`), con la misma opción |
| `partner.favorite_food` | clave | Extra que el original no enseña: el nombre de la comida favorita de la especie (`screens::setFavoriteFood`); vacío si la favorita no es una comida (las recién nacidas tienen el objeto 0) y la ficha dice «Ninguna». La fila se ve con la Mejora `favorite_food` (ver «Comida favorita» en `game.md`) |
| `partner.traits.on`, `partner.trait.<n>.{id,name,description,species}` | booleano, claves | La página de rasgos (`screens::partnerTraitsViewOf`, `PartnerTraitsView.hpp`): si el conjunto de reglas tiene [rasgos](../../architecture/rulesets.md#rasgos-traits) (la pestaña y la página solo se ven entonces) y cada rasgo que vale con las claves `trait_names.<id>`, `trait_descs.<id>` y el nombre de la forma de la que viene. `partner_menu/traits.lua` dibuja hasta seis; izquierda y derecha llegan a la página después de Técnicas en el aspecto original y después de Compañero en el compacto, una pestaña después de Cuidados en el moderno |
| `partner.battles` | número | Extra: los combates de este compañero (`battles`, `PartnerView::record.battles`), que cuentan para la evolución |
| `partner.lifetime_hours` | número | Extra: las horas de vida que le quedan (`remainingLifetime`, `PartnerView::lifetimeHoursLeft`); baja una cada hora de juego y con las horas dormidas |
| `partner.evolution.{hours,check_hours}` | números | Extra: el contador de evolución (`evoTimer`, horas desde el último cambio de nivel) y desde cuántas horas mira la evolución su nivel (`Evolution::checkHoursFor`: `check_hours` del ruleset, o el paso Mega); -1 si su forma no evoluciona sola |
| `partner.awake.{wake_hour,wake_minute,sleepy_hour,sleepy_minute}` | números | Extra: a qué hora se despierta y a qué hora le entra sueño hoy (`SleepState`, `wakeUpHour` y `sleepyHour`); el horario se mueve si duerme tarde o pronto |
| `partner.profile.special.<i>` | número | Especialidades de especie (0–6); -1 representa una posición ausente. |
| `partner.profile.type` | número | Tipo original de especie; 0 no dibuja icono. |
| `partner.profile.active` | número | Patrón de actividad de SpeciesCare; -1 cuando falta la fuente. La presentación original toma los rótulos del texto local del disco. |
| `partner.technique.<i>.{empty,name,power,mp,range,effect,boosted}` | booleano, clave, números | Tres equipadas (0–2) y final (3), resueltas del catálogo de combate y de las variantes propias del compañero (también su técnica potenciada); MP ya convertido por sus reglas. Un hueco no presenta cifras ni efecto. |
| `partner.technique.choice.<i>.{name,available,equipped,known,slot,special,power,mp,range,effect,boosted}` | clave, booleanos | 56 celdas de la cuadrícula original; slot resuelve la posición compatible de especie (o -1); boosted marca la técnica potenciada del compañero, cuyo poder y MP ya son los potenciados. Aprendizaje, variantes y selección proceden de sesión; Lua no decide reglas. |
| `partner.technique.can_finish` | booleano | El editor puede terminar si queda una técnica ofensiva equipada; el final no cuenta. |
| `partner_menu.extra_presses` | número | Cuenta las pulsaciones de la acción `extra` con el menú del compañero a la vista; la piel original abre con ella la página de ayuda de técnicas. |
| `bag.slot.<i>.{empty,item,name,description,count,dimmed,usable,icon,icon_rect}` | booleano, número, claves, número, booleanos, textos | Las ranuras que tiene la bolsa, en orden (`inventory.c: renderInventoryTop`); `dimmed` es un objeto que no se usa desde la bolsa (`item_color` 255), que el original pinta de otro color; `usable`, si su `item_color` deja usarlo en ese contexto (`inventory.c: selectOptionMenu`); `icon`, la imagen de su icono con su paleta (`/texture/etcdat/item?palette=N`, de `icon_palette`), e `icon_rect`, su celda de 16 × 16 en ella, `"x y ancho alto"`, 15 de ancho en la última columna (`utils2.c: setItemTexture`; `itemIconOf`, el mismo para toda lista de objetos); los dos vacíos si el objeto no tiene icono. `ui/common/bag_slot.lua` pinta una ranura (icono, nombre, cantidad, clases de tinta) en cualquier documento que liste la bolsa |
| `bag.slot.<i>.item_color` | número | Clasificación del objeto; el aspecto original distingue campo (0), combate (1), ambos (2) y nunca (255) con su tinta. |
| `bag.slot.<i>.discardable` | booleano | Objeto presente, contexto Field y valor droppable aceptado por UseRules; la UI desactiva Drop sin duplicar reglas. |
| `bag.slot.<i>.favorite` | booleano | El objeto es la comida favorita del compañero actual (`bagViewOf` con `ItemCatalog::favoriteFood`); `bag_slot.lua` pone la clase `favorite` (dorado y marca) si la Mejora `favorite_food` está encendida. Lo publican la bolsa del campo y la del combate |
| `bag.money` | número | Los bits |
| `bag.result` | clave | Qué hizo la última orden sobre la bolsa (`partner_menu.bag_result.*`); el juego añade `bag.result_item`, la clave del nombre del objeto |

El juego añade `partner.care_result` (`partner_menu.care_result.praised` o `scolded`).

**Barra del virus proporcional (decisión del responsable de diseño, 2026-10-21).** El original la dibuja con 3 píxeles
por punto de la barra (`game_menu.c: renderDigimonStatsView`: `renderBox(..., virusBar * 3, 6, ...)`); aquí se llena
en proporción a su máximo del ruleset. Es una diferencia solo de aspecto y se queda.

**Nombre largo en la ficha.** La caja del nombre del aspecto original cabe 12 letras. Con el
[contenido oculto](game.md#contenido-oculto) `species_t` tiene 13: `partner_menu/` pone la clase `long` a
`#status-name` y la caja se ensancha (324dp en vez de 294dp) sin llegar a los títulos del perfil. Un nombre de letras
anchas (un apodo en mayúsculas) aún puede ser más ancho que su caja: el texto (`#status-name-text`) se estrecha entonces
al interior de la caja con `common/fit_text.lua`, así nunca pisa «Especial». Un nombre que cabe no se toca.

**Retrato de una forma nueva.** El retrato de la ficha se coloca con la fila de crianza de la especie (`view`), que
`game.cpp` lee de la tabla del disco. Las formas que añaden los parches del ruleset (`species_q`, `species_t`) solo
están en la tabla parcheada, así que para ellas pide `PlaySession::raiseTable` (la del ruleset de la partida, con
`ruleset::loadPatchedRaiseTable`), y lo escala como en el campo (`PlaySession::speciesScale`, el `field_scale` del
parche: `species_t` a 0,6). Un clip que su modelo no tiene juega el 0.

**Combate (decisiones del responsable de diseño, 2026-10-21).** El panel de HP de un enemigo lleva su nombre en el
aspecto moderno; el original no tiene panel y dibuja la barra junto al enemigo (`battle.hp_bars`); el título de la
caja final («Has escapado.» al huir) se queda como desviación de accesibilidad. La bolsa que lanzaba al confirmar la
ranura se retiró el 2026-10-30 (QA-M19): el combate abre la bolsa del campo con su caja de opciones. Están en la tabla de paridad del [página de packages/game/battle](../game/battle.md).

**Alabar y regañar solo en el campo (decisión del responsable de diseño, 2026-10-20/21).** En el original se alaba y
se regaña al compañero en el campo, junto a él (`partner.c: partnerTickPraiseScold`, `tamer.c: tamerTickPraiseScold`),
no desde la ficha. Las entradas del menú del juego (`praise`, `scold`) ya juegan esa escena en el campo
([Felicitar y regañar](game.md#felicitar-y-regañar)). La pestaña del menú del compañero (`partner_praise`,
`partner_scold`) se queda, sin escena; se quitará (TODO en `apps/game/src/partner/menu/PartnerMenu.hpp`).

### Extras de la ficha

Mejora opcional, encendida por defecto. El original no enseña nada de esto aunque lo usa todo: el cansancio para el
estado «cansado», los errores y los combates para la evolución, el horario de sueño para el sueño, la vida restante
para la muerte natural y el contador de evolución para saber cuándo evoluciona. El ajuste `status_extras` (fila
«Extras de la ficha», «Status extras» en inglés, de las opciones del menú de pausa, guardado en los ajustes del
usuario) llega como ajuste de la UI desde `PlaySession`; `partner_menu/extras.lua` (`partner_extras.draw`) pone con él la clase
`status-extras` en `#scrim` y dibuja los valores, que `partnerStatusViewOf` publica siempre. No cambia ninguna regla.
Apagado, la página es la de siempre.

Qué enseña y de dónde sale cada valor (todos son el estado que el motor ya simula; ninguno se calcula para la ficha):

| Valor | Sale de |
|---|---|
| Cansancio, 0–100 | `MoodState::tiredness` (`tiredness`) |
| Felicidad, disciplina y virus con número | Las mismas barras del original (`happiness`, `discipline`, `virusBar`) |
| Errores de cuidado | `EvolutionCounters::careMistakes` (`careMistakes`) |
| Combates | `EvolutionCounters::battles` (`battles`) |
| Horas despierto hoy | `SleepState`: hora de despertar y de sueño (`wakeUpHour`, `sleepyHour`) |
| Vida restante, en horas | `LifeState::remainingLifetime` (`remainingLifetime`) |
| Contador de evolución / horas de la comprobación | `EvolutionCounters::hours` (`evoTimer`) y `Evolution::checkHoursFor` (la `check_hours` del nivel en `rules/original/evolution.yaml`: 6, 24, 72 y 144; nada para un definitivo) |

- **Piel original.** Los errores y los combates van al final de la fila de la edad y el peso, cada uno una cifra en un
  recuadro como los suyos tras su rótulo («Combates», «Errores») en el cian de los rótulos de campo. El campo
  «Active» escribe las horas en que está despierto, de hora a hora («08-20»), en vez de la palabra del patrón, en un
  recuadro propio hundido como los demás campos y centrado (clase `active-hours`); con la opción apagada la palabra
  queda donde la pone el original. El cansancio es una cuarta barra de la condición, con el icono de la necesidad
  «cansado», su palabra corta («Cansado», «Tired») y la tira azul de las barras del original. Las cuatro barras son
  más cortas (84dp; 69dp con los rótulos escritos) y llevan su número en blanco detrás, con «%» en felicidad,
  disciplina y cansancio (`partner_menu.percent.value`). Para que quepan las cuatro, la vida y las barras suben y se
  juntan (filas cada 36dp) y el hueco del modelo es 6dp más bajo. Las horas de vida que le quedan y el contador de
  evolución van en el hueco a la derecha de las barras de ataque, defensa, velocidad y cerebro: un rótulo cian («Le
  quedan», «Evolución») sobre un recuadro con la cifra («353 h»; el contador con las horas de la comprobación y la
  unidad, «5/72 h», `partner_menu.evolution.value`; solo el contador, «5 h», si su nivel no evoluciona solo).
- **Piel moderna.** Los errores y los combates comparten una línea bajo el peso (las líneas del perfil se juntan un
  poco); el cansancio es una cuarta barra de los cuidados, «Cansancio» («Tiredness») con su número, y bajo las barras
  van tres líneas más: «Despierto 08:00-20:00», «Le quedan 353 h» y «Evolución 5/72 h». Felicidad, disciplina y
  cansancio llevan «%»; el virus no. Las dos tarjetas crecen una línea. Con la opción apagada las líneas de combates y
  de horas despierto se esconden (antes se veían sueltas sobre la cabecera).

Unidades y formato (las dos pieles):

| Valor | Original | dwe | Por qué |
|---|---|---|---|
| HP y MP | `game_menu.c`, la vista de estadísticas (versión US): el actual y el máximo como dos cifras sueltas; las versiones japonesa y europea dibujan una barra «/» de 12 px entre ellas | Piel original: «958 / 1053», la barra en su sitio fijo (`.pool-slash`) entre las dos cifras, que caben a 9999 / 9999. Piel moderna: «958 / 1053» en una sola cifra que no parte | La barra existe en el propio original (JP/EU) y deja claro qué es cada cifra |
| Felicidad, disciplina, cansancio | Barras sin número | Número con «%» (`partner_menu.percent.value`) | Disciplina y cansancio van de 0 a 100; la felicidad de -100 a 100, así que puede leerse «-40%» |
| Virus | Barra sin número | Número sin «%» | Es una cuenta de 0 a 16 (`virus_bar_limit`), no un porcentaje |
| Evolución | No se enseña | «horas / horas de la comprobación h» | Las dos cifras son horas: las que lleva en su nivel desde el último cambio y las que su nivel espera para comprobar la evolución; «Le quedan 353 h» usa la misma unidad |

La ruta `route-status-extras.yaml` da al compañero cansancio (dos entrenamientos) y un error de cuidado (el reloj
rápido hasta que se le pasa una comida), abre la ficha con la opción encendida a 1280x720 y 1920x1080, la apaga en el
menú de pausa y la abre otra vez como el original, con `text_fit`; se corre en los dos idiomas y con las dos pieles.
Antes de apagarla abre la ficha con los valores más anchos (HP y MP 9999 / 9999 curados, disciplina 100, contador de
evolución 350) a 1280x720 y 1024x768.
Comprueba también los combates (0) y las horas de la comprobación de evolución del novato (72). Tests: `the status
page's extras carry the tiredness and the care mistakes the original hides` y `the status page's extras carry the
battles, the lifetime, the evolution counter and the waking hours` (`packages/screens/tests/partner_status_view_tests.cpp`),
`the partner view carries the lifetime, the counters and the sleep schedule it lives by`
(`packages/session/tests/SessionPlayTests.cpp`), `a form's check hours are its level's, and an ultimate's are none`
(`packages/game/evolution/tests/report_tests.cpp`) y los ajustes del usuario (`apps/game/tests/core/settings/UserSettingsTests.cpp`).

## Menú del juego (aspecto original)

Paridad con la revisión de menús contra el original (QA-M, 2026-10-30). Estado: **Igual**, **Suposición** o **Hueco**.

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Bolsa en combate | `battle_tick.c: tamerTickBattle` → `inventory.c: addInventoryUI`: la misma bolsa del campo, con la descripción abajo y la caja de opciones (Tirar en gris); Usar cierra las cajas y lanza (`startThrowingItem`), 41 a 45 vblanks después; cancelar la cierra y vuelve al combate, que no se para | `ui/partner_menu` con `partner_menu.context = battle` (sin pestañas, vuelve al combate, no al menú del juego); la caja propia de `ui/battle` («Throw an item», guiones en los huecos) desaparece (QA-M19) | `ui_tests`: "the battle opens the field's bag…", "the field's bag uses an item at once…"; `route-battle-*` | Igual |
| Volver de la bolsa o del compañero al menú del juego | `game_menu.c: tickTriangleMenu` (1372-1379) e `inventory.c: tickInventoryUI` (385-392): al cancelar, el menú vuelve y responde al mando | `partner_menu/main.lua: close_menu` muestra `pause_menu` modal (`ui.show(nombre, true)`); antes quedaba visible sin recibir la navegación (QA-M01) | `ui_tests`: "a menu a script shows modal again takes the navigation back" | Igual |
| La acción menú (Tab) abre el menú del juego en el campo | `game_menu.c: addGameMenu` (1306): el botón del menú del mando | La acción `menu` es Tab en el teclado y el botón norte del mando (antes la tecla de pausa); el norte sigue siendo `alt` en la caja de nombres, que lo lee primero (QA-M03) | `navigation_tests`, `ui_tests`: "the pause menu works with a gamepad alone…" | Igual |
| El menú del juego (Tab, botón norte, botón «Menú» del HUD) no se abre en transiciones (#167) | `tamer.c` (520, el tick del estado de andar): Triángulo abre el menú solo con el jugador en su estado 0 (andar), con `IS_SCRIPT_PAUSED` 1 (ningún guion corriendo), `FADE_PROTECTION` 0 y la caja de diálogo cerrada (`UI_BOX_DATA[0]`). `fade.c`: `fadeToBlack` pone `FADE_PROTECTION` en el primer fotograma del fundido de salida y `renderFadeIn` lo quita al acabar el de entrada, un fotograma después de que el jugador vuelva a andar. `utils2.c: handlePause` (402) no pausa con `FADE_PROTECTION` 1 | `playerMenuShutBy` (`player_menu_gate.hpp`) con `PlaySession::menuShutBy`: fundido (`Field::fadeProtected` o cualquier fundido en pantalla), guion (`heldByScript`, `scriptRunning`), diálogo abierto, combate/escena/pantalla (`busyWith`) o jugador sujeto (`playerFree`). `Ui::setMenuShut` cierra el paso a Tab y al botón norte; `PlayController::pressMenu` se traga `open_menu` del botón del HUD (ratón); Select/Back en el mando (no hay atajo de teclado) tampoco abre el menú y la pausa (P) espera al final del fundido. Medido en dwe (twna01 → room08 andando, Tab cada 4 ticks): ninguna apertura del tick 350 al 430 (fundido de salida, cambio en el 370 y fundido de entrada de 20 fotogramas = 60 ticks); la primera en el 434. Antes se abría en cualquier momento sin modal delante | `game_tests`: "player menu gate: …"; `ui_tests`: "a shut menu does not open …"; `field_tests`: "a map change's fade protects the game …" | Igual; la pausa no copia aún el resto de `handlePause` (en el campo no pausa con el reloj parado: menús, guiones), dwe sigue pausando sobre menús y charlas |
| La acción pausa (P o Pausa) pausa el juego | `utils2.c: handlePause` (402) y `createPauseBox` (443): el botón de pausa del mando alterna `PAUSE_STATE`; caja de -26, -14, 56 × 24 desde el centro (versión US), «Pause» (`main.utils2_pause.0000`), `playSound(0, 3)` al abrir, sin sonido al cerrar; el campo, el combate y los menús se congelan | `PauseBox` (`apps/game/src/pause_box.cpp`) con la acción `pause` (P y Pausa en el teclado, el botón de pausa del mando); el documento `pause_box` encima de todo; el tick del juego y de la UI no corre mientras dura. En la portada, una película o la caja de nombres el botón de pausa del mando hace lo de antes (`menu`) (QA-M02) | `game_tests`: "pause box: …" | Igual |
| Campo oscurecido bajo la caja de pausa | La captura del original (`orig/pause_box.png`) se ve más oscura, pero `pauseFrame` (utils.c:75) solo vuelve a dibujar los objetos; sin medir | El campo se queda como estaba | — | Suposición |
| Letra de los menús | `font.c`, `drawInventoryText` (inventory.c:255): letra de píxeles del disco en todos los textos | `ui/fonts/original_look.yaml`: `default: original` (antes la TTF suave); la piel moderna sigue con Noto Sans (QA-M08) | `bitmap_font_tests`: "…defaults to it" | Igual |
| Borde de las cajas | `renderUIBoxBorder` (ui.c:268): arriba y abajo negro, claro (#90D9FA), negro; a la izquierda negro, oscuro (#4A9FC5), claro y una línea negra interior; a la derecha la línea negra interior, claro, oscuro, negro; esquinas de 4 × 4 | Decorador `original-box` (`packages/engine/ui_rmlui/src/original_box.cpp`) con esas 14 líneas en todas las cajas de la piel original (menús, bolsa, pausa, textos, combate, ranuras, HUD) y la clase `.original-box` en `theme.rcss` (QA-M09) | `original_box_tests`: "the original box's border has renderUIBoxBorder's lines"; `ShippedSkinFilesTests`: "no shipped skin paints a box's fill over its original-box border" (el relleno va al final de la lista: RmlUi pinta encima el primer decorador, y un degradado delante tapaba el borde de la portada, el idioma, las ranuras y el diálogo) | Igual |
| Las cajas se abren y se cierran con un contorno | `createAnimatedUIBox` / `renderUIBoxAnim` (ui.c:216/324): contorno gris de 1 px (#808080) que crece en 5 fotogramas (borde a frame/4) desde el jugador, la casilla o el cursor; al cerrar 4..0. Medido: 20 fotogramas por segundo (3 vblanks), menú 0..4 en los vblanks 22362..22374; menú → bolsa: el menú se cierra (4..0, 22383..22392) y la bolsa se abre (0 en 22396), unos 10 fotogramas | `ui/common/original_box.lua`: `open`/`close` con el mismo cálculo a 20 por segundo; el menú y la bolsa desde el jugador, la descripción y las opciones desde la casilla; la caja no recibe mandos mientras dura (QA-M05) | Rutas `qa-box` (capturas en `_work/routes-e2/menus-qa/m05-*`) | Igual |
| Sonidos de abrir y cerrar cajas | `ui.c:222` `playSound(0, 0)` al crear y `ui.c:335` `playSound(0, 1)` en el primer fotograma de cierre | `ui_sounds.yaml`: `box_open` (ss 0) y `box_close` (ss 1), que suenan con `ui.cue` al empezar la animación (QA-M06) | `ui_tests`: "a script sounds the original boxes…" | Igual |
| Icono de cada objeto en la bolsa | `renderInventoryTop` (inventory.c:590) con `renderItemSprite` y `setItemTexture` (utils2.c:269/288): 16 × 16 de ETCDAT/ITEM.TIM, la celda del número del objeto en filas de 16 (la que empieza en 0xF0, 15 de ancho), con su paleta (`ITEM_CLUT_DATA`); en x+10 (x+154 a la derecha) e y+8+fila×18 de la caja: 3 px dentro del cursor y 1 px por debajo de su borde (medido en `field_item_bag_1item`: icono en 18, 17 con el cursor en 15, 16). Siempre a color 0x80: un objeto que no se usa no atenúa el icono, solo su nombre (TEXT_COLORS 8). Una ranura vacía no pinta nada | `itemIconOf` (`bag_view.cpp`) publica `bag.slot.<i>.icon` e `icon_rect`; `ui/common/bag_slot.lua` los pinta (también para la bolsa del combate); `.slot-icon` de 48dp a 9dp y 3dp del borde exterior de la ranura: medido +3, +1 px y 16 px. La QA no vio iconos porque usó un contenido extraído antes de `icon_palette` (`content-f8-s2-4a`); con una extracción nueva salen (QA-M07) | `screens_tests`: "an item's icon is its cell of the items' image…"; ruta `bag-icons` (`_work/routes-e2/menus-qa/bag/`) | Igual |
| Descripción al mover un objeto | `renderInventoryBottom` (inventory.c:634): en todos los estados, también al mover (estado 4, que solo añade el contorno rojo 0x5D4AF1 de `renderInventoryTop`, inventory.c:607), pinta la descripción del objeto bajo el cursor con TEXT_COLORS 9; sobre una ranura vacía no pinta nada | `partner_menu/slots.lua: draw_description` con `bag_slot.description`: en la piel original la descripción de la ranura enfocada mientras se mueve un objeto; antes «Where to put …?», que el original no tiene. La piel moderna conserva la pregunta (QA-M17) | `ui_tests`: "the original bag describes the slot under the cursor, also while an item moves"; ruta `bag-icons` (capturas `move-*`) | Igual |
| Cursor de la caja de opciones y ranura bajo ella | `renderItemOption` (inventory.c:721) y `getItemOptionColor` (209): las cuatro opciones en TEXT_COLORS 9 (0x6E; medido #B5B5B5) o 0xA si no se pueden usar (0x46), la elegida igual, sobre el cursor de `renderSelectionCursor`: borde #B0B0B0 / #101010 y relleno gris a media opacidad (medido #525A63 sobre la caja #293942). La ranura de la que salen sigue con su cursor (`renderInventoryTop` lo pinta siempre). La descripción, TEXT_COLORS 9 (medido #B5B5B5) | Relleno del cursor `#80808080` en las opciones, el orden y la confirmación (antes gris opaco #808080, que apagaba el texto; medido ahora #565C60); clase `.picked` en la ranura con las cajas abiertas; tinta de opciones y descripción #B2B2B2 (medida 178, igual que antes con la letra de píxeles) (QA-M18) | `ui_tests`: "the original bag describes…" (`picked`); ruta `bag-icons` (captura `options`) | Igual |
| Descripción de una ranura vacía | `renderInventoryBottom` (inventory.c:636) no pinta nada si la ranura está vacía; las opciones salen con Use y Drop en 0xA (`getItemOptionColor`) | Caja de descripción vacía (`bag_slot.description` da "" para una ranura vacía); Use y Drop `.unavailable` (QA-M24) | `ui_tests`: "the original bag describes…"; ruta `bag-icons` (captura `empty-slot`) | Igual |
| Cursor de la bolsa | `inventory.c: tickInventoryTop`: arriba y abajo de dos en dos dentro de la bolsa, izquierda y derecha dentro de la fila, sin dar la vuelta; las filas se desplazan con el cursor; arriba y abajo se repiten tras 11 fotogramas pulsados (`isInventoryButtonPressed`) | `partner_menu/main.lua: on_action` (piel original) con `focus_slot`; la repetición es la del motor | `ui_tests`: "the original bag describes…" | Igual |
| Caja de opciones, de orden y de tirar | `createItemOption` (cursor en Usar), `tickItemOption` y `tickSortOption` con `tickInventoryOptionSelector` (se paran en los extremos), `createSortOption` (Battle, Raise, Basic; cursor en Battle), `createDropItemConfirmBox` («Are you sure?», cursor en No) y `tickDropItemConfirmBox` (izquierda y derecha entre Yes y No, sin dar la vuelta). Medido el 2026-11-04 (`15_item_option_box`): `ITEM_MENU_SELECTED` 0 al abrir, 0 tras arriba y 3 tras cuatro abajo; `SORT_SELECTED` 0; `DROP_ITEM_SELECTED_OPTION` 1 al abrir y 0 tras dos izquierdas | `partner_menu/slots.lua: step_box` (la piel moderna da la vuelta), `choose_option`, el bloque `confirm-box` de `on_action` | `ui_tests`: "the original bag's boxes stop at their ends…" | Igual |
| Ordenar deja el cursor donde estaba | `selectSorting`: `sortItems` y las dos cajas se cierran (`tickInventoryUI`, casos 11 a 13); `INVENTORY_POINTER` no cambia. Medido: con el cursor en el hueco 3, Battle ordenó Small Recovery, S.Def.disk y Meat en 0 a 2 y el cursor siguió en el 3 (vacío, sin descripción) | `partner_menu/main.lua: choose_sort` enfoca el hueco del que se abrieron las opciones; antes volvía al hueco 0 | `ui_tests`: "the original bag's boxes stop at their ends…" | Igual |
| Mover un objeto | `selectOptionMenu` (Move: estado 4 y `ITEM_MOVE_SOURCE`), `selectRegularInventory` y `moveItem`: confirmar en cualquier hueco intercambia los dos y el cursor se queda en el destino; la descripción sigue al cursor (`updateItemDescription`). Medido: de 0 a 2, Meat 3 y Small Recovery 2 cambiaron de hueco y el cursor quedó en 2 | `partner_menu/main.lua: pick_slot` manda `bag_move`; `moveSlot` | `bag_tests`: "moving swaps…"; `ui_tests`: "the original bag describes…" | Igual |
| Tirar un objeto | `selectDropItem`: Yes tira (`removeItem` con la cantidad del hueco) cuando las cajas se cierran; No cierra solo la pregunta y vuelve a las opciones (caso 0xF) | `partner_menu/main.lua: confirm_drop`; `discardSlot` ([inventory](../game/inventory.md)) | `ui_tests`: "the original bag's boxes stop at their ends…"; `bag_tests`: "discarding a slot takes…" | Igual |
| La bolsa empieza sin cajas | `initializeInventoryUI` (`INVENTORY_ACTION` 0) al empezar la partida | `partner_menu/main.lua: on_show` limpia cajas y movimiento cada vez que se abre | — | Igual |
| Cambiar entre Estado y Técnicas | `game_menu.c: tickDigimonMenu` (1714-1733): derecha e izquierda cambian de página dentro de la misma caja, con `playSound(0, 2)`; cancelar la cierra (`TRIANGLE_MENU_STATE` 4) | `partner_menu/main.lua: on_show` (`reopen_pages`) abre la caja de todas las páginas antes de hacer crecer la de inicio: antes, cerrar el menú desde Técnicas dejaba esa página encogida (`box-closed`) y al volver a ella solo se veían las pestañas, también en la piel moderna. El retrato del compañero no recibe el ratón (`pointer-events: none` en la hoja moderna, que la original hereda): su imagen sube sobre las pestañas y en la piel moderna tapaba el clic en Técnicas, Objetos y Cuidados desde Estado | `ui_tests`: "the partner menu's pages stay shown however often the tabs switch and it reopens" | Igual |
| Objeto en la mano | `item.c` vacía el objeto de la mano del jugador (a 0xFF) cuando el compañero come o rechaza el objeto y cuando el lanzado llega; `initializeDroppedItems` vacía los 11 objetos del suelo al empezar | `FeedScene::finish`, `BattleScreen::tickThrow` y `endThrow`; `FieldItems` empieza vacío (`clear`) | — | Igual |
| Menú del juego: cursor y cierre | `game_menu.c: tickGameMenu`: filas de tres; izquierda y derecha dan la vuelta a toda la lista; arriba y abajo cambian de fila y dan la vuelta a la última fila que tiene esa columna; Sleep se habilita con sueño; cancelar llama a `closeTriangleMenu` (la caja se encoge hacia el jugador), devuelve al jugador a su estado normal y llama a `startGameTime` | `pause_menu/main.lua: on_action` (piel original) y `close_menu`; Tab también lo cierra | `navigation_tests` | Igual |
| Elegir técnicas | `getEquippedSlot` (44 y 48, 55 y 57 cuentan como una) y `equipMove`: confirmar en una técnica equipada la quita; si no, va al primer hueco libre si el compañero la sabe y su especie la tiene, y con los tres ocupados suena el error. Medido el 2026-11-04 (`03_partner_status`): Spit Fire en el hueco 0 (`EQUIPPED_MOVES` 2, técnica base 46); confirmar la quitó (255, 255) y confirmar otra vez la volvió a poner en el 0 (2, 46); una técnica que no sabe no cambió nada | `partner_moves.cpp: toggleTechnique` | `BattleAdapterMovesTests` | Igual |
| Cajas hundidas, líneas y panel de la técnica | `renderInsetBox` (líneas #020202 arriba e izquierda, #6987A0 abajo y derecha, relleno #354B5C), `renderSeparatorLines` (cada línea con su `UI_LINES_BORDER_COLOR`) y la función que dibuja la técnica elegida (el panel a la derecha con el cursor en las tres primeras columnas, a la izquierda en las demás) | `.player-inset` y los `separator-*` de la piel original; `#tech-info` con `info-right` (`draw_tech_info`): la caja del nombre y la de datos colgada de su borde inferior, con los bordes sobre las líneas del original; un nombre largo se estrecha en una línea (`common/fit_text.lua`) | `SkinPartnerMenuTests`; `w98-classic-ui/pair-3-picker-*.png` | Igual |
| Punto del jugador en pantalla | `getEntityScreenPos` (hueso 1) | `publishPlayerPoint` en `field/camera/FieldCamera.cpp` publica `field.player_x/y`; la altura de la cintura (120 unidades) es una estimación | — | Suposición |
| Pestañas de la ficha del jugador | `tickPlayerMenu` (game_menu.c:1860): izquierda y derecha pasan entre Player, Chart, Med. y Card siempre | Las cuatro pestañas se alcanzan siempre, en ese orden; sin la tabla de evoluciones (`data/evolution_chart`, que `dwx extract` saca; las extracciones anteriores no la tienen) Chart sale con la tabla vacía en vez de saltarse. Antes Med. dependía de un ajuste que el juego no publicaba, Card estaba desactivada y Chart se saltaba (QA-M04) | Rutas `pl-tabs` y `pl-held` (`_work/routes-e2/menus-qa/player`) | Igual |
| Pestaña Ciudad | No existe: el original no enseña quién vive en la ciudad; solo suma la prosperidad en `main.c: recalculatePPandArena` (3902) | Quinta pestaña tras Card (ver [Pestaña Ciudad](#pestaña-ciudad-mejora-de-dwe)); las cinco se reparten el ancho de la caja, cada una tan ancha como su palabra más un margen, para que quepan las palabras enteras («Jugador», «Cartas», «Medals»); solo «Medallas» no cabe y se queda en «Med.», como el original | `route-city-tab`; `cityResidents`, `cityTab`, `CityAdapter::residents` | Mejora documentada |
| Criados y medallas | `renderPlayerInfoView` (2976): `raisedCount` del domador (1 en partida nueva, `main_menu.c:4939`; +1 por renacimiento hasta 99, `partner_impl.c:803`) y las medallas `hasMedal(0..17)` (disparadores 0x16c + n) | `TamerState::raised` (sección `tamer`, clave `raised`, 1 si falta) y `StoryPlayerRecord::medalCount`, publicados como `player.raised` y `player.medals`; antes solo los ponía la demo de la UI (QA-M04) | `SessionPartnerLifeTests`: "the player counts the first partner raised…"; `story_adapter_tests`: "the player page counts the medals…" | Igual |
| Lista de cartas | `renderCardsView` (3750): «Card List», 11 × 6 casillas de 18 × 18 (`renderBorderBox`: #BEBEBE arriba e izquierda, #3C3C3C abajo y derecha, relleno #696969), cursor de 24 × 20 al confirmar (Enter), que se mueve sin dar la vuelta; en la casilla de una carta que se tiene (`getCardAmount`), su icono de 16 × 16 de `SBOY` en ((n % 8) × 32, (n / 8) × 16) con la paleta `CARD_SPRITE_CLUT[n]` (0x80123E28, 66 bytes) | `#player-cards-view` en `pause_menu` con esas medidas; el juego publica `player.cards.copies` (las copias de las 66 cartas) y `player.card.<n>.palette`, que `dwx extract` saca como `icon_palette` en `data/cards` (las extracciones anteriores no lo tienen y usan la paleta 0). `dwe-game` no cargaba la tabla de cartas (`createGameSystems` con tablas vacías), así que el jugador nunca tenía cartas; ahora la carga del disco | `card_table_tests`, `exe_tables_tests`, `tables_yaml_tests`, `game_systems_tests`: "the game's systems read the cards from the packs…"; ruta `pl-held` | Igual |
| Abrir una carta | `tickPlayerMenu` (2070-2088): confirmar en una carta con copias (`playSound(0, 3)`) abre dos cajas animadas desde la casilla: la imagen (`renderCardImage`, -75, -84, 150 × 180, caja -75, -83) y el número de copias (`renderCardCount`, caja 74, 69, 54 × 24); cancelar las cierra. Medido en el original: imagen de x 85 a 235 e y 36 a 216, caja del número de y 189 a 213 (la captura del original está estirada 16/15 en vertical) | `#card-detail` (imagen `/card/NNN`) y `#card-count-box` en `pause_menu` con esas medidas y `original_box.open` desde el centro de la casilla; en una casilla vacía confirmar no hace nada. Las dos cajas se animan una tras otra; el original las anima a la vez | Ruta `pl-held` (capturas 08 a 12) | Igual |
| Objetos del jugador | `renderPlayerInfoView` (3028-3042): con los disparadores 45 a 48 (las dos cañas y los otros dos objetos), un icono de 16 × 16 de `SYSTEM_W` (u 176, 192, 224 y 208, v 32, paleta 7) en x 52 + 21 × i, y 55; las casillas están a 20 píxeles, así que cada icono se corre un píxel más | Sprites `player-item-0..3` en la piel original (sobre la `system_w` ampliada, por eso no van con `rect`), mostrados según `player.items.held` (`StoryPlayerRecord::hasPlayerItem`) | `story_adapter_tests`: "the player page shows the medals and the item boxes…"; ruta `pl-held` | Igual |
| Tabla de medallas | `renderMedalView` (3664): 15 medallas (5 × 3); la que no se tiene (`hasMedal`, disparador 0x16c + n) lleva encima la sombra oscura (`sboy` 240, 200); al confirmar, el cursor va a la medalla 0, y con la medalla del cursor en su poder salen su nombre y sus tres líneas | `player.medals.held` (15 valores) pone la clase `held`; `player.medal.<n>.name` y `.line.<j>` vienen de `data/medals` (`MedalTable`). La medalla en 3D del cuadro de la derecha (`renderDigiviceMedals`, `initializeMedalModel`, `activateMedalTexture`): `ETCNA/MEDAL.TMD` con la cara de la medalla elegida copiada de su hoja (24 × 32, nueve por fila junto al hueco de la cara), girando 0x64 por fotograma sobre su eje y, vista desde `MEDAL_VIEW` ((-1050, 220, -10000), proyección 0x400); el juego la dibuja en `runtime/medal-figure` (`MedalFigure`) mientras la celda elegida y en su poder lleva la clase `showing` | `medal_table_tests`, `story_adapter_tests`, `medal_sheet_tests`; ruta `pl-held` (capturas 03 a 06) | Igual; Suposición: el giro a 20 fotogramas por segundo y la luz de los retratos del menú, sin medir en el original |
| Pestañas inactivas de la ficha | `renderMenuTab` (2960) dibuja la pestaña no elegida con `renderRectPolyFT4` bandera 1: color 0x32 sobre 0x80, la textura oscurecida, no transparente. Medido: (132, 239, 255) la elegida, (49, 90, 99) las otras | `image-color: #646464` en las pestañas no elegidas de `pause_menu` y `partner_menu` (antes `opacity` 0,25 y 0,45, casi invisibles sobre el campo) (QA-M12) | Rutas `pl-tabs` y `pl-held` | Igual |
| Indicaciones de teclas en las páginas de técnicas y del jugador | `drawMoveViewHelpStrings` (game_menu.c:3318) y las páginas Chart, Med. y Card: botones del mando en azul y verde con «Change Techniques», «Select» y «Cancel» | Cada indicación nombra la tecla del dispositivo en uso con `ui.prompt`: Enter y Ctrl con teclado, el botón del mando solo cuando juega un mando, en los colores del original; las de Chart, Med. y Card terminan en el borde derecho del panel porque el nombre de una tecla es más ancho que un glifo (QA-M10) | Rutas `qa-tech` y `qa-player` | Mejora documentada |
| Encabezado «Techs» y caja de ayuda al cambiar técnicas | `renderDigimonMovesView` (2577) y `MOVES_VIEW_HELP_LINES`: «Techs» donde estaba «Final»; caja de x -142 a -80 e y 26 a 93 con líneas negra, clara (148, 222, 255 medido) y negra, «Tech» y «help», la flecha (`system_w` 128, 12) y el botón que abre la página de ayuda (`MENU_STATE` 7) | `#techs-heading` y `#tech-help` en `partner_menu` con esas medidas; el botón es la tecla de la acción `extra` (Q con teclado). Las líneas claras de la página Tech pasan de #6987A0 a #94DEFF, el color medido, y la página lleva el borde `original-box` como la de Status | Ruta `qa-tech` (`_work/routes-e2/menus-qa/tech/`) | Igual |
| Página de ayuda de técnicas | `tickDigimonMenu` y `renderDigimonMovesView` (`MENU_STATE` 7 a 9, rama US): el botón cuadrado la abre con `playSound(0, 3)`; «Technique Select Help» en (-142, -82), dos líneas con viñeta (`system_w` 180, 12, paleta 4): «Select - choose [fuego] to select tech» y «Cancel - ✕ deselects tech [rojo]»; separador en y -4; leyenda en x -120 (Current, Mastered, Unmastered, Unusable dos veces, Selected con el cursor en -123, 80); solo cancelar responde y vuelve al cambio | `#tech-help-page` en `partner_menu` con esas medidas; el juego cuenta las pulsaciones de `extra` en `partner_menu.extra_presses` y el script abre la página con `ui.cue("confirm")`; Ctrl la cierra. La ✕ es la tecla de confirmar del dispositivo en uso (Enter con teclado) | `SkinPartnerMenuTests`: "the original skin's Tech page: no Final range, the help page…"; ruta `qa-tech` | Igual |
| Casillas de la cuadrícula de técnicas | `renderDigimonMovesView`: cada casilla es una caja sustractiva de 0x68, negra sobre el panel (0, 0, 0 medido); las aprendibles (0x4E, 0x60, 0x6E); la equipada, rojo (200, 0, 40) al 50 % sobre el pictograma (173, 74, 90 medido); una técnica conocida que el compañero no puede usar deja el pictograma bajo la caja sustractiva | La base pasa de gris #686868 a negro; `.tech-cell-shade` pone encima el rojo al 50 % de la equipada o el negro al 55 % de la conocida que no puede usar | Ruta `qa-tech` | Igual |
| Alcance de la técnica final | `renderDigimonMovesView`: la fila Final nunca muestra alcance; medido escribiendo `MOVE_DATA[59].range` a 1 y 3 (sigue en blanco) mientras el de la fila Techset cambia (captura `orig-final-range-written-3.png`) | `logic.lua: draw_tech` deja vacío el alcance de la fila 3 con la piel original; antes mostraba «L» (QA-M11) | `SkinPartnerMenuTests`: "the original skin's Tech page…" | Igual |
| Nombres de los parámetros del compañero | `renderDigimonStatsView` (2402): HP, MP, Off y Def con la letra a tamaño completo en el color 3 (255, 247, 115 medido); SPEED y BRAINS son dibujos en versalitas de `system_w` (212, 70) y (212, 82), 36 × 12, paleta 4 | `#status-parameters .label` a 36 dp en #FFF371; `#stat-2-label` y `#stat-3-label` con los sprites `status-speed-name` y `status-brains-name`; el icono de BRAINS mide 10 de ancho, sin el «]» que asomaba (QA-M13) | `SkinPartnerMenuTests`: "the original skin's Tech page…" | Igual |
| Entrada Dormir sin sueño (QA-M15) | `addGameMenu` (game_menu.c:1319): sin `PARTNER_PARA.condition & 1` la entrada 6 queda `disabled` = 1, y `renderGameMenu` la dibuja con `renderRectPolyFT4` bandera 1 (color 0x32 sobre 0x80). Medido en `02_menu_main`: `condition` 0, `MENU_OPTIONS[6].disabled` 1, el icono y el rótulo de Sleep sin ningún píxel claro (suma RGB < 250) frente a Scold (206, 214, 214). La captura de la revisión era de un compañero con sueño | La entrada sale oscurecida cuando el compañero no tiene sueño; sin cambios | Captura `menu-shot` | Igual |
| Cifras de la fecha en la cabecera (QA-M16) | `renderDateDigits` (game_menu.c:1481): cifras de 8 × 12 de FI_INFO con la CLUT 0x7f10 (fila 508, paleta 12: blanco 0x739C con borde 0x25B4); alineadas a la izquierda y 9 píxeles entre cifras. Medido: con «Year 1 Day 12» el 1 del año empieza en x 138 y las del día en 200 y 209 | Paleta 12 (antes la 4, que pintaba el borde de negro y dejaba la cifra como una plantilla); recorte sin la primera columna de la celda, que trae píxeles de la cifra vecina; el día empieza a 312dp (x 200) | Capturas `menu-shot` contra `02_menu_main` con `DAY` = 11 | Igual |
| Barra de la selección del cuadro de diálogo (QA-M21) | `scriptShowSelection` (script_textbox.c:1017): `cursorWidth` = la línea más larga que escribe `showTextbox` (sin el nombre del que habla) × 12 + 2, como mucho 240; `renderDialogueSelectionCursor` la dibuja en x − 1 y 2 píxeles sobre la fila (US), 13 de alto bajo la línea clara. Medido en el letrero del gimnasio (`guide_gym_sign_menu`): `cursorWidth` 86 («Explain», 7), la barra de x 34 a 119 y de y 181 a 194 | `story_textbox.cursor_columns` (`longestRow`) y la barra `.bar` de cada fila: el mismo ancho para todas las opciones, misma posición y alto; sin línea bajo el nombre. Las preguntas de la partida nueva no la publican y siguen con la barra bajo las palabras | `story_text_rows_tests.cpp`; captura `qa-gym` | Igual |
| Nombre del que habla cuando varios NPC del mapa tienen su número de guion | `getSpeakerName` (script_value.c:60): `ENTITY_TABLE[scriptIdToEntityId(id)]->type`, la especie del NPC que está en el mapa con ese número. La tienda de objetos de la ciudad (room06) tiene un registro por tendero, todos con el número 5, y la cabecera pone el de la variable 25 | `StoryPageText::speakerName` toma el registro del NPC puesto en el mapa (`FieldNpcs::recordOf`) y, si no hay ninguno, el primer registro del mapa con ese número; antes tomaba siempre el primero y `species_ai` salía con el nombre de otro tendero | «a script id names the spawned NPC's record…» (`NpcTests.cpp`); `route-stage4-monochromon-city.yaml` (la fila del nombre dice `species_ai`) | Igual |
| Sitio de la caja del menú y del cuadro de diálogo | `tickTriangleMenu` (game_menu.c:1336): `createMenuBox(0, -66, -80, 132, 110)` desde el centro, x 94 a 226 e y 40 a 150; `setupDialogueBox` (script_textbox.c:923): (-130, 42), 262 × 59, x 30 a 292 e y 162 a 221. Medido el 2026-10-31 (`02_menu_main`, `e1-cp09`): la línea clara de arriba del menú en la y 35 de la captura y la de abajo en la 150; la del diálogo en 166 y 226, x 32 y 289. La captura estira 224 líneas a 240 (y del juego = (y de captura) × 14 / 15 + 8): 41, 148, 163 y 219, justo las del decomp; por eso en la captura el menú parece 6 píxeles más arriba y el diálogo 4 más abajo | La caja del menú en 120dp (y 40) y el diálogo en 486dp (y 162), como el decomp; el diálogo estaba 1 píxel a la izquierda (centrado: x 29) y ahora empieza en x 30 (`margin-left: -390dp`) | Capturas a 1280x720 de `route-gamepad` (menú: líneas claras en y 123 y 444, x 448 y 829) y del diálogo de la llegada (y 489 y 657, x 256 y 1027 tras el cambio) | Igual |
| Modelo del compañero en la página de estado | la vista de estadísticas (game_menu.c:2403) y `renderDigiviceEntity` (3953): `startAnimation(entity, 0)` en cada fotograma, el modelo quieto en su primer fotograma de reposo, junto a la caja de condición | Mejora: el modelo tiene su propio hueco (`#partner-portrait-clip`, sin tapar corazones ni barras) y hace el gesto de su primera necesidad con el orden del campo (`conditionAnimation`): enfermo o herido (dolor), baño, hambre, cansancio, sueño, enfado; sin necesidades, su reposo. El humor no lo cambia (`partner::statusAnimation`, `PartnerPortrait::play`) | `field_animation_tests.cpp` («the status page's model shows its first need, else stands»); capturas con y sin baño | Mejora |
| Cifras de la página de estado | `renderNumber` (utils.c:217): alineadas a la derecha en columnas fijas de n cifras (8 píxeles por cifra en la versión US); barras de HP y MP sobre 9999 y las demás sobre 999 (game_menu.c, la barra de cada estadística) | Valores alineados a la derecha en columnas fijas en las dos pieles; la escala de las barras no cambia (por eso salen casi vacías con valores bajos, como en el original) | autotest `text_fit` a 1280 × 720, 1920 × 1080 y 1024 × 768 | Igual |
| Rótulos de la página de estado y de técnicas en otros idiomas | Los rótulos son dibujos en inglés (Name, Species, Age, Weight, SPECIAL, TYPE, ACTIVE, Happiness, Discipline, Virus, Power, MP, Range, Effect, las categorías de técnicas) en sus colores (#18FF10, #FFDE00, #FF39E7 en Special, Type y Active) | En inglés se quedan los dibujos; en otro idioma (`#scrim.status-text`) se esconden y salen las claves `partner_menu.profile.{special,type,active}`, `partner_menu.tech.data` y `partner_menu.tech.category.<n>` con los mismos colores, en palabra completa y mayúscula inicial | autotest es y en, piel original y moderna | Igual |
| Patrón de actividad («día») | El rótulo de actividad del disco tiene las palabras en columnas fijas de caracteres | `partner_menu/status.lua: activity_text` corta el rótulo por caracteres UTF-8, no por bytes; antes la palabra con tilde («día») salía vacía en español | autotest es | Igual |
| Página de estado en la piel moderna | — (solo dwe) | Modelo a la izquierda en su caja y nombre, especie, edad, peso y condición a su lado; antes las pestañas y las indicaciones salían 20 dp fuera de la ventana a 1280 × 720. Queda el minimapa del HUD, que se cruza con el menú a 1920 × 1080 y 1024 × 768 (también en main) | autotest piel moderna | Mejora |

### Pestaña Ciudad (mejora de dwe)

Mejora sin opción (decisión del coordinador, 2026-10-31): una pestaña más en la ficha del jugador que no cambia ninguna
regla. Enseña quién vive ya en la ciudad y quién falta, con los puntos de prosperidad de cada uno.

- **Quién puede vivir en la ciudad.** Las especies que cuenta `recalculatePPandArena` con las reglas de la sección
  `city` del ruleset (`rules/original/city.yaml`): de la 3 a la 58 con nivel de novato o más en la tabla de especies, 50 en
  el original. Cada una está en la ciudad si su disparador 200 + especie está puesto. Suma su nivel menos 2 (novato 1,
  campeón 2, definitivo 3), y `species_ar`, `species_p` y `species_be` suman 1: entre las 50, 100 puntos. Ninguna lista propia:
  `packages/game/story: cityResidents` recorre las reglas y `CityAdapter::residents` la sirve.
- **Cabecera.** «Prosperidad» con el valor de la variable 1 tal como la leen los scripts (la que se rehace al cargar y
  al guardar) y «Residentes N/M»: las que se han unido y el total.
- **Cuadrícula.** Una casilla por especie, 12 por fila en los dos aspectos, agrupadas por nivel y por número dentro de
  cada grupo, con el color de su columna en la tabla de evoluciones: novatos en azul, campeones en verde y definitivos
  en marrón. El icono es el de 16 × 16 de la tabla de evoluciones (`data/evolution_chart`, `SBOY` con su paleta), del
  contenido que extrae el jugador, a escala entera para que llene la caja: 4 veces en el aspecto original (64dp) y 3
  en el moderno. Las que faltan salen como silueta gris claro: el mismo icono con el tono gris del motor
  (`&tone=grey`, [ui](../engine/ui.md)), que conserva la forma y el sombreado sobre el color de la casilla (sin
  imágenes nuevas).
- **Cursor y pie.** En el aspecto original, izquierda y derecha cambian de pestaña y Enter pone en la primera casilla
  un marco amarillo, que las flechas mueven sin dar la vuelta; Ctrl lo quita. En el aspecto moderno, la
  entrada «Ciudad» de la página del jugador abre la vista con el cursor puesto, y Ctrl vuelve. Con el ratón, un clic en
  una casilla la elige. Abajo salen el nombre de la casilla elegida (también las que faltan) y sus puntos («+2»).
- **Coste.** El juego publica las listas (`player.city.*`) una vez al abrir el menú de pausa (mientras está abierto
  nadie se une); la pestaña solo se redibuja cuando cambian, y un paso del cursor toca dos casillas y el pie.


### Pestaña de ventajas (ventajas por nivel del jugador)

Solo aparece cuando el conjunto de reglas tiene una sección `tamer_perks` ([conjuntos de
reglas](../../architecture/rulesets.md)); sin ella la hoja del jugador queda como antes. Una cabecera con el nivel del
jugador y luego los diez niveles, cada uno con las ventajas que da en frases hechas con el ajuste y su número
(`pause_menu.perk.<ajuste>` con `{value}` y `{signed}`, en todos los idiomas; un ajuste que un paquete añada después
sale como su clave) o «Sin ventaja». Los niveles alcanzados salen a todo color, el actual enmarcado y el resto
atenuado. Las apariencias original, pixel y devvago añaden una pestaña tras Ciudad a la que llegan las flechas (o Q/E
con las pestañas mínimas); la moderna añade una entrada «Ventajas» en la página del jugador que abre la vista, y Ctrl
vuelve. El juego publica `player.perks.on` y las ventajas de cada nivel como pares `clave=valor`
(`player.perks.level.<n>`, `packages/screens/src/PlayerPerksView.hpp`) una vez al abrir el menú de pausa.

## Guardián de objetos

El guardián de objetos de la ciudad (room02, script 171, sección 0x51 → `call_routine(11)` →
`shop/script_menu.c: tickItemKeeper`). La sesión (`session::ItemKeeper`, sección `item_keeper` del ruleset) guarda lo
que el jugador deja, hasta 99 de cada objeto, y lo escribe en la partida; la pantalla `item_keeper` del juego
(`apps/game: ItemKeeperScreen`) pregunta, enseña las dos ventanas y despide. Medido con el original en el mostrador
(capturas `orig/bank/keeper-open.png`, `keeper-row4.png`, `keeper-moved-one.png`).

En el teclado, Escape sale de la visita igual que cancelar (mejora del motor: antes no hacía nada ahí, y quien no conocía Retroceso no podía salir).

| Ajuste | Valor | Qué es |
|---|---|---|
| `item_keeper.phase` | texto | `ask`, `choice`, `windows`, `description`, `farewell` o `closed` |
| `item_keeper.{speaker,line_key,choices_key,description_key}` | claves | El nombre del guardián, lo que dice (MAPHEAD 1237, líneas 0 y 2), el «Sí/No» (línea 1) y la descripción del objeto |
| `item_keeper.{choice,side}` | números | La respuesta marcada (0 sí, 1 no) y la ventana en la que trabaja el jugador (0 lo guardado, 1 la bolsa) |
| `item_keeper.{kept,bag}.{total,top,cursor}` | números | Las filas de cada lista, la primera que se ve y la del cursor entre las cinco visibles |
| `item_keeper.{kept,bag}.<i>.{name,count,movable,icon,icon_rect}` | clave, número, booleano, números | Las cinco filas que se ven; una fila que no puede pasar al otro lado se pinta en rojo (color 3); el icono solo se dibuja con `shop_extras` |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Pregunta, sí o no y despedida | `tickItemKeeper` (script_menu.c:892): líneas 0, 1 y 2 de la sección 1237 de MAPHEAD | `ItemKeeperScreen`: `ask`, `choice`, `farewell` con las mismas líneas | Ruta `bank` (room02) | Igual |
| Ventanas «Keeping» e «In hand» | `createItemKeepWindow`: cajas de x 8 a 155 y de 160 a 307, y 15 a 150; barra azul en la activa, rótulos MENU y COUNT de SYSTEM_W, cinco filas cada 19,25 px, barra de desplazamiento de x 144 a 151 | `item_keeper/structure.rcss` y la piel original con esas medidas; los títulos son textos del paquete (el original los lleva en el ejecutable) | Ruta `bank` | Igual |
| Listas | `itemKeeperFillItemList`: lo guardado por número de objeto; la bolsa, una fila por hueco; una fila no se mueve sin hueco o pila libre en la bolsa, o con 99 guardados | `KeeperStore::keptRows` y `bagRows` | `itemKeeperFillItemList: a row that has nowhere to go cannot move` | Igual |
| Pasar uno (Enter o Espacio) | `keeperMoveOne` | `KeeperStore::move(…, One)` | `keeperMoveOne moves one item each way…` | Igual |
| Pasar diez (E, el botón norte del mando) | `keeperMoveTen`: hacen falta 10 y que el otro lado tenga menos de 90 | `KeeperStore::move(…, Ten)` | `keeperMoveTen needs ten to move…` | Igual |
| Pasar la pila (Q, el botón oeste del mando) | `keeperMoveStack`: lo que quepa hasta 99 | `KeeperStore::move(…, Stack)` | `keeperMoveStack moves the whole stack…` | Igual |
| Descripción del objeto (P o Pausa, Start en el mando) | Start abre `tickItemMenuDescriptionBox`; cualquier botón la cierra | Fase `description`; cualquier botón la cierra | Ruta `bank` | Igual |
| Saltar al principio o al final (Mayús con arriba o abajo, R1 en el mando) | R1 mantenido con arriba o abajo | La acción `walk` mantenida | — | Igual |
| Ayuda bajo las ventanas | `updateKeeperTextbox`: línea 3 de MAPHEAD con los glifos ✕, ○ y □ | Tres líneas del paquete con la tecla del dispositivo en uso (`ui.prompt`) en los colores del original | Ruta `bank` | Mejora documentada |
| Repetición al mantener confirmar o alt | La máscara de repetición del original repite arriba, abajo, confirmar y alt | Arriba y abajo repiten (la navegación de la UI); confirmar mantenido sigue pasando objetos cada vez más rápido (`ConfirmRepeat`, de 0,45 s a 0,05 s entre pasos); alt no repite | `confirm_repeat_tests`: "a held confirm keeps moving items" | Hueco: alt no repite |
| Lo guardado se guarda en la partida | `SCRIPT_STATE` (0x54 + objeto), dentro de la partida | Sección `item_keeper` de la partida: `kept: [{item, count}]`; sin ella, nada guardado | `what the keeper holds goes in the save…` | Igual |

## Tirar un objeto

El menú de objetos que abre la rutina 0 (`script_common.c: openDiscardItem`, `ITEM_MENU_TYPE` 5): la bolsa hueco por
hueco, la caja «Is it OK?» y la descripción. La sesión (`session::DiscardMenu`) decide qué se puede elegir y escribe el
resultado; la pantalla `discard_menu` del juego (`apps/game: DiscardScreen`) lo enseña. Medido con el original (bolsa
llena escrita en la RAM y la rutina 0 forzada en el mostrador de room02; capturas `orig/discard-*.png` de
`_work/routes-e2/menus-qa/discard-bits/`); el emulador estira 224 líneas a 240, así que las medidas son de la pantalla
del juego (y de pantalla = (y de captura) × 14 / 15 + 8).

| Ajuste | Valor | Qué es |
|---|---|---|
| `discard.phase` | texto | `list`, `confirm`, `description` o `closed` |
| `discard.{total,top,cursor}` | números | Las filas de la bolsa, la primera que se ve y la del cursor entre las seis visibles |
| `discard.row.<i>.{name,count,choosable,icon,icon_rect}` | clave, número, booleano, imagen | Las seis filas; lo que no se puede tirar va en rojo (color 3) |
| `discard.{choice,confirm_key,cancellable,description_key}` | número, claves, booleano | Sí (0) o no (1), «Is it OK?» (MAPHEAD 1240, línea 0), si cancelar cierra el menú (disparador 3) y la descripción |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Ventana de la lista | `ITEM_MENU_POS[5]`: x 124 a 290, y 22 a 151; MENU y COUNT de SYSTEM_W, seis filas cada 18 px con icono, nombre y cantidad, cursor de 146 × 18, barra de desplazamiento | `discard_menu/structure.rcss` con esas medidas; caja, filas y textos a un píxel o menos del original | Ruta `discard` (yaka13) | Igual |
| Lo que no se puede tirar | `calculateItemMenuStrings`: en rojo; confirmar no abre la caja | `DiscardRow::choosable`; la fila en rojo y confirmar no hace nada | `shopFillSellItemList lists every slot; only droppable items can be picked` | Igual |
| «Is it OK?» | `createSingleCardShopMenu`: caja de 112 × 42 en (104, 99) opaca (#293942); pregunta en (8, 5), «Yes» en (18, 21), «No» en (72, 21), cursor de 40 × 14 | `#confirm` con esas medidas | Ruta `discard`; `the yes of the confirm box writes the item's number to 254…` | Igual |
| No o cancelar en la caja | `tickSingleCardShop`: la caja se cierra y la lista sigue | Vuelve a la fase `list` | Ruta `discard` | Igual |
| Cancelar en la lista | `tickItemMenu`: solo con el disparador 3 (cuando el guion deja quedarse con todo); escribe 255 | `DiscardMenu::cancel`; la indicación «Atrás» solo se ve cuando se puede | `cancel closes the menu only while trigger 3 is set…` | Igual |
| Descripción (P o Pausa, Start en el mando) | Start abre `createItemMenuDescriptionBox`: caja de x 28 a 292 e y 109 a 131 | Fase `description` | Ruta `discard` | Igual |
| Moverse y saltar a los extremos (R1 o Mayús mantenidos) | `itemMenuCursorUp/Down/Top/Bottom` | `DiscardListView` | `discard list: the cursor walks the six rows…`, `discard list: R1 held jumps…` | Igual |
| Indicaciones de teclas | No hay (el cuadro de texto del guion sigue debajo) | Aceptar y Atrás con la tecla del dispositivo en uso (`ui.prompt`), entre la ventana y el cuadro de texto | Ruta `discard` | Mejora documentada |

## Gramola

La gramola que abre la rutina 9 (`shop/script_menu.c: openJukebox`, `createJukeboxMenu`, `tickJukeboxMenu`,
`calculateMusicMenuStrings`); en la partida, `species_at` en el restaurante (room05b). La sesión (`session::Jukebox`) decide
la lista, la marca y la música; la pantalla `jukebox` del juego (`apps/game: JukeboxScreen`) lo enseña. Medido con el
original (la rutina forzada por RAM con la variable 254, sonando el tema de la ciudad; captura `original_list.png` de
`_work/routes-e2/menus-qa/jukebox/`, y la ruta `jukebox.yaml` con sus capturas en `dwe/`).

| Ajuste | Valor | Qué es |
|---|---|---|
| `jukebox.phase` | texto | `greeting`, `list`, `farewell` o `closed` |
| `jukebox.{speaker,line_key,chosen_key}` | claves | El nombre del dueño (el personaje del mapa con el script de la variable 254), lo que dice (MAPHEAD 0x4d6) y el nombre de la canción elegida, que sustituye a `{bgm:pstat=249}` |
| `jukebox.{total,top,cursor}` | números | Las filas de la lista, la primera que se ve y la del cursor entre las seis visibles |
| `jukebox.row.<i>.{number,name,playing}` | número, clave, booleano | Las seis filas: el número desde 1, el nombre y si es la marcada (color 6) |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Saludo, pregunta, respuesta y despedida | `openJukebox` estados 0, 3 y 4 y `tickJukeboxMenu`: líneas 3, 0, 2 y 1 de la sección 0x4d6 de MAPHEAD, en el cuadro de texto del guion | Fases `greeting`, `list` y `farewell` con las mismas líneas; mientras está abierta tapa el cuadro de texto del guion, que se queda oculto hasta que el guion lo cambia | Ruta `jukebox` (room05b) | Igual |
| Qué canciones salen | `jukeboxFillTitleList`: las 62 primeras; la 63 solo con el disparador 50 | `Jukebox::open` | `jukeboxFillTitleList lists 62 songs, and 63 once trigger 50 is set` | Igual |
| La que suena, marcada | La fila de la música del mapa en la variable 249 (47, «48 File City Theme», con el tema de la ciudad); si no está, 255 y para la música | `Jukebox::open`; en room05b, la 47 como en el original | `the map's song is marked in variable 249…`, `a map song the list lacks stops the music…`; ruta `jukebox` | Igual |
| Ventana de la lista | `allocateItemMenuBox` y `createJukeboxMenu`: x 89 a 311, y 22 a 151; rótulos «No.» y «TITLE» de SYSTEM_W; seis filas cada 18 px, el número en x 8 y el nombre en x 28; cursor de 202 × 18; barra de desplazamiento en x 210 | `jukebox/structure.rcss` y la piel original con esas medidas; un nombre largo se corta en el borde de la ventana | Ruta `jukebox`; `list-orig-vs-dwe.png` | Igual |
| Dónde empieza el cursor | `createJukeboxMenu`: la fila marcada en la primera ventana, o abajo del todo con la lista desplazada (cima 42, cursor 5 con la 47) | `Jukebox::startView` | `the map's song is marked…`; ruta `jukebox` (cima 42, cursor 5) | Igual |
| Moverse y saltar a los extremos (flechas; Mayús mantenida, R1 en el mando) | `itemMenuCursorUp/Down/Top/Bottom`: se para en los extremos | `JukeboxListView` y la acción `walk` mantenida | `the list's cursor stops at the ends and R1 jumps to them` | Igual |
| Elegir (Enter o Espacio) | `tickJukeboxMenu`: la fila a la 249, «<canción>, right?», sonido 3; la canción suena unos 20 fotogramas después, cuando el cuadro de texto está abierto | `Jukebox::choose` y `playChosen` al momento; la fila elegida pasa a azul | `a pick plays its song once over the map's…`; ruta `jukebox` (`playMusic(30, 2)` con la 55) | Igual; la canción empieza unos 20 fotogramas antes |
| Salir (Ctrl) | Cancelar: sonido 4, la lista se cierra y la despedida; al confirmarla vuelve la música del mapa desde el principio | Fase `farewell`; `Jukebox::close` → `playBGM` de la fuente activa | `…leaving plays the map's again`; ruta `jukebox` | Igual |
| Sonido al chocar con un extremo | `itemMenuCursorUp/Down`: sonido 0xb | La UI no tiene ese sonido | — | Hueco |

## Cambio de objetos

El trueque de la rutina 2 (`shop/script_menu.c: openMojyamonShop`, `createMojyaTradeMenu`, `tickMojyaTradeMenu`,
`updateMojyaTradeStrings`): saludo, lista de tres cambios, «¿De verdad me das…?», sí o no del jugador, y «Thanks!»,
«Too many Items.» o la despedida. La sesión (`session::ItemTrader`) lleva las reglas; la pantalla `trade_menu`
(`apps/game: TradeScreen`) las enseña. Mientras está abierta, el cuadro de texto del guion se oculta (el original
escribe las frases del trueque en ese mismo cuadro). Medido con el original (rutina 2 forzada por RAM en el mostrador
de room02 con la tabla 1; capturas `orig/trade-*.png` de la carpeta del trueque en `_work/routes-e2/menus-qa/`) y comprobado en dwe
con la ruta `trade` en frzl14 (capturas `eng/`).

El trueque, la tienda de cartas y el canje de méritos comparten `StoryShopScreen` (`apps/game/src/shop/shops`): toma la
petición de pantalla del guion para las pantallas que sirve cada una, busca al tendero como el NPC del mapa cuyo id de
guion es el operando (variable 254), publica la pantalla abierta cada fotograma y deja seguir a la rutina del guion que
espera cuando se cierra.

| Ajuste | Valor | Qué es |
|---|---|---|
| `trade.phase` | texto | `greeting`, `list`, `confirm`, `choice`, `thanks`, `bag_full`, `farewell` o `closed` |
| `trade.{speaker,player,line_key,offered_key,label_key}` | texto, claves | Quién habla (en el sí o no, el nombre del jugador), la frase (MAPHEAD 1238), el objeto ofrecido y los títulos «You have» y «Will trade» |
| `trade.{cursor,choice,total}` | números | La fila del cursor, la respuesta marcada (0 sí, 1 no) y cuántas filas hay |
| `trade.row.<i>.{give,get,owned,traded}` | claves, booleanos | Cada cambio: lo que da el jugador, lo que recibe, si la bolsa lo tiene y si ya se hizo |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Ventana de la lista | `createMojyaTradeMenu`: caja de (72, 40) a (295, 123); títulos en (bx + 20, by + 5) y (bx + 122, by + 5); raya en (4, 21) de 215; filas cada 18 px desde by + 27, nombre en bx + 8 y lo que da el otro 116 px más a la derecha; cursor de 212 × 18 | `trade_menu/structure.rcss` con esas medidas × 3 | Ruta `trade` | Igual |
| Lo que la bolsa no tiene | `mojyaTradeFillItemList` (sin el bit 0x80): en rojo (color 3); confirmar suena `playSound(0, 0xb)` y no pasa nada | Fila `missing` en rojo; `refuse_sound` | `mojyaTradeFillItemList marks…`; ruta `trade` | Igual |
| Cambio ya hecho | El original (texto de la lista de cambios): un «-» amarillo (color 7) delante; el nombre se corre unos 12 px y la otra columna unos 9 | La marca corre el nombre 11 px y la otra columna 9 (`.row.traded .give`) | Ruta `trade`; `route-bulk-trade` (en español «Piloto auto.» ya cabe con la marca) | Suposición: el nombre 11 px en vez de 12 |
| Frases | MAPHEAD 1238: 8 saludo, 9 «What will you give me?», 11 «You'll really give me…?», 12 sí o no, 13 «Thanks!», 14 «Too many Items.», 10 despedida | `item_trader.lines` | `the item trader reads the original ruleset…` | Igual |
| Sí o no | `showMapheadSelection(0xc, 0xfd, 2)`: habla el jugador; la barra mide la opción más larga × 12 + 2 px; arriba y abajo dan la vuelta; cancelar es «no» salvo con el disparador 0x31 (entonces suena 0xb) | Fase `choice` con esas reglas | Ruta `trade`; `openMojyamonShop takes the table…` | Igual |
| Moverse y saltar a los extremos (Mayús mantenida, R1 en el mando) | `itemMenuCursorUp/Down`, con R1 a la primera o la última fila; las filas no dan la vuelta | `TradeCursor` y la acción `walk` | Ruta `trade` | Igual |
| Sonidos | Cursor (0, 2), confirmar (0, 3), cancelar (0, 4), rechazo (0, 0xb); abrir y cerrar la caja (0, 0) y (0, 1) | Las señales de la UI (mover, confirmar, cancelar) y el rechazo por `SoundPort` | — | Hueco: no suenan abrir y cerrar la caja; en una fila sin objeto suena también la señal de confirmar; mover suena en los extremos |
| Sonido de la sabana | `playShopSoundOnlyInSavannah`: (0, 0x17) solo en la pantalla 0x83 | No está | — | Hueco: el trueque no está en ese mapa |
| Títulos de las columnas | `MAIN_D_801307CC` («You have Will trade»), una sola cadena | `script_menu_trade_label`, partida en dos por los espacios | Ruta `trade` | Suposición |

## Transporte en pájaro

El transporte de la rutina 10 (`shop/script_menu.c: tickBirdraTransport`, `createBirdraTransportMenu`,
`tickBirdraTransportMenu`, `renderBirdraTransportMenu`; `script_common.c: calculateBirdramonMenuStrings`,
`createShopBitsBox`): saludo, cuadro de dinero y lista de destinos, «Are you sure?», sí o no del jugador y viaje o
despedida. La sesión (`session::BirdTransport`) lleva las reglas; la pantalla `bird_transport` (la feature del transporte en pájaro
(`packages/features/bird_transport`)) las enseña y, tras el sí, dice a la historia en qué sección sigue. Mientras está abierta, el
cuadro de texto del guion se oculta. Medido con el original (rutina 10 forzada por RAM en el mostrador de room02;
capturas `orig/` de `_work/routes-e2/bird-transport/`) y comprobado en dwe con la ruta de room12 (Intro para hablar,
flechas para moverse, Intro para confirmar, Ctrl para cancelar).

| Ajuste | Valor | Qué es |
|---|---|---|
| `bird.phase` | texto | `greeting`, `list`, `confirm`, `choice`, `farewell` o `closed` |
| `bird.{speaker,player,line_key,bits_key}` | texto, claves | Quién habla (en el sí o no, el nombre del jugador), la frase (MAPHEAD 1238) y la del cuadro de dinero |
| `bird.{money,cursor,choice,total}` | números | El dinero, la fila del cursor, la respuesta marcada (0 sí, 1 no) y cuántas filas hay |
| `bird.row.<i>.{name,cost,affordable}` | clave, número, booleano | Cada destino: el nombre del mapa, el precio y si se puede elegir (el dinero lo paga y el candado de historia no cierra su mapa) |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Ventana de la lista | De (90, 13) a (309, 149); PLACE en (8, 6) y POINT en (162, 6) (`ITEM_MENU_HEADER_UVS` 6 y 7); raya en y 15; seis filas cada 18 px desde (8, 20); el precio acaba en x 196 y el nombre se corta donde empieza; cursor de 202 × 18 en (5, 18); barra de 5 px en x 210 de y 26 a 121 | `bird_transport/structure.rcss` con esas medidas × 3 | Ruta de room12 | Igual |
| Cuadro de dinero | `createShopBitsBox`: de (8, 15) a (89, 47), «Bits» desde x 30 y el dinero alineado a la derecha | `#bits-box` | Ruta de room12 | Igual |
| Destino que no se puede pagar | Sin el bit 0x80: en rojo (color 3); confirmar suena `playSound(0, 0xb)` y no pasa nada | Fila `unaffordable` en rojo; `refuse_sound` | `birdraFillTargetList lists…`; ruta de room12 | Igual |
| Destino cerrado por el candado de historia | No existe (el original no tiene candado) | En rojo como uno que no se paga; confirmar suena el rechazo y no cobra (`BirdRow::open`) | `a place the story lock keeps closed…`; `route-stage4-birdramon` | Mejora del port (decisión del coordinador, 2026-10-31) |
| Nombre del destino | `MAP_NAME_PTR` del mapa, sin los espacios del cartel | La clave del nombre del mapa (`mapNameKeyOf`), recortada | Ruta de room12 | Igual |
| Sí o no | `showMapheadSelection(7, 0xfd, 2)`: habla el jugador; arriba y abajo dan la vuelta; cancelar es «no» salvo con el disparador 0x31 (entonces suena 0xb) | Fase `choice` con esas reglas | `cancel answers no…` | Igual |
| El sí | Estado 5: 247 = mapa, 248 = entrada, el dinero baja el precio y el guion salta a MAPHEAD 0x4e3 | `travel()` y `screenClosed(salto)` | `the yes writes the place…`, `routine 10 waits…`; ruta de room12 (llega a koda00 con 300 bits) | Igual |
| Moverse y saltar a los extremos (Mayús mantenida, R1 en el mando) | `itemMenuCursorUp/Down`, con R1 a la primera o la última fila; no dan la vuelta | `BirdCursor` y la acción `walk` | `BirdCursorTests.cpp`, `BirdTransportServiceTests.cpp` | Igual |
| Sonidos | Cursor, confirmar y cancelar; abrir y cerrar las cajas | Las señales de la UI y el rechazo por `SoundPort` | — | Hueco: no suenan abrir y cerrar las cajas |
| Fila marcada | El texto de la fila del cursor se apaga a gris | El cursor gris encima del texto, que sigue blanco | Ruta de room12 | Hueco |

## Tienda de cartas

Los menús de la tienda de cartas de gias06b que abre la rutina 14 (`shop/script_menu.c: openBuyCardMenu`,
`openSellCardMenu`, `createCardMenu`, `tickCardMenu`; `ITEM_MENU_TYPE` 3 para comprar y 4 para vender). La sesión
(`session::CardShop`, sección `card_shop` del ruleset) lleva las seis cartas del día, cobra y paga; la pantalla
`card_shop` del juego (`apps/game: CardShopScreen`) enseña la lista, la caja «Is it OK?» y la caja de cantidad, con el
tendero hablando debajo. Medido con el original (la rutina 14 forzada en el mostrador de room02 escribiendo el
disparador de compra o venta, el dinero y las copias en la RAM; capturas `original_*.png` y las de dwe `dwe_*.png` en
`_work/routes-e2/menus-qa/card-shop/`, con una partida de 3000 bits, las cartas 58 a 63 a la venta y copias de la 1 a
la 3).

| Ajuste | Valor | Qué es |
|---|---|---|
| `card_shop.phase` | texto | `talk` (sin cartas: «sold out»), `list`, `confirm`, `amount` o `closed` |
| `card_shop.{mode,speaker,line_key}` | texto, claves | `buy` o `sell`, el nombre del tendero (por su especie) y lo que dice (MAPHEAD 1235) |
| `card_shop.{total,top,cursor}` | números | Las filas de la lista, la primera que se ve y la del cursor entre las seis visibles |
| `card_shop.row.<i>.{name,price,count,rarity,ink}` | clave, números, texto | Las seis filas; `rarity` -1 en una fila vacía; `ink` `new` (amarillo), `stuck` (rojo) o nada (blanco) |
| `card_shop.{choice,confirm_key}` | número, clave | Sí (0) o no (1) y «Is it OK?» (MAPHEAD 1240, línea 0) |
| `card_shop.amount.{name,rarity,price,value,total}` | clave, números | La caja de cantidad de la venta; el total se topa en el dinero máximo |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Ventana de compra | `ITEM_MENU_POS`: x 105 a 295, y 22 a 151; MENU y PRICE de SYSTEM_W, seis filas cada 18 px con la carta de la rareza (12 × 12 de SYSTEM_W), el nombre y el precio que acaba en x 165 | `card_shop/structure.rcss` con esas medidas y la piel original; misma lista, precios y colores que el original | `dwe_buy_list.png` frente a `original_buy_list.png` | Igual |
| Colores de la compra | `calculateCardMenuStrings`: amarillo (7) la que el jugador no tiene, blanco la que tiene, rojo (3) la que no puede pagar | `ink` `new`/`stuck` (#f8f800, #e73129) | idem | Igual |
| Ventana de venta | x 89 a 311; COUNT en (182, 5); 64 filas, una por carta de la 1 a la 64, vacías las que no tiene; paga la mitad | `#frame.mode-sell`; `CardCounter::saleRows` | `dwe_sell_list.png`; `the card shop buys copies back for half their price` | Igual |
| Nombre cortado por el precio | `calculateCardMenuStrings`: el precio (4 cifras) se escribe sobre el final del nombre («H-Kabuterimo2500») | El nombre se corta en x 129 de la ventana | idem | Igual |
| «Is it OK?» de la compra | `createSingleCardShopMenu`: caja de 112 × 42 en (104, 99); izquierda sí, derecha no; sí compra y cierra todo, no o cancelar vuelve a la lista (sonido 4) | `#confirm` con esas medidas; fase `confirm` | `dwe_buy_confirm.png`; 3000 → 2900, copias 0 → 1 | Igual |
| Caja de cantidad de la venta | `createItemMenuAmountBox` (`AMOUNT_BOX_LAYOUT` US): 130 × 83 en (95, 78), nombre en (26, 7), precio en y 27, cantidad en un hueco de 26 × 14 en (85, 42), total en y 65; reglas en y 23 y 60; se abre con el sonido 3 | `#amount` con esas medidas | `dwe_sell_amount.png` frente a `original_sell_amount.png`; 2 a 2500 → +5000, copias 3 → 1 | Igual |
| Cantidad: uno, diez y todas (flechas; E, el botón norte del mando; Q, el botón oeste) | `tickItemMenuAmountBox`: ±1; alt mantenido ±10 si no se pasa; cuadrado pone el máximo (sonido 3) | `CardShopScreen::press` | — (el canal de control no manda E ni Q) | Igual |
| Saltar al principio o al final (Mayús con arriba o abajo, R1 en el mando) | `tickCardMenu`: R1 mantenido | La acción `walk` mantenida | — | Igual |
| Cancelar en la lista (Ctrl) | `tickCardMenu`: cierra (sonido 4) y el guion sigue | Fase `closed` y la historia sigue | Partida de prueba | Igual |
| Fallo y trato | `playSound(0, 0xB)` en una fila vacía o que no se puede pagar; `playShopSoundOnlyInSavannah`: (0, 0x17) solo en gias06b | `CardShopTalk::playFailSound`, `playTradeSound` | `the card shop's rules carry the fail sound ...` | Igual |
| El cuadro del guion bajo la tienda | `showMapHeadTextbox`: el tendero habla en la caja de abajo mientras la lista está abierta | La caja del guion se esconde y la tienda pinta la suya en el mismo sitio | `dwe_buy_list.png` | Igual |
| Animación al abrir y cerrar las cajas | Las cajas crecen al abrirse | Aparecen de golpe | — | Hueco |

## Cambios en lote

Mejora del motor, opcional y encendida por defecto: el ajuste `bulk_trades` (fila «Cambios en lote» de [más opciones](game.md#mas-opciones) del menú de desarrollo, guardado en los ajustes del usuario como `smooth_motion` y `save_notice`) deja hacer de una vez
varios trueques del mismo objeto y abrir varios sobres de cartas, en vez de abrir el diálogo una vez por unidad.
Apagado, todo va de uno en uno como el original. Cada unidad sigue las reglas del original al pie de la letra; solo
cambia cuántas veces se recorre el diálogo.

**Reglas del original por unidad** (leídas en el decomp con dw-data y medidas en el original el 2026-10-30, ver
«Cambio de objetos» y «Tienda de cartas»):

- Trueque (rutina 2, estado 5 de `shop/script_menu.c:1088`): `giveItem(lo que da el comerciante, 1)` primero; si la
  bolsa lo acepta, `removeItem(lo que da el jugador, 1)` y se pone el disparador del cambio (5 + número del cambio; el
  14 cuando están los nueve). Sin sitio, «Too many Items.» y no cambia nada. Solo se puede ofrecer un objeto que la
  bolsa tiene. No hay tiradas aleatorias.
- Sobre (script 126 de gias06b y rutina 14, `rollCardPack`): el guion pide 500 bits (`money >= 500` para ofrecerlo),
  los cobra (`reduce_money 500`) y la rutina saca 3 cartas, cada una con `rollCard` (rareza con `randomLimit(100)`,
  luego una carta de esa rareza) y su copia (como mucho 9). Después el guion corre la rutina 22 (medallas). No hay
  límite de sobres por día.

**Cómo se mantiene la igualdad.** El lote no tiene reglas propias: repite la unidad.

- Trueque: `makeTrades` llama N veces a `makeTrade` (la misma función del sí de siempre) y para en el primer cambio
  que la bolsa rechaza o cuando se acaba el objeto. El máximo del cuadro (`tradeLimit`) prueba esos mismos cambios en
  la bolsa y la deja como estaba: cuenta lo que tiene el jugador y el sitio que queda, también el que libera una pila
  que se acaba.
- Sobres: el guion cobra el primero como siempre; `CardPacks::openPacks(N)` cobra cada sobre de más (`pack_price: 500`
  en `card_shop.yaml`, el precio del script) y saca sus 3 cartas en el mismo orden con el mismo generador, así que con
  la misma semilla salen las mismas cartas que con N compras sueltas seguidas. El máximo es 1 + dinero / 500. La
  rutina 22 corre una vez al final; como solo mira la colección, que solo crece, el resultado es el mismo.

**Pantalla.** Trueque: al elegir una fila que se podría cambiar más de una vez, la caja «¿Cuántos?» (`trade_menu`,
fase `amount`) enseña lo que se da y lo que se recibe por la cantidad. Mientras está, la lista se queda en sus títulos
y la fila elegida, y la caja va entre la lista y el cuadro de texto con 12dp libres a cada lado; luego vienen la pregunta del comerciante, el
sí o no y «Thanks!» como siempre. Sobres: con dinero para más de un sobre, la rutina 14 abre la pantalla `CardPacks`
(`card_shop`, modo `packs`): «¿Cuántos sobres?» en la caja de cantidad de la venta (precio, cantidad y total), y
después la lista de las cartas que salieron, agrupadas, con los títulos «Carta» y «Copias» en palabras (no los rótulos
MENU y COUNT de la tienda), cuántas de cada una y en amarillo las
que el jugador no tenía (la misma tinta que la compra del original). Sin dinero para un segundo sobre, la rutina
sigue con los cuadros de texto del original. Controles: izquierda y derecha ±1, arriba y abajo ±10 (paran en 1 y en
el máximo), Q (el botón oeste del mando) pone el máximo, Intro acepta, Ctrl cancela (en el trueque vuelve a la lista;
en los sobres abre solo el ya pagado).

| Ajuste | Valor | Qué es |
|---|---|---|
| `bulk_trades` | booleano | La opción |
| `trade.amount.{value,most}` | números | La cantidad del trueque y el máximo |
| `card_shop.packs.{value,most,price,total}` | números | Los sobres elegidos, el máximo, el precio y el total |
| `card_shop.packs.{opened,cards,new}` | números | Lo que salió: sobres, cartas y cartas nuevas |

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| N trueques de una vez | N veces el estado 5 | `makeTrades` = N × `makeTrade` | `bulk trade: N trades at once leave the bag and the triggers as N single trades` | Mejora del motor (igual por unidad) |
| Máximo del trueque | — | `tradeLimit`: objeto que tiene y sitio de la bolsa | `bulk trade: the limit is…`, `bulk trade: a full bag stops it…` | Mejora del motor |
| N sobres de una vez | N veces 500 bits y 3 `rollCard` | `openPacks`: mismas cartas, dinero y estado del generador | `bulk packs: N packs at once give the cards, money and generator of N single packs` | Mejora del motor (igual por unidad) |
| Máximo de sobres | `money >= 500` por sobre | 1 + dinero / 500 | `bulk packs: the money limits the packs…` | Mejora del motor |
| Resumen | Un cuadro por carta | Lista agrupada, nuevas en amarillo | `bulk packs: the summary groups…`; ruta `route-bulk-cards` | Mejora del motor |
| Cantidad | — | `BulkAmount` | `bulk_amount_tests.cpp`; rutas `route-bulk-trade` y `route-bulk-cards` | Mejora del motor |
| N canjes de méritos de una vez | Una carta u objeto por visita | `MeritShopScreen` pregunta la cantidad (`CardAmount`/`ItemAmount`) y repite `giveCard`/`takeItem` N veces, parando en el primero que falle | Mismo mérito y bolsa que N canjes sueltos | Mejora del motor (igual por unidad) |
| Máximo del canje de méritos | — | Cartas: las copias que tiene; objetos: mérito / precio, como mucho 99 | — | Mejora del motor |
| Trueque en el aspecto moderno | — | La lista y la caja a la izquierda del marco (`left: 30dp`), lejos del minimapa | Ruta `route-bulk-trade` (`expect_clear` a 1280x720, 1920x1080 y 1024x768) | Libre con el minimapa mediano en cualquier proporción y el grande en pantalla ancha |

## Intercambio por méritos

El intercambio del Shogun de gkyo02 que abre la rutina 1 (`shop/script_menu.c: openMeritShop`; `ITEM_MENU_TYPE` 6 para
dar cartas y 7 para tomar objetos). La sesión (`session::MeritShop`, sección `merit_shop` del ruleset) suma y resta los
méritos; la pantalla `merit_shop` del juego (`apps/game: MeritShopScreen`) enseña el saludo, las tres opciones, las
listas, lo que vale la carta y los sí o no, con la caja de puntos arriba a la izquierda y la caja del guion debajo
tapada (`cover()`), como la tienda de cartas. Controles: flechas para mover, Intro para aceptar, Ctrl para cancelar,
Mayús con arriba o abajo salta al principio o al final (R1 en el mando). Prueba en dwe: ruta
`_work/routes-e2/menus-qa/merit-shop/merit.yaml` (partida en gkyo02 con 150 méritos y las cartas 1, 2 y 3; capturas
`eng/merit-*.png`). Medido en el original el 2026-10-31 (rutina 1 forzada en room02 con 150 méritos y las cartas 1,
2 y 3; `_work/routes-e2/measure-2026-10-31/merit-orig-vs-dwe.png`). Las x de la captura del emulador son las del juego;
las y cuadran con `(y - 8) × 240 / 224` (224 líneas estiradas a 240), y con eso las cajas caen en las y del decomp.

| Ajuste | Valor | Qué es |
|---|---|---|
| `merit_shop.phase` | texto | `greeting`, `choice`, `card_list`, `card_worth`, `card_choice`, `item_list`, `item_choice`, `card_amount`, `item_amount` (cambios en lote) o `closed` |
| `merit_shop.amount.{name,value,most}` | texto, números | La caja de cambios en lote: el nombre de la carta o del objeto, la cantidad elegida y el máximo |
| `merit_shop.{list,speaker,player,line_key,shopvar,choice}` | texto, claves, número | `cards`, `items` o nada; quién habla (el tendero por su especie, o el jugador en las opciones); la frase (MAPHEAD 1236); lo que vale la carta para `{shopvar}`; la opción marcada |
| `merit_shop.{points_shown,points_key,points}` | sí/no, clave, número | La caja de puntos («Points {merit}», línea 7 de 1220) |
| `merit_shop.{total,top,cursor}` | números | Las filas de la lista, la primera que se ve y la del cursor |
| `merit_shop.row.<i>.{name,value,rarity,stuck,icon,icon_rect}` | clave, números | Cartas: nombre, copias y rareza (-1 en una fila vacía); objetos: nombre, precio, icono y `stuck` (rojo) si no se puede tomar |

| Comportamiento | Original (decomp) | dwe | Prueba | Estado |
|---|---|---|---|---|
| Saludo y opciones | Estado 0: «You want 'Merit' too?…» (línea 0); estado 3: abre la caja de puntos y el jugador elige «Show a … card / Use Merit points / See ya» (línea 1); el cursor vuelve a 0 | Fases `greeting` y `choice` | `eng/merit-02-greeting.png`, `merit-03-choice.png` | Igual |
| Caja de puntos | `createShopBitsBox(0)`: la caja del dinero de la tienda (x 8 a 90, y 22 a 55) con «Points» y la cifra | `#points-box` con esas medidas | `eng/merit-04-card-list.png`; medido: x 8 a 89, «Points» de x 30 a 75 y la cifra acaba en x 67 | Igual |
| Lista de cartas | Tipo 6: x 124 a 290, y 22 a 151, cursor de 146; MENU en (8, 5) y COUNT en (128, 5); las 64 cartas (vacías las que no tiene), nombre y copias, siempre blancas; «What did you bring?» (línea 5) | `#frame.list-cards`; el nombre se corta 104 píxeles después de empezar | `eng/merit-04-card-list.png`; medido: caja de x 124 a 289, nombre desde x 150 con doce letras («H-Kabuterimo»), las copias acaban en x 271, barra de x 278 a 285 (antes dwe cortaba en once letras y las copias acababan en x 264) | Igual |
| Lo que vale la carta | `createMeritCardTradeDialogue`: sonido (0, 3), la línea 7 más la rareza con `{shopvar}`; luego «Give it / Cancel» (línea 2) | Fases `card_worth` y `card_choice` | `eng/merit-05-card-worth.png`, `merit-06-card-choice.png` | Igual |
| Lista de objetos | Tipo 7: x 105 a 295, cursor de 170; POINT (sprite 2) en (128, 5); los objetos con mérito y su precio (4 cifras), en rojo (3) los que no se pueden tomar; «What do you want?» (línea 6) | `#frame.list-items`; el nombre se corta como en las cartas | `eng/merit-08-item-list.png`; medido: caja de x 105 a 294, el precio acaba en x 264 (antes 260), barra de x 283 a 290 | Igual |
| Tomar un objeto | `readSelectedItemMerit`: sonido (0, 3) y «OK / Cancel» (línea 3); sí resta y da el objeto | Fase `item_choice` | `eng/merit-09-item-choice.png`; 250 → 230 | Igual |
| Fila vacía o que no se puede tomar | `playSound(0, 0xB)` | `MeritShopTalk::playFailSound` | — | Igual |
| Cancelar (Ctrl) | En una lista vuelve a las opciones (estado 0xa); en las opciones contesta «See ya» salvo con el disparador 49 | Fase `choice`; `choiceCancellable` | Ruta `merit-shop` | Igual |
| Salir | Estado 6: cierra la caja de puntos y el guion sigue, sin despedida | Fase `closed` | `eng/merit-11-after.png` | Igual |
| Animación al abrir y cerrar las cajas | Las cajas crecen al abrirse | Aparecen de golpe | — | Hueco |

## Caja del dinero de la tienda

La caja con el dinero que la tienda abre junto a la compra y la venta (`script_common.c: createShopBitsBox`,
`tickShopBitsBox`, `renderShopBitsBox`), en el documento `shop_menu`. El juego publica `shop.bits_shown` (`ShopScreen`)
y la lógica parte la línea 6 de las frases de la tienda («Bits {bits}», MAPHEAD 0x4c4) en el rótulo y la cifra. Medido
con el original (la rutina 8 forzada en room02 con 0 y 1234 bits; capturas `orig/shop-bits-*.png` de
`_work/routes-e2/menus-qa/discard-bits/`).

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| Posición y tamaño | `createShopBitsBox`: rect (-0x98, -0x62, 0x52, 0x21) desde el centro, de x 8 a 90 e y 22 a 55 | `#bits-box` en `shop_menu/structure.rcss` y la caja del original en la piel; a un píxel o menos | Ruta `shop` (room06) | Igual |
| Rótulo y cifra | `renderShopBitsBox`: dos tiras de la línea, en (22, 4) y (22, 17); la cifra acaba en x 67 tenga las cifras que tenga | «Bits» en la primera fila y la cifra alineada a la derecha hasta x 67 en la segunda | Ruta `shop` | Igual |
| Cuándo sale | `openShop` estado 3 (y `openRecycleShop`): con la primera elección; se queda en la lista, la cantidad y «¿Algo más?»; `triggerBoxCloseFlag(2)` la cierra en la despedida (estado 6) | `ShopScreen`: `bits_shown` desde la fase `choice` hasta `leave` | Ruta `shop` | Igual |
| Se actualiza al comprar o vender | `UPDATE_SHOP_BIT_BOX` tras cada compra o venta | La cifra sale de `shop.money`, que el juego vuelve a publicar | Ruta `shop` (1234 → 1134) | Igual |
| La rutina 15 (la caja durante un diálogo) | `CALL_ROUTINE 15` → `createShopBitsBox(1)`: la caja con la línea 6 del tendero que nombra la variable 254 y el dinero de ese momento (`tickShopBitsBox` solo la reescribe al volver a llamarla, como tras `reduce_money` en la tienda de cartas); `CALL_ROUTINE 16` (`triggerBoxCloseFlag(2)`) la cierra | `MoneyBoxScreen` en el documento `money_box`, con el mismo rect que la de la tienda; la 16 lo oculta | `money_box_tests.cpp`; `w11-missing/shots/money-box-after.png` (forzada en gias06b). Sin medir la rutina 15 en el original | Suposición |

## Tienda de reciclaje (gias06b)

La tienda de la Gear Savanna (script 126, sección 0x52: la casilla de confirmar del mostrador) pregunta «objeto normal,
objeto reciclado o la próxima vez». «Normal» pone los siete triggers del surtido, quita el trigger 3 y llama a la
rutina 8 (`openShop`); «reciclado» pone el trigger 3 y la rutina 8 abre `openRecycleShop`, que vende lo que quitaron
las derrotas (`handleItemLoss`: el 30 % de las casillas ocupadas de la bolsa; las de `RECYCLABLE_ITEMS` pasan al
surtido, hasta 99 de cada una). Reporte del probador (#175): «la tienda de reciclaje no funciona». Medido en dwe
(`_work/routes-e2/recycle-shop-175/`): la compra normal (7 objetos), la de reciclaje con surtido (Restore 4000, Black
Wing 5000; compra, «Gracias.», vuelve a la elección), la derrota que llena el surtido (3 de 10 casillas: `black_wing`,
`rainbowhorn`, `flamingmane` ×2) y la tienda vacía («I don't have anything to sell.», línea 1, y fin de la visita)
funcionaban; lo que fallaba era la elección, que seguía en pantalla bajo la tienda.

| Comportamiento | Original | dwe | Prueba | Estado |
|---|---|---|---|---|
| La elección deja la pantalla al abrir la tienda | `openShop` y `openRecycleShop` hablan con `showShopkeeperTextbox` → `showMapHeadTextbox(idx, owner, 0, 0xff)`: la misma caja de diálogo 0 del guion, así que la frase del tendero sustituye a la elección | `PlaySession` tapa la caja del guion (`StoryTextbox::cover`) mientras `ShopScreen` está activa, como ya hacía con la tienda de cartas, el trueque y las demás; al cerrarse la tienda no vuelve hasta que el guion cambia de frase. Antes la elección «I want a regular item / recycled item / Next time» seguía debajo de la tienda | Ruta `route-recycle-shop.yaml` (falla antes: «story_textbox is still shown after 5 s»; pasa después, 36 de 36 pasos) | Igual |
| Tienda de reciclaje vacía | `openRecycleShop` estado 0: sin surtido, línea 1 del tendero y fin (estado 2) | `ShopScreen::start`: `nothing_to_sell` (línea 1) y la visita se cierra | Ruta `route-recycle-shop.yaml` (`recycle-empty`) | Igual |
| El trigger 3 tras el reciclaje | La rama «reciclado» del script lo deja puesto; las demás tiendas del original lo quitan antes de la rutina 8 | Igual: lo deja el script | — | Igual |
