# Training minigames: feature proposal

**Status:** design proposal; mechanics and reward parameters still need approval.  
**Scope:** Folder mode. The proposal does not change existing multiplayer training rules.  
**Audience:** design, gameplay, engineering, UI, and content collaborators.

## The proposal in brief

Replace passive training time with a short, active minigame tied to the selected stat. The player practices a readable skill, gets immediate feedback, and sees how their performance affects the training result. Optional co-op play adds a predictable group bonus.

The design is intentionally modular: each stat has three candidate mechanics, but the mockups are explorations rather than a commitment to implement all eighteen. The first milestone should validate one mechanic and the shared interaction model before expanding the catalog.

### Why this is worth building

- **Makes training interactive:** the player has an action to perform during a training session.
- **Connects activity to growth:** HP, MP, offense, defense, speed, and brains each have a distinct practice fantasy.
- **Rewards mastery predictably:** the proposed performance multiplier is deterministic, with no random reward roll.
- **Supports playing together:** a small, explicit party bonus gives co-op training a shared benefit.
- **Scales by investment:** three proposed levels trade more in-game time and a longer activity for a larger gain factor.

## Design principles

1. **One clear objective at a time.** State what to do before the action window begins.
2. **Readable signals and immediate feedback.** Show the target, input cue, and success or error as part of the playfield.
3. **Consistent controls.** Reuse the same abstract actions and iconography across minigames.
4. **Skill before scoring.** Validate the core interaction and timing before adding ranks, records, or competition UI.
5. **Fair failure.** A mistake should be visible and understandable; exact penalties remain a tuning decision.
6. **Short sessions.** Proposed real-time duration ranges from 20 seconds to 3 minutes, depending on level and game.

## Session flow

1. Choose a training course for the active companion.
2. Choose a training level and review its in-game time cost and expected real-time range.
3. Read a brief instruction and see the required control.
4. Play the selected minigame. The game repeats pulses, obstacles, symbols, or puzzle steps until its objective or session limit is reached.
5. Show immediate completion feedback, then the result and reward calculation.

The prototype should communicate the objective, current cue, input, and progress or time when relevant. It should avoid a score or rank during the first mechanics-validation pass. A later progression milestone can introduce score-to-reward conversion once the activity is tuned.

## Training levels and reward model

Each level proposes an additional hour of in-game training commitment and multiplies the course's base gain. Real-time minigame duration is separate from in-game time.

| Level | Proposed in-game time | Proposed real duration | Level factor |
|---|---:|---:|---:|
| 1 | 1 hour | 20–60 seconds | ×1 |
| 2 | 2 hours | 40–120 seconds | ×2 |
| 3 | 3 hours | 100–180 seconds | ×3 |

Performance proposes a deterministic multiplier from **×0.5 to ×4**. The score thresholds and mapping are not decided. Co-op play proposes a separate group term, so performance and party size remain independently understandable:

| Participants | Proposed group bonus |
|---:|---:|
| 1 | None (group term is zero) |
| 2 | ×2 |
| 3 | ×2.5 |
| 4 | ×3 (maximum) |

The proposed formula is:

```text
Final gain = [(base gain × performance multiplier)
              + (base gain × group bonus)] × level factor
```

`Base gain` means the normal gain for the selected course. For solo training, the group-bonus term is zero. The group bonus is added as a separate term; it is not multiplied by performance. If a participant disconnects during a session, the proposal keeps that session's already-calculated group bonus.

**Example, for illustration only:** if base gain is 10, performance is ×2, two participants yield a group bonus of ×2, and level 1 is selected, the result is `(10 × 2 + 10 × 2) × 1 = 40`. This is not a confirmed balance value.

## Candidate minigame catalog

Each concept below has a low-fidelity proposal sheet with three variants. The sheets are deliberately exploratory; choose one candidate per stat for the first implementation slice.

### HP

![Three HP minigame concepts: rhythm, effort control, and repeated directional input](assets/training-minigames/01-hp.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Rhythm | Press the action when a moving marker crosses the target zone. | Marker speed, window width, pulse count, miss consequence. |
| Effort control | Correct a moving needle toward the center and keep it in a safe range. | Correction strength, hold behavior, timing, feedback. |
| Constant push | Repeat a short directional sequence to advance a progress bar. | Sequence length, order, error handling, repetitions. |

### MP

![Three MP minigame concepts: elemental memory, energy path, and rune charge](assets/training-minigames/02-mp.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Elemental memory | Watch a symbol sequence, then reproduce it. | Symbol set, sequence growth, retries, error handling. |
| Energy path | Observe a route on a node grid, then select its nodes in order. | Grid size, branches, preview time, mistake behavior. |
| Rune charge | Activate the displayed runes in order to fill a charge meter. | Rune count, timing, charge loss, retries. |

### Offense

![Three offense minigame concepts: target hit, training bag, and plate shooting](assets/training-minigames/03-offense.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Target hit | Hit a moving target when it enters the impact zone. | Speed, hit window, number of targets, miss feedback. |
| Training bag | Strike as an indicator crosses the center zone to move the bag. | Indicator speed, zone size, attempts, progression. |
| Plate shooting | Aim with directional input and fire at a plate. | Target order, target announcement, aim time, firing rules. |

### Defense

![Three defense minigame concepts: block impact, directional guard, and hold guard](assets/training-minigames/04-defense.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Block impact | Block a projectile inside a timed impact window. | Projectile speed, window width, spacing, miss consequence. |
| Directional guard | Choose the matching left, center, or right guard before an announced attack lands. | Lead time, input deadline, sequence length, retry behavior. |
| Hold guard | Hold defense during impact windows and release between them. | Window rhythm, hold tolerance, number of impacts, penalties. |

### Speed

![Three speed minigame concepts: lane dodge, reflex gates, and collect or dodge](assets/training-minigames/05-speed.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Lane dodge | Switch between two lanes to avoid an approaching obstacle. | Warning time, obstacle speed, frequency, lane feedback. |
| Reflex gates | Follow a directional cue before its gate reaches the player. | Direction set, anticipation time, speed, cue count. |
| Collect or dodge | Choose a branch to collect a ring or avoid an obstacle. | Segment count, route layout, pickup and obstacle placement. |

### Brains

![Three brains minigame concepts: missing pattern, symbol pairs, and connect light](assets/training-minigames/06-brains.png)

| Candidate | Core interaction | Main tuning questions |
|---|---|---|
| Missing pattern | Select the piece that completes a visual pattern. | Pattern types, answer count, difficulty progression, retry. |
| Symbol pairs | Reveal tiles and match pairs; mismatches hide after a pause. | Grid size, pair count, reveal duration, time limit. |
| Connect light | Rotate grid tiles to connect a start point to an endpoint. | Grid size, tile types, fixed pieces, rotation rules. |

## Shared interaction and UI requirements

- Use a simple 2D playfield with a clear target, cue, and current progress.
- Show the required abstract control before play and keep its indicator consistent across games.
- Provide immediate, distinct success and error feedback; do not rely on color alone.
- Use a shared icon vocabulary for action/confirm, directions, selection, moving pulse, success, error, and progress.
- Keep the objective and essential status readable at the expected play size; avoid decorative UI that competes with cues.
- Provide keyboard and gamepad mappings through the project's action layer. Exact physical bindings remain a platform/input decision.
- Include a brief practice cue or low-pressure first beat where the mechanic needs teaching.

## Folder and co-op boundaries

The level system and group reward are proposed for Folder mode only. Training targets the currently active companion; it does not add a companion picker. The initial group-bonus scope is the training field and any of the six stats.

Existing multiplayer training duration and world-time rules are explicitly out of scope. The level proposal's 1–3 hours must be reconciled with the current co-op training time and cost behavior before implementation. See [Co-op training architecture](coop-training.md). Comparing minigame scores between players is a later multiplayer option, not a requirement for the first prototype.

## Suggested delivery plan

1. **Mechanics slice:** select one candidate, define input windows and failure behavior, and implement the smallest playable loop.
2. **Usability pass:** tune instruction, signal readability, feedback, accessibility, and session length with real play.
3. **Stat coverage:** add one validated activity per stat, reusing the shared interaction conventions.
4. **Progression:** define score thresholds, reward caps, cancellation behavior, and level costs; then connect the reward formula.
5. **Co-op extension:** specify participation, disconnect handling, score comparison, and compatibility with existing time rules.

Each milestone should have an explicit design decision and acceptance criteria before expanding scope.

## Decisions needed before implementation

| Decision | Current proposal | Needed before |
|---|---|---|
| First minigame | Three concepts per stat; none selected. | Mechanics slice |
| Runtime by level | Ranges are proposed; rounds and timers need per-game rules. | Mechanics slice |
| Score mapping | Deterministic performance from ×0.5 to ×4; thresholds undefined. | Progression |
| Stat caps and rounding | Existing course gain is the base; final cap/rounding not specified here. | Progression |
| Failure and cancellation | Feedback is required; penalties and reward on exit are undefined. | Mechanics slice / progression |
| Level time cost | 1/2/3 in-game hours proposed. | Progression and co-op compatibility review |
| Group participation | Bonus by 1–4 participants; eligibility timing needs a rule. | Co-op extension |
| Score comparison | Possible in multiplayer; presentation and tie breaks undefined. | Co-op extension |
| Accessibility and input | Abstract actions; final mappings, timing accommodations, and options TBD. | Usability pass |

## Source material

This unified proposal consolidates the six stat mockups and the training-system draft from `design-proposals/training-minigames/`. The mockup images are retained here as a shared reference for both language versions. It is a proposal, not a statement that these mechanics or reward values are implemented.
