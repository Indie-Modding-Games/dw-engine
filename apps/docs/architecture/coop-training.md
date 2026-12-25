# Training in a shared world (design document)

Status: **built** (2026-11-20, ticket #365; audited and completed 2026-11-27, see the [#365 audit](audits/365-audit.md)). It builds on [online co-op](multiplayer.md) (§5.7 shared world, §6
decisions 4 and 5), [ADR 0024](../adr/0024-co-op-with-authoritative-host.md) and the gym screens of the
[partner](../modules/game/partner.md) module.

**Rule zero:** the single-player game does not change. Alone (or in versus), a training session moves the clock one
hour exactly as the original does, and no code path differs from before. Everything below applies only while a co-op
game runs.

## 1. How the original trains

`TRN_advanceTrainingTime` (`trn_reward.c`) runs once per session, after the course's animation and reward:

- **The partner pays:** tiredness + the course's cost, energy − cost, happiness − cost. With tiredness at 70 or more
  (overwork) also happiness − 3 and discipline − 3.
- **The clock jumps one hour:** it is set to the session's start time + 1200 frames (20 frames a game minute). While
  the course plays the clock stands still, so a session is always exactly one game hour.
- **That hour's care is paid in one go:** the unhappy-lifetime check when the new hour is a multiple of 4; sleepiness
  (sickness counter + 1, missed sleep hours + 1); hunger (starvation timer − 120 and a care mistake when energy is too
  low, else food level − 60); energy − the species' usage; toilet (pooping timer − 1200, else poop level − 6); lifetime
  − 1, evolution timer + 1, injury and sickness timers.
- **A session that crosses midnight** adds a day: age + 1, the day counter and the daily stat trigger. Day-time changes
  (16:00, 20:00, 6:00) follow from the clock.

One game minute is one real second (20 frames a second), so a game hour is a real minute. A player that trains ten
sessions in a row moves the world ten hours in a few real minutes; that is the original's pacing, and fine alone.

The rest of a session, from the [gym module](../modules/game/gym.md) and the [care sheet](../reference/care.md#training):

- **Start.** A course starts from the gym's confirm cell: the script offers Begin, Explain or Quit, then Normal or
  Bonus Try, sets variables 254 (the course) and 246 (the roulette) and calls routine 7 (script 108 at the town gym).
  The script does not look at the partner first: a tired or hungry partner trains and pays for it (the overwork
  penalty above).
- **End.** A session runs its course's frames (1200 for most, a minute of play) or ends on the cancel button held,
  with what it gained; with the roulette, the reels decide when it ends. The stats box then counts the gains.
- **Gains.** A base per gym times the species' aptitude, its level, an upgraded gym, the practice bonus, the training
  manual and a food's training boost; the roulette multiplies the result by 0.5 to 10; each session adds one to the
  evolution timer.
- **Rest and recovery.** Tiredness falls only by resting, sleeping and some foods; nothing in the gym restores it.
- **What co-op must keep:** the gains formula and its caps, the costs of the hour, the overwork penalty, the session's
  length, the roulette and the stats box, and the order in which they happen. Only who moves the clock changes.

## 2. What co-op did before this ticket

Measured in the code (`SessionWorldClock::advance`, `PartnerActivities::passTrainingHour`, the co-op bridge):

| What | Before | Why it breaks |
|---|---|---|
| The world's clock | Every game in a co-op room ran **its own** `GameClock`, copied from the host's save at join. Nothing sent it afterwards (the snapshot's clock in §5.5 was never built). | Two players see different times of day, shops and NPC schedules after a few minutes. |
| The host trains | The course holds the field (`holdForScript`), which stops the host's clock; the session then jumps it one hour. | The host's partner and the guests live in different hours; ten host sessions skip ten hours for the shared world but not for the guests. |
| A guest trains | Only the guest's own clock jumps. | The guest's clock runs away from the host's; nothing brings it back. |
| Several train at once | Each session jumps its own clock. | With four players the world would jump four hours a minute if it were shared; with private clocks it simply drifts. |
| Others see it | Nothing tells the others that a player trains. | A trade or a battle ally ask goes to a player sitting in a gym screen. |

## 3. Options

| | A. Parallel sessions | B. Synchronised sessions | C. Decoupled partner hour |
|---|---|---|---|
| Idea | Each player trains when they want, alone, while the world goes on. | Sessions start together; everyone waits for a ready check, the clock jumps one hour for all. | The partner's hour is its own: it pays the hour's costs, the world's clock does not move. |
| Waits | None. | Everyone waits for the slowest; nobody can train alone. | None. |
| Clock | Must still decide who moves it. | One jump per round, agreed. | Never jumped by a session. |
| Fidelity | Same per session if paired with C. | Same hour per session. | Same costs per session; the day comes from the world. |
| Cost | Low. | A lobby state, ready checks, timeouts, cancel rules. | Low: one flag in the session request. |

**Chosen: A + C on one world clock, the host's.** Players train in parallel without waiting for anyone (A); a
session costs its partner exactly the hour the original charges, but in co-op it never moves the world's clock (C).
B was rejected: it makes training a group activity, which the issue explicitly does not want ("without waiting for
them"), and it still jumps the world for players who are not training.

## 4. The model

### 4.1 One clock, the host's

- The host's clock is the world's. It runs with real time (one game minute a real second) and is moved only by what
  moves it alone: its own sleep, its scripts' time skips, the debug commands. A training session no longer moves it.
- The host tells every guest its clock with `WorldClock` (`0xC0`, host → guests, reliable): elapsed frames, whether
  it runs, and its speed in thousandths. It tells it at once to a guest that joins, then about once a second, and at
  once when the clock stops, starts, changes speed or jumps more than a second (`session::WorldClockTeller`).
- A guest's session (`ClockShare::Guest`) follows it (`session::WorldClockFollower`): between two words it runs the
  world on at the host's speed for at most two seconds, then stands until the next word. Each tick it compares its
  clock with the world's:
  - **a small gap** (less than an hour) is played as frames, so the partner lives them as usual;
  - **whole hours** (the host slept or skipped time) are a time skip: the partner pays them with `skipHours`, as a
    script's time skip does, and the clock is set to the world's;
  - **a guest a little ahead** (less than five minutes) waits for the world;
  - **a guest far ahead** (its own sleep or its own skip) goes back to the world's time. Its partner already lived
    those hours, so it does not live them again: the session remembers how far the partner lived and gives it no
    frames until the world passes that point.
  - **a skip while the partner leads the world** (§10.4) is played as frames, so the hours the partner already lived
    on a course are not paid again as skipped hours.
- Before the host's first word, a guest runs its own clock as before. The first word only sets the guest's clock: whole
  hours it is behind (a guest joining a world that is days ahead) are not a time skip, because its partner was not in
  that world for them (#459). Its age, lifespan, evolution timer and care keep counting from where its own save left
  them, on the world's hours and midnights from then on.
- In a co-op game the field turns its time of day to the clock's hour at any hour, not only at the hours the day
  changes, so a guest that joins or catches up sees the world's time of day. Solo play turns only at those hours, as
  before.

### 4.2 The partner's hour

`TrainingRequest::sharedClock` (set by the session in co-op, host or guest) makes `PartnerActivities::passTrainingHour` pay
every cost of §1 **without** the clock jump and without the day roll:

- the stat gains, the costs, the overwork penalty, the hour's hunger, sleep, toilet, lifetime and evolution timer:
  unchanged, so ten sessions give the same partner as ten sessions alone;
- the unhappy-lifetime check and the sleepiness use the hour the session would have reached (the clock's hour + 1);
- age, the day counter and the daily trigger come only from the world's midnights, as the partner lives them on the
  shared clock. A session at 23:30 does not add a day; the world's midnight does, once, even while the partner leads
  the world (§10.4).

While a course runs in co-op the world's clock keeps running. The course takes the partner's next hour when it starts
(`SessionPartnerLead::holdForCourse`): from then on the partner lives none of the world's frames until the world passes that
hour, so it lives each hour once, on the course or on the field (the partner's **lead**, §10.4). A whole course takes
about an hour of the world, so it leaves no lead, and the few frames it runs past its hour are lived as usual. A course
let go without its award gives the hour back. The sleepiness and the unhappy-lifetime checks of the award read the
partner's own time (the world's plus its lead).

**The player is free when the award is counted (#446).** A whole session is 1200 course frames, a real minute, so
the world's clock already runs about an hour through it (measured: 1241 frames from the course's start to its last
box). A session cut short (a cancel, or the bonus try's roulette stopped early) runs only seconds of the world (measured:
41 frames) and still charges its partner the whole hour, as alone. Before #446 (from #411) the course then kept its
actors until the world's clock had run that hour, so the player stood up to a real minute under the **Training** tag.
Now the course ends, in co-op as alone, when its animation and the stats box end: the player gets control back, the
tag clears and the next session of a batch starts at once. The partner's hour (tiredness, hunger, sleep, toilet,
lifetime, evolution timer) is charged in full by `passTrainingHour`; the world's clock is neither moved nor stopped, and
nobody waits. Since #460 a skipped session is not lived twice: its partner leads the world by the rest of that hour and
waits for it (§10.4), and when every player is busy the world jumps as alone. Age and the day counter still come from
the world's midnights only (above), so a day is never counted twice. Alone nothing changes: the session's jump is the
original's.

### 4.3 Who trains

`TrainingStatus` (`0xC1`, both ways, reliable) carries a player and a course id (at most 32 characters, empty when the
player stops). A guest tells the host its own course when it changes; the host takes the link's player id, never the
one in the message, and tells every guest the others' courses as they change.

- The co-op tag over a player shows **Training** (`coop_hud.tag.training`, `coop_hud.tag.<n>.training`, UI API
  0.25.0).
- A player that trains is busy for trades and is not offered as a battle ally; a player in a gym screen cannot be
  pulled into a battle.
- A player's first course in a co-op game shows a notice once: the world's time keeps running while it trains, and
  each session still costs its partner one hour (`online.coop.training_clock`).

### 4.4 Flow

```mermaid
sequenceDiagram
  participant H as Host session
  participant N as Link
  participant G as Guest session
  H->>N: WorldClock (join, every second, on stop/jump)
  N->>G: WorldClock
  G->>G: follow: frames / skip hours / wait / go back
  G->>N: TrainingStatus(course)
  N->>H: TrainingStatus (player = link's)
  H->>N: TrainingStatus to the other guests
  Note over H,G: each session pays its partner one hour; neither clock jumps
```

One player's session in co-op, from the confirm cell to the next free step:

```mermaid
stateDiagram-v2
  [*] --> Script: confirm cell (the world's clock runs on; the reader's partner stands, T7)
  Script --> Course: routine 7; holdForCourse(true)
  Course --> Award: frames run out, cancel held or reels stop
  Award --> Count: partner charged one hour (sharedClock, no jump)
  Count --> Done: box closed
  Done --> [*]: holdForCourse(false), TRAINING_COMPLETE, script goes on
  Course --> [*]: link lost on a guest (back to the title)
```

### 4.5 Sleep in a shared world (#424, #411, #448)

Sleeping skips the night, and the night is the world's. The rules:

- **Only the host moves the world's clock.** The host's sleep takes the world to its partner's morning; every guest
  skips those hours (§4.1).
- **A guest's sleep does not move the world, and the world does not undo it.** The partner sleeps as alone (the night's
  rest, lifetime and evolution hours, its next bedtime), then the guest's screen stays dark until the world's clock
  reaches that morning (`SleepScreen` waits while `SessionWorldClock::aheadOfWorld`), with a notice that says so
  (`online.coop.sleep_wait`); the sleep menu's panel counts down the time left to that morning
  (`sleep_menu.wait_seconds`, from `WorldClockFollower::waitSeconds`). If the host sleeps meanwhile the guest wakes at
  once. While it waits the guest's clock never goes back to the night, and the partner never lives those hours twice.
- **A guest may wake early.** The menu key (Tab) or cancel ends the wait (`sleep_wake`): the screen fades in, the
  guest's clock goes back to the world's night and the partner, already rested, does not live those hours again
  (`SessionPartnerLead::unlived`).
- **A night cut short rests less (#448).** The original's `sleepRegen` heals by the hours slept: HP and MP rise by
  (hours slept / the partner's usual night) × 70 to 79 % of the maximum, and tiredness falls the same way. A guest
  that wakes early keeps only the share of that rest the world's clock ran since it went to bed
  (`SessionActivities::wakeEarly`, `PartnerRest::loseRest`): woken at once it keeps none, at half the night half, and at the
  world's morning (or within five minutes of it) all. The night's lifetime and evolution hours stay paid, as the
  partner does not live those hours again. Alone, and on the host, a sleep heals as before.
- **Back to bed the same night (#454).** Until the world's morning, a guest woken early may go to bed again even if
  its partner is not sleepy (`SessionActivities::canSleep`): the partner gets back the share of the lost rest for the part
  of the night still ahead (`PartnerRest::regainRest`), and its clock jumps to the same morning. Days, lifetime and
  evolution hours are not counted twice.
- **A sleeper is out of battles (#448).** While a player's sleep runs (from walking to bed to the fade back in) its
  partner is not offered as an ally, it is busy for trades, and a battle another player starts on its map is not
  shown on its screen: its sleep goes on. Once awake it plays on as usual.
- **Nobody is forced to sleep.** The others keep playing; the world is never held for a sleeper.
- **No advantage from sleeping out of step.** A guest cannot rest and still use the night: its game waits with its
  partner. Its sleep is only possible when its partner is sleepy, as alone.
- **World events and day changes** follow the world's clock only (§5): a guest's sleep changes no day for anyone.

### 4.6 Two to four players

The same rules hold for every size of room; nothing scales with the number of players.

| Players | Who moves the clock | Who can train | What the others see |
|---|---|---|---|
| 1 (alone) | The session's jump, as the original | The player | — |
| 2 | The host's clock, real time only | Both, at once or not, on any gym | The other's **Training** tag and its partner's clips at the machine |
| 3 | Same | All three, independently | Each other's tags and clips, through the host |
| 4 | Same | All four, independently | Same; four sessions at once still run the world one hour per real minute (tested) |

- **One session per player.** A player's game runs one course at a time (`GymScreen::start` does nothing while a
  course runs); a batch runs its sessions one after the other.
- **The same machine.** Each game runs the gym on its own copy of the map, so two players can use the same machine at
  once. Every view draws each player and each partner where that player's own game has them, the same in all views
  (#452). Since #460 the host gives each partner at a machine its own spot (§10.2), so two or more partners stand side
  by side while their courses run, and each walks back to its own player when its course ends.
  Only each player's own screen moves the machine's objects (the boulder, the log).
- **Training and exploring.** A player on a course is busy: no trades, no battle ally offers, not pulled into a battle.
  The others keep exploring, fighting and trading; the world is never held for a trainer.

### 4.7 Results and authority

- **Each partner's gains are its own game's.** The trainer's game runs the course, rolls the roulette with its
  partner's own random state and applies the gains, costs and the hour (`SessionActivities::train`). No result travels on
  its own: the others see the tag and the clips.
- **The host does not validate a guest's gains**, as it does not validate a guest's care: co-op trusts each game with
  its own partner ([ADR 0024](../adr/0024-co-op-with-authoritative-host.md)). A session is applied once, by one game, so it cannot be
  counted twice.
- **The hour is the partner's, not the world's.** A session charges its partner one hour whether it ran a minute of
  the world or seconds (§4.2), as alone: skipping sessions buys gains with the partner's care, never with the world's
  time.
- **Progress goes home.** A guest's trained partner goes back to its own save with the rest of its progress (#383,
  [multiplayer](multiplayer.md), "What goes home").

### 4.8 The host held by its own script or screen (T7, T9)

A host's script holds only the host's player (decision 6 of [multiplayer](multiplayer.md)), and so does a full screen of
its own. Neither stands the world's clock any more:

- **Which holds.** On the co-op host, the world's clock runs on while a script holds its field (a talk, the gym's menu,
  a scene) and while a screen of its own runs instead of the field: the shops (items, cards, merits), the item keeper,
  the discard menu, the jukebox, the trade and bird screens, the schedule, the world map, the debug menu, the fishing,
  the stones game, the award notice, the partner's care scenes (pile, toilet, feeding, praise and scold) and its
  evolution. What still stands it: a map change (it takes every player), the host's sleep (its skip moves the world),
  a tournament, the death and ending scenes, and a battle.
- **The host's partner stands meanwhile,** as it would alone, and lives that time once its player is let go, as a
  guest's partner catches up with the world after its own dialog (§4.1): whole hours as a time skip (`skipHours`), the
  rest frame by frame on the world's clock (`SessionHostClock::liveStood`). So a long talk costs the partner the same
  care as the same time on the field, and no time is lived twice: a time skip or a debug jump during the hold is not
  counted, and the gym's menu is lived when the course starts, so the course's hour is not.
- **The guests** keep playing: the host tells its clock as running, and they follow it.
- **Alone nothing changes:** the script or screen stands the clock, as in the original. **A guest's own** talk or
  scene follows the world's clock as the host's does (its sky and a battle it sees keep the world's hour), and its
  partner lives that time once let go (`heldByOwnScript` in `SessionWorldClock.cpp`); its own screens are as before: its clock stands
  with them and catches up with the world afterwards.

The pieces: `SessionWorldClock.cpp: heldByOwnScript` (a script hold that is not a map change), `SessionHostClock::runPastHeldPlayer` (the
clock runs, the frames are kept in `stoodFrames_`) and `tickHeldPlayer`, which `PlaySession::tickSystems` calls on the
ticks a screen of the player's own runs instead of the session's tick (a no-op alone and on a guest).

## 5. Disconnections and edge cases

- **A guest leaves:** the host clears its course (`CoopTraining::playerLeft`) and tells the others; a guest that comes
  back hears the clock and every course again.
- **The host leaves:** the guest goes back to the title as before; nothing of this ticket outlives the game.
- **Day change and events:** only the world's midnight changes the day, for every player at once (a guest that missed
  it by a skip pays it in `skipHours`). Day-time changes follow the shared clock.
- **Host menus, scripts and screens:** nothing the host reads or opens holds the world's clock any more: not its menus
  or Start's pause (#415), not its scripts (a talk, the gym's menu, T7), not its own full screens (a shop, the item
  keeper, the fishing, a care scene, an evolution, T9). See §4.8.
- **A guest sleeps:** its partner sleeps and its screen waits in the dark for the world's morning (§4.5); it no
  longer goes back to the night.
- **The host sleeps:** guests skip those hours (§4.1), as a script time skip.
- **Battles:** a battle still stops its player's clock while it runs; a guest catches up afterwards by frames or a
  skip.

The cases the issue lists:

| Case | What happens |
|---|---|
| A player finishes before the others | It is free once its award is counted; the others' sessions go on, none waits for another. |
| A player starts while another trains | Allowed, on any gym, even the same machine (§4.6). The clock does not care. |
| A guest disconnects mid-course | Its game goes back to the title and keeps its last safe point (#383); the host clears its course and tag. |
| The host leaves mid-course | Every guest goes back to the title with its last safe point (#383); a session still running may be lost. |
| The partner has no energy | The gym's script does not refuse: the session runs and the hour's hunger and care mistake apply, as alone. |
| The day changes during a session | Only the world's midnight changes the day; a session never adds one (§4.2). |
| A timed event fires during a session | World events follow the world's clock; on the trainer's own game the course holds the field, so an event that needs it starts after the course, as alone. |
| A player tries several sessions at once | One course per game; a batch runs them in a row, each charging its hour. |
| Latency or packet loss | `WorldClock` and `TrainingStatus` are reliable; a guest runs on at most two seconds past the last word, then waits; a late word is played as frames or a skip. |

## 6. Code

| Piece | Where |
|---|---|
| The partner's hour without a jump | `packages/game/partner` (`TrainingRequest::sharedClock`, `PartnerActivities::passTrainingHour`) |
| Clock sharing, follow and tell | `packages/session` (`shared_clock.hpp`, `SessionWorldClock::shareClock`, `hearWorldClock`, `worldTime`, `holdForCourse`) |
| Messages `0xC0`, `0xC1`, protocol 11 | `packages/game/coop` (`protocol.hpp`, `CoopLink.cpp` `directionAllowed`) |
| Robust sessions: the table, the spots, the watchdogs, `0xC8`-`0xCB`, protocol 17 | `packages/game/coop` (`training_session.hpp`: `TrainingHost`, `TrainingClient`) |
| The partner's lead | `packages/session` (`SessionPartnerLead::holdForCourse`, `partnerLeadFrames`, `jumpWorld`, `startSkippedDays`), `packages/game/partner` (`PartnerActivities::startWorldDay`) |
| The course's gate and side spots | `apps/game` (`GymGate`, `GymScreen::followGate`, `CoopTraining`), `packages/session` (`GymFieldActors::setSpot`, `gymSpotOffset`) |
| Routing and the game loop | `apps/game` (`coop_gameplay_bridge`, `coop_training`, `loop/`, `net/`, `play_session`) |
| The host held by its own script or screen | `packages/session` (`SessionWorldClock.cpp: heldByOwnScript`, `SessionHostClock::runPastHeldPlayer`, `SessionHostClock::liveStood`, `tickHeldPlayer`), `apps/game` (`PlaySession::tickSystems`) |
| A guest's course drawn on the host's field | `apps/game` (`CoopHostWorld::showHeld`, `presentCoopPlayers`) |
| The tag | `packages/ui_classic/packs/ui_classic/ui/coop_hud`, UI API 0.25.0 |

## 7. Limits and follow-ups

- **Co-op sleep** (§4.5): a guest that sleeps while the host stays awake waits up to a night in real time (about ten
  minutes); the host is not told that a guest sleeps.
- **What still stands the world's clock** for everyone: the host's map changes, its battles, a tournament and the death
  and ending scenes (§4.8).
- **A host's partner held for long** lives that time in one go when let go: more than an hour of a talk is a time skip
  for it, as for a guest.
- **The lead on the HUD** is a notice when a session ends with a lead («+1 h»), not a standing clock: a standing one
  needs a new UI API setting, left for a later round.
- **A course let go without its award** (a watchdog, a lost link) gives the partner's hour back but does not replay the
  frames the partner stood on the machine.
- **Side spots** stand 260 units beside the machine's own; the host does not check them against the map's walls, so a
  side spot in a wall makes the course's walk hang until its watchdog ends it.
- **The remote partner's training animation** is drawn on the other machines since protocol 14 (#420): the course's
  clips and the partner's place on the equipment travel in the snapshots and the guest's states
  ([multiplayer](multiplayer.md) §5.7, "What a script plays").

## 8. Tests

- `packages/session/tests/gym_course_tests.cpp`: a whole course on a real field held by the story, alone (the clock
  stands, then jumps 1200 frames, skipped or not) and in co-op as host and guest (a whole session runs the world 1200 to
  1300 frames, a skipped one frees its player in seconds).
- `packages/game/gym/tests/SessionFlowTests.cpp`: a session cut short lets its actors go once its award is counted.
- `packages/game/partner/tests/training_tests.cpp`: a shared-clock session leaves the clock and pays the same gains and
  costs as one alone; one at 23:30 adds no age.
- `packages/session/tests/shared_clock_tests.cpp`: follow (gap, skip, wait, go back), the teller, alone vs co-op,
  four players training every second for ten seconds, the course hold, a guest's own skip not lived twice, the host's
  sleep, a guest's night cut short keeping only the rest it slept (none, half, all).
- `apps/game/tests/coop_battle_watch_tests.cpp`: a sleeping guest does not watch the host's battle on its map.
- `packages/game/coop/tests/training_tests.cpp`: round trip, refusals and the direction rules through a real
  `CoopLink`.
- `apps/game/tests/coop_training_tests.cpp`: a host and three guests on loopback links training at once.
- `apps/game/tests/coop_replication_tests.cpp`: a guest's course drawn on the host's field and in its snapshot, and
  let go when it ends; two courses at one machine, ending in either order, draw every player and partner where its own
  game has it, on the host's field and in its snapshot (#452).
- `packages/game/coop/tests/training_session_tests.cpp` (#460): every transition, timeout and refusal of the host's
  table, and a deterministic soak (`TrainingSoakTests.cpp`): 2 to 4 players, 6 seeds each, 20 000 ticks per run on links
  that drop, repeat, delay and reorder, with the invariants checked every tick.
- `packages/session/tests/coop_lead_tests.cpp` (#460): the lead of a skipped, whole and let-go course, a midnight inside
  the lead, the all-busy jump on host and guest, and two and four players over two world days.
- `apps/game/tests/coop_training_tests.cpp` (#460): spots at one machine, the lead cap refusal, the all-busy jump alone in
  a room, the lead notice and a watchdog recovery through real links.
- `apps/game/tests/coop_host_clock_tests.cpp`: a host and a guest on a `CoopPair`: a host's script and a host's screen
  run the world's clock on for the guest while the host's partner stands, then lives it as it would have played it;
  alone a script stands the clock; a guest's own talk stands its clock and catches up; the gym's menu is lived before
  the course and the course's hour is not lived twice.

## 9. Tickets

What was built, and what is left, as implementation tickets. Each keeps rule zero: alone nothing changes.

| Ticket | Scope | Status |
|---|---|---|
| T1. One world clock | `WorldClock`, the follower and the teller, `ClockShare` | Done (#381) |
| T2. The partner's hour without a jump | `TrainingRequest::sharedClock`, `PartnerActivities::passTrainingHour` | Done (#381) |
| T3. Who trains | `TrainingStatus`, the **Training** tag, busy for trades and battles | Done (#381) |
| T4. Remote training clips | Clips and partner place in snapshots and guest states | Done (#420) |
| T5. Co-op sleep | A guest's sleep waits for the world's morning | Done (#424) |
| T6. A session lasts its hour | The course waited for the world's hour before it ended (#411); replaced by #446: the player is free when the award is counted | Done (#446) |
| T7. Host dialogs and the world's clock | The world's clock runs while a script of the host's own holds it; its partner lives that time once let go (§4.8) | Done |
| T8. Shared machines | Two players can use one machine at once; the per-view step aside was dropped in #452 because it drew the partners in different places in each view (§4.6) | Done (#452) |
| T9. Host local screens | The host's shops and other full screens of its own run the world's clock on (`SessionWorldClock::tickHeldPlayer`, §4.8) | Done |
| T10. Host validation of gains | Optional: the host checks a guest's gains against the formula's bounds | Open, only if cheating matters |
| T11. Session table | `TrainingHost`/`TrainingClient`, protocol 17 messages, idempotent by session id (§10.1) | Done (#460) |
| T12. Reserved spots | Per-machine spots granted by the host, side spots in every game (§10.2) | Done (#460) |
| T13. Watchdogs and interruptions | Phase bounds, release on expiry, link loss, replaced and cancelled sessions (§10.3) | Done (#460) |
| T14. Partner lead | The course takes the partner's hour; midnights once; the cap; the all-busy jump (§10.4) | Done (#460) |
| T15. Lead on the HUD | A standing partner clock on the player's HUD; today a notice | Open |
| T16. Debug invariant checks in the game | `TrainingHost::broken` and the partner-place check run each tick in debug builds | Open |
| T17. Side spots checked against walls | The host picks side spots that fit the map's collision | Open |

## 10. Robust sessions (#460)

Testers kept finding training bugs: a player stuck under **Training** (#446), partners out of place after training at
the same time (#452), and odd sleep or battle cases (#448). Patching each case did not hold. Since protocol 17 every
course goes through one explicit, host-owned flow that heals itself. Alone nothing changes: no gate, no table, the
session's jump is the original's.

### 10.1 One state machine per player, the host's

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Requested: the player's game asks (TrainingAsk)
  Requested --> Granted: the host grants a spot (TrainingAnswer)
  Requested --> Idle: refused (lead, no spot) or no answer in 6 s
  Granted --> Running: the course starts
  Running --> Awarding: the award is counted
  Awarding --> Releasing: the stats box closes
  Releasing --> Idle: the partner is back, the course let go
  Granted --> Idle: watchdog
  Running --> Idle: watchdog, link lost, interrupted
  Awarding --> Idle: watchdog
  Releasing --> Idle: watchdog
```

- **The host owns the table** (`game::coop::TrainingHost`). Each seat holds a player's phase, its session id, its
  course and spot, its lead and whether it sleeps, and how its last session ended.
- **Each player's game** (the host's own included) holds a `TrainingClient`. The game asks for a course, takes the
  answer, and reports its phases. It sends its ask or phase again every half second until the host's table shows it.
- **Session ids** count per player. A repeated ask gets the same answer. A late or older word is ignored. A phase only
  moves forward. A new ask while the host still holds the last session replaces it, since a game asks only once its
  last course let go.
- **The table travels** (`TrainingTable`, host to guests) on every change and every two seconds. A guest that joins or
  comes back gets it at once (resync). The **Training** tag, the trade and battle busy rules read only this table.

Messages (protocol 17, reliable, their own block `0xC8`-`0xCB`):

| Id | Message | Direction | What it carries |
|---|---|---|---|
| `0xC8` | `TrainingAsk` | guest → host | Session id, course, the partner's lead in minutes |
| `0xC9` | `TrainingAnswer` | host → guest | Session id, refusal (none, exhausted, no spot, busy), spot, minutes to wait |
| `0xCA` | `TrainingReport` | guest → host | Session id, phase, lead in minutes, asleep |
| `0xCB` | `TrainingTable` | host → guests | Revision, and per player: phase, session, course, spot, lead, asleep, how it ended |

### 10.2 Spots

- Every machine (a course id) has four spots: its own (0) and three side spots 260 units beside it (`gymSpotOffset`).
- The host grants the lowest free spot of that machine and never gives one spot to two partners. With none free it
  refuses with **no spot** (`online.coop.training_full`).
- The trainer's game runs its course on that spot (`GymFieldActors::setSpot`): the partner walks to the spot and the
  course sees it as on the machine's own. Every view draws each partner where its own game has it (#452), so every view
  draws the side spot. When the course ends the partner walks back to its own player; nobody collides with it (#438).

### 10.3 Watchdogs and interruptions

| Phase | Bound |
|---|---|
| Requested (the player's game) | 6 s without an answer: the ask gives up (`online.coop.training_no_answer`) |
| Granted | 10 s |
| Running | 150 s (a whole session is about 62 s) |
| Awarding | 30 s |
| Releasing | 10 s |

On expiry the host releases the seat (`TrainingEnd::Watchdog`) and logs why. The trainer's game hears it in the table,
lets its course go (`GymScreen::followGate`: the field hold ends, the course's sounds stop) and its partner walks back to
it. Nothing can stay under **Training** past its bound. The same path ends a session on a lost link
(`TrainingHost::leave`), a replaced one, or a course the game cancelled. A battle is refused while a player trains (as
before), and a sleeper or a dead partner cannot start a course.

### 10.4 The passage of time

- **The partner's lead** is how far its own time is past the world's. A course adds the hour it charges, less the world
  time the course took. A whole course takes about an hour of the world, so its lead stays about 0. A skipped one (41
  frames) leaves about 59 minutes. While the lead is positive the partner lives no world frames: no hunger, energy,
  lifetime or evolution time twice. It waits for the world, as a guest's partner already did after its own sleep
  (§4.1). Host and guests work the same way.
- **The cap** is 3 hours. A course that would take the lead past it is refused, by the player's own game before it asks
  and again by the host, with a notice of the minutes left (`online.coop.training_exhausted`). A pause or a sleep resets
  nothing.
- **Everyone busy moves the world.** When every connected player is on a course, in its award or asleep at the moment
  a session ends, the host jumps the world's clock by the smallest lead among them, as one session alone would. The
  leads shrink, and every guest follows the jump. One player alone in a co-op room gets exactly the solo behaviour: a
  skipped session moves the world about an hour.
- **Sleep** uses the lead up first: the world's jump to morning passes the partner's own time, and a sleeper counts as
  busy for the jump.
- **Days.** Age and the day counter stay on the world's midnights. A midnight the partner was ahead of still starts its
  day once (`PartnerActivities::startWorldDay`), and a midnight a guest's own sleep or skip already counted is not counted again.
- **The HUD** shows a notice when a session ends with a lead, once its stats box is gone: «Your partner lived this hour ahead of the world (+1 h)»
  (`online.coop.training_lead`, `online.coop.lead_hours`, `online.coop.lead_minutes`).

### 10.5 Invariants

Checked by `TrainingHost::broken` every tick of the soak test:

- no spot is held twice;
- every active seat has a course and a spot, and stays within its phase's bound;
- an idle seat holds nothing, and a player that left holds nothing;
- a lead never passes the cap (the soak also checks it right after every award);
- a partner's lived frames equal the world's since it joined plus its lead, whenever it is not on a course.

The tags read the table, so the tag always equals the state.
