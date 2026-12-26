# Online co-op multiplayer (design document)

Status: **built, being polished** (2026-11-20). Rooms of up to four, the shared world, co-op battles with every
partner, co-op difficulty, item trades and joining a game in progress are in the game (§5.6 to §6.2); §6 says how each
game decision turned out and §10 what is left. Sections 1 to 4 and §7 are the plan this started from (2026-11-16), kept
for its reasoning: where they differ from §5 and §6, those win. The architecture decision is
[ADR 0024](../adr/0024-co-op-with-authoritative-host.md).

## 0. Purpose and scope

**Purpose:** let a second player connect over the internet to another player's game and play together in the same world:
walking, talking to NPCs, advancing the story and fighting.

**In scope:**

- up to four players online, a host and up to three guests (§5.9);
- a direct connection between PCs over WebRTC, with the signaling Worker used only for the first contact;
- the host's game world, with its story;
- the guest with their own player (and their partner, depending on decision 1 of §6).

**Out of scope:**

- versus, which already exists and is something else: a standalone lockstep battle ([versus](../modules/game/versus.md));
- local multiplayer on a single screen, which the project ruled out;
- dedicated servers and persistent games.

## 1. The idea in one sentence

Both players use **the same player data**. Only **who controls them** changes: the keyboard of the PC where it is
played, or the network. One PC, the **host**, simulates the whole world and is the authority. The other, the **client**, sends its
commands and draws what the host replicates to it. They connect over WebRTC, with the same transport and the same signaling
as versus.

```mermaid
flowchart TB
  subgraph Host["Host PC (authority)"]
    LC["LocalController<br/>keyboard / gamepad"] --> PC["PlayerCommands<br/>one value per player and tick"]
    RC["RemoteController<br/>reads the network"] --> PC
    PC --> SIM["Single simulation<br/>Field with 2 FieldPlayer, story, battle"]
    SIM --> REP["Replicator<br/>20 Hz snapshots + reliable events"]
  end
  subgraph Cliente["Client PC"]
    IN["Local input"] --> ME["My player<br/>own movement"]
    MIR["WorldMirror<br/>interpolates and draws"]
  end
  ME -- "commands and position (unreliable)" --> RC
  REP -- "snapshots (unreliable) + events (reliable)" --> MIR
```

## 2. What the code assumes today

A study of `main` at `aa27246b2`. It is what forces changes before anything is put on the network.

| Topic | Current state | Consequence |
|---|---|---|
| Player in the field | `game::field::Field` creates exactly one player and one partner (`player_`, `partner_`). The input, the click route, `playerFree`, the triggers, `cellSections` and `confirmSection` exist only once. `Body::who` fixes "0 = player, 1 = partner". | The per-player state has to be moved out to `FieldPlayer` (§4.4). A second `Field` will not do, because each `Field` owns the map, the NPCs and the fades. |
| Partner following | `PartnerFollow` and `Field::movePartner` follow the single player. The off-screen rescue uses the renderer's camera and an unsaved random (`FieldScene::gestureRandom_`). | Each partner follows its owner. The off-screen test moves into the simulation (§4.5). |
| Camera | `FieldCameraFollow` follows the player in the drawing, and `FieldFeature::followPixel` returns `setCameraRest` to the simulation. | The render feeds the simulation. It has to be cut: one camera per screen, outside the simulation. |
| Input | `input::InputState` is an object with state and queries by name. `game.cpp` builds a `field::FieldInput` each tick (`stick`, `run`, `moveTarget`, `cancelTarget`, `confirm`), which is already a flat value. Dialogs, menus, battle, items and minigames read `InputState` directly (`pressStory`, `pressBattle`, …). | `FieldInput` is the basis of `PlayerCommands`. The rest becomes commands (§4.2). |
| Clock | Fixed tick of 1/60 s (`core::FixedStep`). The field gives "original frames" at 20 fps with a float accumulator; the story, one frame every 3 ticks; battle, its own `FixedStep` at 20 fps. | It works as is on the host. The client does not simulate the world, so it does not need the same clock. |
| Determinism | The field positions are glm floats: they give the same result in one binary, but it is not guaranteed across machines. There are randoms outside `ruleset::Random` (`std::minstd_rand` in effects and the gym, `gestureRandom_`). Battle is deterministic: integers, `checksum()`, "same seed, same battle". | The world is **replicated**, not synchronized in lockstep. The battle checksum remains as a diagnostic tool. |
| World state | `PlaySession`/`GameSession` own everything. `SessionSaves::saveFile()` gives a deterministic YAML `SaveFile` with about 30 sections, but it is only valid with the field free (`savesWait`/`busyWith`). Running scripts, the transient state of NPCs, battles and fades are not in the save. | The save serves for **joining at a safe point**, not for live replication. |
| Battle | `FighterId` is the index in `fighters`: partner 0, enemies 1 to 3. The enemy AI and the hits target `PartnerId`. Sickness, the bag, thrown items and reviving belong only to fighter 0. | Today there is room for **a single partner** per battle. Two partners force the sides to be redone (§6, decision 3). |
| Network | `net::PeerLink`/`RtcPeerLink` with two channels ("control" reliable and ordered, "inputs" without retransmission). `SignalClient` with 4-letter room codes over the signaling Worker. `ReliableChannel`, `WireWriter`/`WireReader`, the `Identity` handshake with `contentHash` and the message-type byte of the versus protocol. `Lockstep` is only for two sides. | Everything is reused except lockstep, which at most serves for battles. |
| Pauses | Menus pause the simulation according to the local visibility of the interface (`PlaySession::tickSystems`, `paused()`, `screenStops()`). The Start pause freezes everything. Scripts freeze the player, partner, clock and camera (`holdForScript`, `scriptPauseGame`). | In co-op, opening a menu cannot stop the other player's world (§6, decision 5). |
| Who moves an actor | There is no `Player`, `Controller` or `InputSource`. The closest: the autotest and the control socket inject keys into `InputState`; scripts move actors with `driveByScript`/`placeByScript`; battle and the partner have strategy registries (`BattleStrategies`, `PartnerStrategy`). | The controller is a new piece, but it follows the same pattern as the strategies. |

## 3. Principles

1. **A single world, a single authority.** The host simulates everything: map, NPCs, story, partners, battle, clock and
   randoms. The client never decides anything about the world.
2. **The player is data, the controller is the interface.** Both players are the same `FieldPlayer`. What changes
   is the `PlayerController` that gives them commands each tick.
3. **Everything goes through commands.** No game system reads the keyboard. They read `PlayerCommands`, whether they come from the keyboard, the
   network, an autotest or a replay.
4. **The simulation does not depend on the drawing.** The camera, the renderer and the interface belong to each screen. What the
   simulation needs from them is calculated inside the simulation.
5. **Reuse the versus network.** The same transport, the same signaling and the same handshake. Co-op only
   adds its protocol.
6. **Each step is useful without a network.** Phase C0 (§7) improves the single-player game: autotests, replays and
   cleaner input.

## 4. Pieces

### 4.1 `PlayerController`

The interface that gives a player's commands. One implementation per source:

| Implementation | Where it lives | What it does |
|---|---|---|
| `LocalController` | `apps/game` | Reads `InputState` and builds `PlayerCommands`. It replaces the code in `game.cpp` that today builds `FieldInput` and distributes the presses to each screen. |
| `RemoteController` | `game/coop` (host) | Takes the commands that arrive over the network out of a buffer. If a tick's command is missing, it repeats the last movement and does not repeat actions. |
| `ScriptedController` | `apps/game` (autotest) | Gives commands from a route or a replay. It allows testing two players without a network. |

The shape follows the strategies that already exist: a small interface with no game state. The controller does not touch the
simulation; it only produces values.

### 4.2 `PlayerCommands`

A flat value per player and tick, serializable with `WireWriter`:

- `field`: today's `FieldInput` (`stick`, `run`, `moveTarget`, `cancelTarget`, `confirm`).
- `actions`: a short list of discrete actions: advance or choose in a dialog, choose in a menu, battle command
  (`battle::Command`), use or throw an item, minigame buttons (`FishingButtons`, curling…).

The screens that today receive `InputState` (`pressStory`, `pressBattle`, `pressItemKeeper`, `pressPartnerMenu`,
`pressCurling`, `pressWorldMap`, `pressDestinationChoice`) will receive the actions of the player who is in charge on that
screen. The RmlUi interface keeps emitting `ui::UiCommand`. `LocalController` translates them into actions, instead of
calling the game's handlers directly.

### 4.3 `PlayerRegistry`

Lives in `GameSession`. One record per player:

- `id` (0 = host, 1 = guest), name and whether it is local or remote.
- its `PlayerController`.
- its partner: the host's is the `Partner` of `SessionState`. The guest's, according to decision 1 of §6.
- its connection state (connected, waiting for a safe point, disconnected).

The maximum size comes from the rules (`max_players: 2` in the first version), not from a constant in the code.

### 4.4 `FieldPlayer`

Everything that is unique in `Field` today and belongs to a player moves to a `FieldPlayer`:

- its entity and that of its partner (the `PlayerTag`/`PartnerTag` tags carry the player id);
- its `FieldInput`, its click route and target, `freeTick`, trail and last trigger;
- its `cellSections` and `confirmSection`;
- its `PartnerFollow` and its off-screen test.

These **stay with the world**: the map, the NPCs, the fades, the map change, the script pauses
(`holdForScript`, `holdForCare`, `holdForItem`) and the `StoryLock` exit filter. `Body::who` goes from "0/1" to
`{player, role}`.

The story scripts that talk about "the player" use **the player who triggered the event** (the one who stepped on the
tile or talked to the NPC). `StoryAdapter` receives that id with each tile section.

### 4.5 Camera and view

- Each screen has its own `FieldCameraFollow`, which follows **its** player. The host sees theirs; the client, theirs.
- The simulation keeps a "view rest" of its own per player (what today enters through `setCameraRest`), calculated with
  the same rules as the camera, but without going through the renderer.
- The partner's off-screen test uses that view rest, not the drawn camera.
- The script camera (`Field::scriptCamera`) and `holdCamera` in battle apply to all screens.

### 4.6 The `game/coop` package

A new package, next to `game/versus` and with the same shape:

| Piece | Side | What it does |
|---|---|---|
| `protocol` | both | Message types (one byte, in a range of their own, not stepping on those of versus or lockstep), handshake with `Identity` (protocol, game version and `contentHash`) and codecs with `WireWriter`/`WireReader`. |
| `CoopLink` | both | Handshake, heartbeat, timeouts and exit reasons, like `VersusLink`. The first way a link ends (refused, failed or left) is the one it keeps: a host's `Leave` that comes with its transport closing still reads as the host leaving, not as a drop. |
| `CoopHost` + `Replicator` | host | Receives commands and gives them to `RemoteController`. Builds the snapshots and the events. |
| `CoopClient` + `WorldMirror` | client | Sends commands. Applies snapshots with interpolation and events in order. Draws with the game's same scenes, in mirror mode (with no simulation of its own of the world). |

The client's session is a `PlaySession` in **mirror mode**: it loads the maps and the models, and draws the interface,
but its systems do not advance; they only apply what the host sends.

### 4.7 Interfaces (sketch)

A sketch to fix the shape; the final names come out of the C0 review. It follows the code's conventions:
`std::expected`, no exceptions, designated initializers.

```cpp
namespace dwe::game {

using PlayerId = std::uint8_t;  // 0 = host, 1 = guest

struct PlayerAction {
  enum class Kind : std::uint8_t { TextAdvance, TextChoice, MenuChoice, BattleCommand, UseItem, ThrowItem, Minigame };
  Kind kind;
  std::int32_t value = 0;  // option, battle command, item…
};

struct PlayerCommands {
  std::uint32_t tick = 0;
  field::FieldInput field;
  std::vector<PlayerAction> actions;  // few per tick
};

class PlayerController {
public:
  virtual ~PlayerController() = default;
  // The player's commands for this tick. Never blocks: if there is nothing, an empty PlayerCommands.
  [[nodiscard]] virtual PlayerCommands next(std::uint32_t tick) = 0;
};

struct PlayerSlot {
  PlayerId id;
  std::string name;
  bool remote = false;
  std::unique_ptr<PlayerController> controller;
  enum class Link : std::uint8_t { Local, Joining, Connected, Dropped } link = Link::Local;
};

}  // namespace dwe::game

namespace dwe::game::field {

struct FieldPlayer {
  PlayerId id;
  entt::entity body;
  entt::entity partner;
  FieldInput input;
  PartnerFollow follow;
  // click route, freeTick, trail, last trigger, cellSections, confirmSection, view rest…
};

}  // namespace dwe::game::field
```

On the network, each command is encoded with `WireWriter`: the tick (u32), the packed `FieldInput` (stick in two i8,
flags in one byte, optional `moveTarget`) and the actions (u8 count, each one a u8 kind and an i32 value).

## 5. Network

### 5.1 Channels

| Flow | Direction | Channel | Rate | Content |
|---|---|---|---|---|
| Commands | client → host | "inputs" (unreliable) | every tick | `PlayerCommands` of the last 3 ticks (redundancy against losses), with their tick number. |
| Own position | client → host | "inputs" (unreliable) | 20 Hz | Position, heading and animation of the client's player (§5.2). |
| Snapshots | host → client | "inputs" (unreliable) | 20 Hz | Per visible entity: id, position, heading, animation and frame. Delta against the last confirmed snapshot. Plus the game clock and the state of the two partners that the HUD shows. |
| Events | host → client | "control" (reliable, ordered) | when they happen | Map change, dialog opened/advanced/closed, battle start and end, shared menu, game to join, disconnection. |
| Actions | client → host | "control" (reliable, ordered) | when they happen | The `actions` that cannot be lost (battle command, dialog choice); they also go in the commands, and the host discards duplicates per tick. |

Estimate: about 20 entities × ~20 bytes × 20 Hz ≈ **8 KB/s** download, and quite a bit less upload.

### 5.2 Movement authority

In the first version, **each client moves its own player** and sends the host its position.

- It is immediate on the client's screen and there is no need to correct positions when the reply arrives.
- The host checks that the position is possible (maximum speed and collision with the map). If it is not, it corrects it and
  tells the client, which jumps to the corrected position.
- Everything else belongs to the host: triggers, tiles, NPCs, story, partners and battle. The client stepping on an exit
  does not change the map until the host decides.
- Among friends, someone cheating is not a risk that justifies more complexity.
- **Players do not collide with each other (#438).** A player passes through the other players and their partners, and
  they through it, in every view: no one can block another by standing in the way, and a hidden body (a guest in a
  private scene) stops no one. Each player still stops at its own partner, at NPCs, at enemies and at walls
  (`Field::touchesOwnPartner`, `Field::playerTouchesSomeone`).

Later it can move to full host authority with prediction and reconciliation on the client, without changing the
rest of the pieces.

### 5.3 Joining a game

1. The host opens a room: a 4-letter code through the signaling Worker, same as versus.
2. The client enters with the code. Handshake with `Identity`: if the game version or the content does not match, it is cut
   off with a clear reason.
3. The host waits for the next **safe point** (field free, `savesWait` with no blocks). Meanwhile, the client sees
   "Waiting for the host…".
4. The host sends its `SaveFile` over the reliable channel, plus the map and the current positions.
5. The client loads the map in mirror mode and appears next to the host's player.
6. The snapshots begin.

Reconnection follows the same path (§5.10). If the guest leaves, their player and partner disappear at the next safe
point, and the host keeps playing alone.

### 5.4 Signaling, relay and rooms

The versus signaling Worker ([dw-signal](https://github.com/Indie-Modding-Games/dw-signal)) is used, with a new room type. The open-room cards
(#291 public directory, #292 explicit room state, #293 public games screen, #294 local
online profile and #295 TURN relay) serve co-op just as well, so they are **common ground**. Deploying the Worker or
enabling TURN still needs an OK.

### 5.5 Messages

Every message, its fields and their bounds are in `packages/protocol/netplay.yaml`, from which the build generates the
structs, the kinds and the codec (`packages/protocol`, `CoopProtocol.hpp`), and the signaling server's room list for the
game and the server alike. The table below is the first sketch; the schema is the reference. Protocol 21's wire format
did not change when the hand-written codec gave way to the generated one: the bytes it wrote are kept in
`packages/protocol/tests/codec/goldens`, and the tests check that the generated codec writes and reads them the same.

The schema also says which part of the game takes each message (`features:`: sync, training, events, world, battles,
trades, duels; the rest belong to the link). Each gameplay bridge (`CoopGameplayBridge`) routes what it receives by
`featureOf()` into that feature's queue, and the part reads it with `receive(feature)` or `drain(feature)`, so a new
message needs its line in the schema and nothing else in the bridge. The parts that talk to the other players take
them as one `CoopPeerSet` (`coop/bridge/CoopPeerSet.hpp`: each peer's id and bridge), built by `peerSetOf()`. The
lobby and the battles tell the app's co-op glue what happened as typed events on the co-op feature's own bus
(`CoopLobbyEvents.hpp`, `CoopBattleEvents.hpp`), and the glue drains it where it used to ask, so the order inside the
frame stays the same; a battle the guest's story hands over reaches co-op as `StoryBattleHanded` on the game's bus.

A type byte at the start of each message, in the range `0x60–0x6F` (versus uses `0x10–0x14` and lockstep
`0x40/0x41`).

| Type | Name | Channel | Direction | Content |
|---|---|---|---|---|
| `0x60` | `Hello` | reliable | both | `Identity` (protocol, game version, `contentHash`), player name. |
| `0x61` | `Welcome` / `Refuse` | reliable | host → client | assigned id, or the reason for refusal (version, content, room full). |
| `0x62` | `JoinState` | reliable | host → client | The host's `SaveFile` at the safe point, map and positions. Split up if large. |
| `0x63` | `Commands` | unreliable | client → host | `PlayerCommands` of the last 3 ticks. |
| `0x64` | `OwnPose` | unreliable | client → host | Position, heading and animation of the client's player. |
| `0x65` | `PoseFix` | reliable | host → client | Corrected position when the client's is not possible. |
| `0x66` | `Snapshot` | unreliable | host → client | Tick, game clock, entities (delta against the last confirmed): every player and partner, then the map's NPCs (#419), and (protocol version 27) who rides its figures. HUD of the two partners. |
| `0x67` | `SnapshotAck` | unreliable | client → host | Last snapshot received, for the deltas. |
| `0x68` | `Event` | reliable | host → client | Map change, dialog, battle start and end, shared menu. |
| `0x69` | `Action` | reliable | client → host | An action that cannot be lost (it also goes in `Commands`; the host discards duplicates per tick). |
| `0x6A` | `Leave` | reliable | both | Exit reason. |

The heartbeat and the timeouts are those of `CoopLink` (§4.6), with the same values as versus.
A side busy with a long load (its frame loop stalled) keeps its links alive: the transport sends the
heartbeat on its own while the game does not poll it, for up to 90 s (`LinkTimeouts::busy`), so a load longer
than the 8 s of silence drops nobody, and a game hung past that is still dropped. A guest whose host goes quiet
shows "Waiting for" and its name instead of a frozen screen.

The snapshot's game clock above was never built: the world's clock reaches the guests with `WorldClock` (`0xC0`), and
who trains with `TrainingStatus` (`0xC1`), both from protocol 11 ([training in a shared world](coop-training.md), #365).
Since protocol 17 every course goes through the host's session table: `TrainingAsk`, `TrainingAnswer`,
`TrainingReport` and `TrainingTable` (`0xC8`-`0xCB`, [robust sessions](coop-training.md), #460). The **Training** tag
reads that table.

The weather is the host's too (#455, protocol 17). The field's weather is a pure function of a seed, the area and the
game hour, weighted by the seasons when that option is on. The guest's copy of the host's world brings the seed, but
each game rolled with its own seasons option, so one could see rain while the other saw sun. Now `WorldClock` carries the
host's roll: its weather seed and whether its seasons weigh the rolls. A guest's field rolls that on every map it walks,
the host's or another, so both see the same rain, snow, fog or clear sky and the same changes at the same hour. A guest
that joins late or comes back hears it with its first clock, and a change on the host is told at once. Whether the
weather and the seasons' colours show at all stays each player's option.

A player's name follows its game (#499, protocol 25). A profile with no name shows the language's default ("Player")
on the other players' tags. Now an unnamed profile takes the tamer of the save the player already chose, or else of the
save played last, when it opens or joins a room. A name that only becomes known later, when the game begins, goes with
`PlayerName` (`0xD5`, reliable): a guest tells it to the host, which sets the link's name and the roster's, so the
other guests hear it with the next roster; the host tells it to each guest. A profile with a name never sends it.

### 5.6 Saves in co-op

Co-op never changes or breaks either player's single-player saves. The rule:

- **Only a game the room starts is a co-op game.** The host's start (its own save, picked for the room) and the
  guest's start (the host's world) join the room. A game loaded from the title while a room is still open stays
  single-player: the guest is not added to it and it sends nothing (`PlayStart::coop`, `PlaySession::coopGame`).
- **The host saves its own game, as a single-player game.** The quick save, the save machine and the autosave write
  the host's slot as always. Nothing of the guest reaches that save: the guest's body and partner live only in the
  field, and no save section reads them. A save the host writes during co-op is the same file it would write alone,
  and it loads in single player like any other.
- **The guest's game saves nothing of the host's world.** Its game is a copy of the host's world in memory with the
  guest's **own** sections in it: its partner, the partner's moves, the species it raised, its bag with its bits and
  its duel cards and packs (`CoopGuestOwnSections`, `hostWorldWithGuestPartner`). It has no save storage (no autosave,
  quick save or save machine) and the copy names no slot, so nothing can take a slot of the guest's disk as its own.
  The pause menu's save and quit say what happens, and a notice says it as the game starts
  (`online.coop.guest_not_saved`, `save.coop_guest`, `save.coop_guest_quit_confirm`).
- **The guest's player page is its own (#463).** The copy also keeps the guest's tamer name, play time and tamer record
  (the `tamer` section: level, raised count, merit) and its own player-page triggers (medals, the key items, the raised
  species), so the player page and the partner sheet show the guest's, never the host's. Those triggers are local
  (§5.8), so the host's world never overwrites them. They still stay out of what goes home (below).
- **The guest takes its own progress home (decision 4, phase C4).** Those four sections go back into the slot the
  guest brought its save from; the rest of that slot stays exactly as it was on disk.
- **The host's variant rules.** The copy keeps the host's game mode, so a guest plays the host's
  [game variant](game-variants.md) whatever its own save's. When the two differ, the guest's start notice says so, and
  the host hears which player brought the other one (`online.coop.player_other_variant`); both compare the saves they
  already exchange (`coopSaveMode`). The guest's progress still goes home when its save's variant takes everything the
  host's can give (Folder Mode from a Classic Enhanced world, `game::modes::takesProgressFrom`,
  `online.coop.guest_other_variant`); otherwise nothing goes home and the save stays as it was
  (`online.coop.guest_other_variant_kept`), so a Classic Enhanced save never takes in what Folder Mode's rules made.
  The egg choice after the last life is the guest's own: it follows its save's variant and its own option, so a
  player whose partner dies picks its Digitama as in its own game (#451). While the box waits for the pick, the
  others' battles on that map go on; the death and the rebirth scenes still hold them.

**What goes home and what never does.**

| Goes home | Never goes home |
|---|---|
| The partner: stats, HP and MP, age, lifespan, lives, care (hunger, toilet, sleep, mood, sickness), evolution, its counters | The story, the triggers and variables, the medals and the player page's key items (story triggers) |
| The moves it knows and has equipped | The map, the place it stands, the clock and the weather |
| The species it raised (the evolution section) | The host's bag and bits: the guest never had them, its game played with its own |
| Its bag and its bits, as its game left them: what it bought with its own bits, picked up (a granted claim), got in a trade or used | The tamer's record, the cards of the card book, the shops' stock and everything else of the host's world |
| Its duel cards, its decks and its packs: what it bought with its own bits, its luck and how many packs each shop has left for it (each player has shelves of their own) | |

The guest played with its own bag and bits from the start, so bringing them home is the bag it walked out with; the
host's money is never in it. Bits a battle on the host gives go to the host's world, as before (§6.1).

**When it is written** (`CoopGuestHome`, `apps/game/src/coop/lobby/CoopGuestReturn.hpp`). The app looks at the guest's
game once a second at a safe point (nothing busy, no save waiting, no trade open: `PlaySession::coopGuestSave`), and
keeps the newest one:

- **the bag changed** (a trade, a claim, a purchase): written at once, so a crash cannot leave a traded item in two
  games;
- **only the partner changed** (a battle's growth, care): written at the next safe point 30 seconds after the last
  write (or the game's start), so a long game loses little to a crash without writing the slot every few seconds; a write that fails waits as
  long before the next try, and the game's end still tries;
- **the game ends**, whatever ends it: leaving to the title, the host closing the room, the link dropping (before
  going back to the seat), quitting from the pause menu or closing the window (`AppFlow::setBeforeEnd`). A game busy
  at its end (a battle) writes its last safe point: what a battle left unfinished does not go home.

**How it is written safely.** The slot is read again first and must still be the playthrough the guest brought (same
start time, tamer and ruleset); a slot another game took meanwhile is left alone and the guest is told
(`online.coop.home_failed`). The returned partner must be one a game can leave (`checkReturningPartner`: every stat
within its limit, 9999 for HP and MP and 999 for the rest, the limits the original game clamps a partner's stats
to; HP and MP not above them; no negative lives, lifetime, age or weight), and a battle's result from
the host is applied only when its values are ones a battle can leave (`game::coop::spoilsInRange`: HP, MP and gains within those limits, care changes within ±100, at most 99 lives
lost and a day of battle at most), so a tampered or
broken host cannot write garbage into the guest's save. The first write of a co-op game keeps the slot as it was
beside it (`slot_NN.yaml.before_coop`), and every write keeps the previous one as the slot's usual backup
(`.bak`). The written save carries a note (`coop_return` section: the host's name and the partner) that the game shows
once its field shows after the load (`online.coop.came_home`, "Back from {name}'s world...") and the next save drops
(`SessionSaves::takeUnreadSection`); as the guest's game ends the HUD says it too (`online.coop.went_home`).

**Anti-dupe.** The host is the authority over every item that enters the guest's bag from the world (claims, §5.8;
trades, §6.2): a refused claim gives nothing. A return replaces the slot's bag with the game's bag, it never adds to
it, so writing twice writes the same bag. A guest that drops and comes back to its seat (§5.10) brings the save it
took home (`CoopScreen::keepBrought`), not the one it brought first, so nothing it took home comes in twice; a guest
that restarts its game joins with the slot as it was last written.

- **The host's slot never sees the guest.** The host's slot holds its last save, which never had any guest state in
  it, and loads alone as before.

Tests: `packages/session/tests/coop_saves_tests.cpp` (a host's save with a guest in the field is the single-player
save, and loads at the host's place; the return's note is taken once), `apps/game/tests/coop_guest_profile_tests.cpp`
(the guest's copy names no slot), `apps/game/tests/coop_guest_return_tests.cpp` (what goes home and what never does,
another playthrough or a partner out of range left alone, when it is written, the backups, a rejoin bringing the save
it took home), `packages/game/coop/tests/BattleMessageTests.cpp` (spoils out of range) and
`apps/game/tests/app_flow_tests.cpp` (a guest's game is never saved to a slot; only the room's games are co-op).

### 5.7 Shared world: authority, players and maps

What the first co-op builds of §5.2 and §5.3 do today (#353, #354, #355, #356, #358). It works for up to 4 players
(`game::coop::MaxPlayers`): player 0 is the host, guests are 1 to 3, and nothing names a fixed second player.

**Who decides what.** The host's `WorldAuthority` (`packages/game/coop`) holds the session: who is in it (the player
registry), the map the group is on and every player's newest valid transform.

| State | Owner | How the others learn it |
|---|---|---|
| Who is in the session, their partner species | host (`WorldAuthority`) | `Roster` on every change |
| The group's map, exits and arrivals | host | `PlayerCorrection` with the exit it came in by |
| A guest's own position | the guest, checked by the host | `PlayerState`, refused or corrected when impossible |
| The host's position, NPCs, story, clock, battles | host | snapshots (§5.1) and events |
| How a remote player is drawn | each game, locally | interpolation (below); it never writes the authority |
| What players change in the world (chests, triggers, doors, ground items, poop piles) | host | `WorldChange`, `WorldSync`, `GroundItems`, `PoopPiles` (§5.8) |

**Messages.** Three kinds join the table of §5.5 and take the place of its `OwnPose` and `PoseFix` sketch (protocol
version 4):

| Type | Name | Channel | Direction | Content |
|---|---|---|---|---|
| `0x70` | `PlayerState` | unreliable | client → host | Player id, sequence (the guest's tick), the correction epoch it follows, map, position, heading, motion and (protocol version 27) the figure the player rides. Every 3 ticks. |
| `0x71` | `PlayerCorrection` | reliable | host → client | Where the host puts that player: map, position, heading, the exit for a map change, and a new epoch. |
| `0x72` | `Roster` | reliable | host → client | Revision and, per player, id, name and partner species. |
| `0x73` | `PartnerForm` | reliable | client → host | The guest's partner species now (protocol 14, #412). |

**Transform sync.** The guest moves its own player and reports it. The host takes a state only when the link owns that
player, it is newer than the last one taken (late, duplicated and reordered packets are dropped), it carries the
newest correction's epoch (no state from before a correction or a previous map), it is on the group's map, and it
is reachable from the last valid pose at the player's top speed. A body that would stand in a wall on the host's map
is not driven there. After 3 refusals in a row the host sends the player back to its last valid pose, so both sides
agree again. A guest-side jump (a script's `place`) is one of those refusals: it is corrected, not adopted.

**Maps (decision 2 of §6).** In «Together» the group goes where the host goes; «Free roam», the room's default, is in
[co-op free roam](coop-free-roam.md). The guest's own exits are held
(`Field::holdExits`); when the host changes map, every guest gets a correction with the new map, the exit and the
host's spawn spot, and arrives there exactly. Its partner arrives next to it, as on any map entry, and a correction on
the map it already stands on (a join, a reset) brings the partner along too (`ActorSpacing::placePlayerWithPartner`). States
from the old map or epoch are refused, and the guest reports nothing while it travels. Each player still has its own current map: a remote player on another map is neither drawn
nor driven, and is shown again when it arrives.

**The zone notice (#356).** Before a guest follows the host to another map, its game waits
`CoopGuestWorld::ZoneLeadTicks` (45 ticks, 0.75 s) with the notice `online.coop.host_changed_zone` ("{name} went to
another area", the host's name) up, then fades. The lead starts once per change (`CoopGuestWorld::takeZoneChange`
gives the map and the correction's epoch for a skin that wants its own look) and waits while the guest's own map
change runs. Joining, a room reset on the same map and being brought back after a guest's own story warp show no
notice and do not wait. The guest reports nothing during the lead, as during the trip. A field notice open on the
guest (a sickness, a medal, a level change) never holds the trip: it goes away while the guest follows the host
(`AwardScreen::holdsField`) and opens again once it walks on the new map, so the guest never stays behind on a black
screen and misses the host's battles there.

**Interpolation (#358).** Remote players and their partners are drawn from a short buffer of timed states
(`PoseTrack`): 100 ms behind the newest one, blending between the two around that moment. A late state that is still
ahead of the playback fills its place; one already played, or repeated, is dropped, and a straggler from the map before
a change never takes the track back there. A gap extrapolates for at most 100 ms and then holds; when states come
again the track catches up from where it held within the 100 ms delay instead of jumping. A step longer than the
sender could have moved in the time between two states (2500 units a second plus 64, on the sender's clock) is a
teleport, such as a warp inside a map, a script putting a character somewhere or a correction, and is drawn as a jump,
never a slide; a map change starts the track over. A sender whose clock paused is picked up again without a slow
catch-up. The host draws guests this way, and guests draw everyone from the host's snapshots, timed on the host's
clock. Drawing is presentation only: it never changes what the authority holds. Every entity and player state also
carries the sender's teleport count (bumped by each `scene::place`, wrapping at 32, in the motion byte's free bits;
protocol 21): a state whose count changed is a jump whatever the distance, so a teleport inside a long loss snaps too
(#439). Audit: [#358](audits/358-audit.md).

**The partner's form (#412).** Each partner lives and evolves in its owner's game only, so its form travels like the
roster's names. The host lists its own partner's species in the roster on every tick it changes; a guest tells its own
with `PartnerForm` while the roster lists another, once a second until it does (a form sent before the host's play
read the link is told again). The host takes the form as the link's player's, bumps the roster's revision and sends
it to everyone; each game then loads the new model in place of the old one, on the host's field body and on every
guest's drawing, so no game keeps the old form or draws two. The partner's stats and condition are its owner's game's:
a battle takes them from there when it starts (§6.1).

**What a script plays (#420).** A gym course, a scene or a talk plays clips on the player and the partner instead of
their motion's. Snapshots and guest states carry that clip (the original's animation id and how many times a script
started it, so a push started again plays again) with protocol 14. A guest's states also carry its partner's place and
the clip a script plays on it, on every report (#411: before, only while its game held the partner): the host draws the
guest's partner there, smoothed on a track of its own as the body is, instead of running a follow of its own that
drifted away from the guest's. A battle that starts places that partner where its player sees it, and other guests see
it there in the host's snapshots. A guest that sends no partner gets the follow as before. A partner reported more than
2000 units from its player is not drawn there. A clip a script no longer plays leaves nothing behind: the body goes
back to its motion's clip on every machine.

**What the game's own scenes play (#456).** Eating, a praise or a scold, a toilet, the sleep, an item used on the
partner and the fishing's poses are no scripts: the game's scenes hold those clips on its player and partner. The same
`action` of the snapshots and guest states carries them too (a script's clip goes first), with how often each started,
so the other players see them as the owner does. No protocol change.

**The map's NPCs (#419).** Each game used to walk its map NPCs on its own, so a wild one stood, chased and left
differently on each screen. With protocol 14 the host's snapshots also list its map's NPCs, id `0x100` plus the slot,
after the players (none when they do not fit in one datagram). On a guest standing on the host's map, every NPC the
snapshot lists stands where the host's does and moves its way, as smoothly as the players; a script of the guest's own
game holding or animating one still comes first. One the host no longer has (a battle took it off, a story change made
it leave) leaves the guest's map once it has been missing for a second while no script runs there, so nothing stays
behind. On another map, during a map change or a co-op battle, or with no link, the guest's NPCs walk on their own;
during a battle of the guest's own game they are its fighters and stand where that battle puts them. A guest watching
the host's battle still takes off the NPCs the host no longer has (those that run off at the battle's start), so after
the win both maps hold the same ones.
They react to the host's player, as the host's game sees them; an NPC only the host has is not added on the guest.

**Lifecycle.** A guest joins when its handshake completes: it gets the lowest free id, a body and partner in the
host's field next to the host, a correction to that spot and a new roster. It leaves on `Leave`, a dropped link or a
crash: its record, body, partner and buffers go on both sides, and the roster drops it. When a co-op game ends on
either side (return to title, quit), that side sends `Leave` and closes the room; a guest whose host left goes back
to the title. A player who comes back joins as new, with a clean state.
Closing the window counts as quitting (#416): the game sends `Leave` to everyone and the room's last notice before it
shuts down (at most 1.5 s), and a link that said goodbye keeps its transport for a second (`CoopLeaveFlush`) so the
goodbye gets through instead of the others seeing a dropped link and trying to rejoin. A public room's host repeats
its room's state to the directory every minute (`net::RoomRefreshEvery`), so the entry of a host that crashed or lost
its line leaves the list within three minutes.

**Presence.** `WorldAuthority::playersOn(map)` (host) and `CoopHostView::playersOn(map)` (guest, the bridge's `hostView()`, from the
latest snapshot) say which players stand on a map, for systems that need the others nearby (battles, shared
objects).

Tests: `packages/game/coop/tests/authority_tests.cpp`, `packages/game/coop/tests/replication_tests.cpp`,
`apps/game/tests/coop/world/`, `apps/game/tests/coop_replication_tests.cpp`,
`apps/game/tests/coop_npc_mirror_tests.cpp`,
`packages/game/coop/tests/pose_track_tests.cpp`,
`apps/game/tests/coop_snapshot_interpolation_tests.cpp`, `apps/game/tests/player_registry_tests.cpp` and the
co-op cases of `packages/game/field/tests/OtherPlayersTests.cpp`.

### 5.8 Shared world interactions

Every game of the session runs its own copy of the host's world (§6.1), so what one player does to that world has to
reach the others' copies, or a chest one player opened stays full for the rest (#357). The host is the only one that
applies a shared interaction to the world; the others' games ask, and are told the result.

**What is shared and what is local.**

| Interaction | Kept as | Shared or local | How it travels |
|---|---|---|---|
| Story triggers set by any player: events played, NPCs recruited, shops opened, doors and mechanisms opened for good | story triggers | shared | `WorldAsk` → host → `WorldChange` |
| Story variables (counters a script keeps) | story variables | shared | same |
| Chests | their story trigger | shared: one player gets the item, and the chest shows taken (drawer out) in every game at once | a guest's take is an `ItemClaim`, answered by `ClaimAnswer`; then `WorldChange` |
| Items lying on the ground (the map's random items, battle drops) | the host's ground | shared on the host's map: every game there shows the host's ground, and an item goes to one player only | `GroundItems` from the host; a guest's pick-up is an `ItemClaim` |
| Doors and mechanisms a script moves while players watch | live map edits (object flags, closed cells) | shared with the players on that map; on the next visit the map's head script rebuilds them from the shared triggers | `WorldAsk` → host → `WorldChange` |
| Medals, raised species, the player page's key items (rods) | story triggers | local: each player's own | never sent |
| A script's freeze, the talk facing trigger, the next map's name | story variables and a trigger | local: they follow that player's own scripts | never sent |
| Rewards a script gives once per player: the meat farm's days since its last meat (Palmon's and the farm's daily meat, #421) | story variables (`player_own_variables` in the story rules) | local: each player gets its own meat once a day | never sent |
| The canyon shop's job: customers served, the tally and its meter, each turn's result, the halfway line (#423) | story variables and a trigger (`player_own_variables`, `player_own_triggers`), the tally and the haggle | local: each player runs its own job; one player opening the shop never moves the other's meter | never sent |
| What a script hands to the engine's routines right before the call: a map object and its animation, a mood bubble's character and face, the bird's map and entrance (variables 247 and 248); the scratch roll in 110 (the Toy Mansion's doors roll it on map entry, scripts 142 to 144) | story variables (`player_own_variables`) | local: no script reads them back, so another player's call never changes them under a running script | never sent |
| The bag, bits, the partner and its care, menus, dialogs on screen, the camera | session systems | local | never sent (battles: §6.1) |
| Poop piles the partners leave on the field | the host's `poop_piles`, every map's | shared: every game shows the host's piles of the map it stands on, a pile any partner leaves shows in every game on that map, and a pile is eaten or scooped up once (the host grants each scoop, so two players never take one pile; score, bag and achievements stay each player's own); what leaving or eating one does to the partner and its stats stays its player's own | `PoopPiles` from the host; a guest's pile left or eaten is a `PileAsk`, an eat answered by `PileAnswer` |

The local facts come from the story rules (`StoryCoopShares::playerOwnTrigger` and `playerOwnVariable`): a ruleset that
moves the freeze or the talk facing to another number moves them too.

**How it works.** After every tick each game compares its story with what it last agreed with the session
(`CoopStoryBaseline`): what its own scripts and systems changed is its news. The host's news only needs telling, as
its game is the world. A guest sends its news as a `WorldAsk`; the host's `WorldLedger` drops an ask it took already
(each guest numbers its asks), keeps only the shared part, takes map edits only for the map the session is on,
applies what changes its world, and sends every guest a
`WorldChange` with the next revision, the player whose interaction it was and the new values. A guest applies a change
once (`WorldReplica`: a revision not newer than the newest taken is dropped), and what it applies from the host is
never sent back as its own. Values are absolute (a trigger set, a variable's value), so applying one twice is applying
it once. When two players change the same fact at once the host's order decides, and every game ends up with the
host's value.

**Taking an item.** A chest or an item on the ground could be taken by two players at once, so a guest's take asks
first. When the guest confirms, its item notice stays up (a chest's drawer is already out) and its game sends an
`ItemClaim`: the chest's trigger, or the ground item's slot and id. The host answers each guest's claims in order and
once (a claim sent again is dropped): granted while the chest's trigger is unset or the item still lies there with that
id, and then it sets the trigger or takes the item off its ground and tells everyone as usual. Only on a granted
`ClaimAnswer` does the guest's game put the item in the bag; refused (or with no answer for ten seconds) the guest gets
nothing and the notice says another player took it (`online.coop.item_gone`). The host takes at once, as in single
player, so its take within the same round trip comes first; a take that finds the item gone while its notice was open
gets the same notice. On a map the host is not on, a guest's ground is its own and needs no claim. Single player never
claims. The host's ground list replaces the guest's ground but keeps its length, so the slot a guest's open notice holds
stays readable after the host's list dropped its item (a granted take of the last item used to read past the ground and
crash the guest, #414).

**Poop piles.** The host's world holds every map's piles, as in single player (`poop_piles`, the care rules' limits).
The host's partner leaves and eats piles at once, as in single player. A guest's partner leaves its pile on its own
screen at once (with the cloud) and its game sends a `PileAsk`: the host puts the pile on that tile of that map, or a
random step away if one lies there already. A guest's partner that eats piles walks to one and plays its eat clip as
usual; then its game asks the host (`PileAsk`) and holds the partner until the `PileAnswer`. Only a granted answer
eats: the partner gets the host's pile's size (its care effects, `handleEatingPoop`, on its own stats); refused (another
partner ate it first, the host's within the same round trip included) or with no answer for ten seconds, the partner
eats nothing. The host answers each guest's asks in order and once. Whenever a map's piles change on the host, every
guest gets that map's list (`PoopPiles`), which replaces that map's piles in its game; each game draws only the piles of
the map it stands on. A guest that joins, and every guest when the host enters a map, gets a list that restarts its piles
first and then one for each map that has some, so a pile its copy of the world kept from before is gone. The piles are
the host's world, so they are in its save and never in a guest's. Single player is unchanged.

**Events start once (#417).** Each game runs its own story, so two players who talk to the same NPC used to both
play its event, each with their own name, and both start its battle. While a player's game plays an NPC's event (a
section a touch or a talk started, until the script ends), that NPC is held: a guest tells the host with `EventStatus`
(`0xC2`, protocol 14), the host tells every guest about everyone's, its own included, and every other game on that map
drops its own touches and talks with the NPC meanwhile. Once the event ends its story changes reach the others as
usual, so the next player who talks to the NPC sees what the event left. A player who leaves lets its NPC go. NPCs
that share a script id (a map's wild NPCs of one species) are held together. Two touches within the same round trip
can still both start.

**Joining late and changing map.** A guest that joins gets the whole shared story (`WorldSync`, in parts that fit a
datagram) and the host's ground; every guest gets them again when the host enters a map. The sync carries the host's
revision, so a change already in it is not applied again.

**Room resets (#422).** A script's warp back onto the map the group is on reloads it: a trial room starts over this way
(the Centarumon forest's path, the arrows' route and its gates). Every load of the host's map takes a revision of its
own, and each `WorldAsk` says the newest revision the guest's game had taken (`seen`). What a guest asked for that map
before it saw the reload (a step on the old path, a gate its script moved) is overtaken: map edits are dropped and facts
are told back to everyone with the world's value, so nothing of the old room survives the reset. A fact another player
changed after the revision a guest had seen overtakes that guest's ask the same way; a player's own earlier change never
overtakes its later asks. A guest the reset brings back (a `PlayerCorrection` with an exit on the map it already stands
on) loads the map again as the host did, instead of only being put at the host's spot with what its scripts left there;
the host's map edits that come while it loads wait for the load to end. A guest's asks from the map the group left keep
their facts.

**Saves (§5.6).** The world is the host's: what a guest changes in it is in the host's next save, like anything the
host does. Nothing of the world goes into the guest's own save: only its partner and bag go home (§5.6).

**Messages** (protocol version 5, range `0x90–0x9F`):

| Type | Name | Channel | Direction | Content |
|---|---|---|---|---|
| `0x90` | `WorldAsk` | reliable | client → host | The guest's ask number, the newest host revision it had taken (protocol version 14), its map and the edits (trigger, variable, map object, closed cells). |
| `0x91` | `WorldChange` | reliable | host → client | Revision, the player it came from and its ask, the map, the edits. |
| `0x92` | `WorldSync` | reliable | host → client | Revision, part, and a run of triggers (bits) and variables. |
| `0x93` | `GroundItems` | reliable | host → client | The host's map and map load, and each item on the ground: id, slot, item, cell and place. |
| `0x94` | `ItemClaim` | reliable | client → host | The guest's claim number, chest or ground item, the chest's trigger or the item's slot and id, the map. |
| `0x95` | `ClaimAnswer` | reliable | host → client | The claim number and whether it was granted. |
| `0x96` | `PoopPiles` | reliable | host → client | A map, whether it restarts the guest's piles (protocol version 15), and each pile on it: tile and size. |
| `0x97` | `PileAsk` | reliable | client → host | The guest's ask number, left or eaten or (protocol version 17) scooped up with the poop cleanup, the map, the tile, and a left pile's size (protocol version 15). |
| `0x98` | `PileAnswer` | reliable | host → client | The ask number, whether the eat or (protocol version 17) the scoop was granted, and the pile's size (protocol version 15). |

**World changes shown at once.** A map's head section decides on load which characters stand on it, from the story's
triggers and variables (a recruited character is gone, its helper stands in its place, a shop keeper comes by day). The
scene that changes the fact also changes the screen in the game that ran it (the recruit scene takes its NPC away
itself), but the other games only get the fact. So `dwx extract` writes `field/npc_spawns`: every NPC the head
sections spawn, with the condition that leads to it (the same conditions as the script warps, plus the byte test of a
variable). When a shared fact changes, `CoopNpcPresence` compares each NPC's condition on the current map before and
after it: an NPC whose condition stops holding leaves (as the recruit scene does), and one whose condition starts
holding comes in (as the next load would place it). It waits for the map to finish loading and for any running script,
and drops what came before the current map load (that load already read the new facts). The head section is never run
again.

- **Another player's change** moves NPCs both ways. Some heads keep a count or roll a die while they place NPCs (File
  City's visitors: at most three, some picked at random), so whether such an NPC stood there on load is not known from
  the story alone (`section_writes`). Those still leave when they stand on the map and no way through the head places
  them any more; they never arrive at once, since the count or the roll could have left them out.
- **This game's own change** only brings newcomers, once its scene is over: the recruiter sees the helper come as the
  others do, and a shop opened in town gets its keeper at once. What the scene left standing stays until the next
  load, as in the original. Single player is unchanged: it never follows anything.
- **Mods.** A mod that changes a map head in Lua (`story/000.lua` or a story patch of script 0) writes the document
  again with `dwx script-warps --spawns <file>` ([script warps](script-warps.md#from-the-lua)), as it does for its map
  changes; without it the base pack's document stays in use.

Not covered: NPCs that a map's own scripts place or move (a scene's walk, the map's entry routine showing or hiding
objects), conditions the extraction cannot read (a forget or a loop in the section, a stat other than a variable byte),
and content extracted by an older dwx (the NPCs then follow on the next load, as before). Only the map's live edits
travel otherwise; anything else a script does on screen stays in the game that ran it.

Tests: `packages/game/coop/tests/world_state_tests.cpp`, `apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (a host and two
guests over encoded messages), `apps/game/tests/coop_npc_presence_tests.cpp` (a recruit on either side over a real
`CoopLink`, the recruiter's own helper and a visitor the count leaves undecided),
`packages/game/field/tests/npc_spawns_tests.cpp`, `apps/dwx/tests/script_warps_command_tests.cpp` (the spawns derived
from the Lua, a mod's patch included), the MAPHEAD case of
`packages/formats/tests/ScriptWarpsTests.cpp`, the co-op case of
`packages/game/field/tests/field_items_tests.cpp` and of `packages/session/tests/StoryAdapterEventsTests.cpp`; the piles:
`apps/game/tests/coop_poop_piles_tests.cpp` (a host and two guests over real links: piles left on either side, one
pile eaten by two partners at once, a late joiner and a new map) and the shared piles case of
`packages/game/partner/tests/toilet_tests.cpp`.
### 5.9 Rooms of four and the sync diagnostics

What #352 and #359 add (protocol version 7, kinds `0xA0`–`0xA2`).

**Rooms.** A co-op room seats the host and up to three guests. The signaling Worker keeps such a room open while the
host waits ([dw-signal](https://github.com/Indie-Modding-Games/dw-signal), "Rooms of up to four"): the host holds one link waiting for the next guest, each
guest pairs with one of them, and the room never relays one pair's signals to another. In the game,
`CoopConnection` owns one `CoopLink` per guest, welcomes each with the lowest free id (1 to 3) and lets one guest
leave the lobby without closing the room. Once the game starts, a room of three or four keeps a seat waiting
(§5.10): late joiners and guests coming back get in while the others play on. Rooms of two (versus, older games)
work as before: the room takes nobody else once the game starts, and ends with its guest.

**Lobby.** `CoopScreen` keeps each guest's ready mark and save apart; the host starts once every guest in is ready,
and sends the same save to all of them. The host tells every guest who is in the room:

| Type | Name | Channel | Direction | Content |
|---|---|---|---|---|
| `0xA0` | `Lobby` | reliable | host → client | Capacity (2 to 4) and, per seat taken, id, name and state (connected or ready). |
| `0xA1` | `SyncWatch` | reliable | host → client | Whether the host watches the sync (#359). |
| `0xA2` | `SyncReport` | unreliable | client → host | While watched, twice a second: report sequence, the newest snapshot tick, snapshots lost and late, and where it holds every player. |

The rooms screen shows four rows in every skin: free, taken, the host with its crown, ready marks, and a guest whose
link is still connecting (`online.member.<n>.arriving`).

**Play.** On the host every guest has its own gameplay bridge, controller and body: its commands move its own player
(`GuestFieldIntent`), its states reach the authority under its id, corrections and rosters go only to it, and each
gets the snapshots with its own command acknowledgement. A guest draws everyone from the snapshots and tags each other
player (`coop_hud.tag.<n>.*`); the tags and its own partner's need bubble hide while this player's game menu, partner pages or
a question box are open, the notices that can wait (a player's zone, the training lead) hide with them and come back whole, one after another in order (a player's newer zone takes the place of the older one), and the HUD's
notices last their seconds of the game's ticks, not of the window's frames. Every guest's link carries its own battle messages: any guest can start a battle, and
every free player on that map fights in it ([co-op combat](coop-combat.md) §12). A bridge drops the messages no part of
the play reads (a lobby's ready, a save's chunks) instead of queueing them, so a peer that keeps sending them grows
nothing on the other side.

**A player leaving while the others play.** Its link alone ends; the other guests keep theirs (`room_tests.cpp`). The
host takes it out of the roster at once, but a battle it fights in keeps its bodies until that battle ends, on the host
and on every guest (`CoopGuestWorld::keepsBodies` with `BattleMirror::fighting`): a guest no longer drops them the
moment the roster loses them, so their partner never borrows this guest's own partner's body. A battle's `BattleBegin`
takes any player as its starter; before, the check stopped a battle that the third or fourth player started from going
out. Audit: [#352](audits/352-audit.md).

**Sync diagnostics.** A developer tool behind the console (F1), which only opens with the developer tools on. A build
configured with `DWE_COOP_SYNC=OFF` (the default of a package, `DWE_PACKAGE`) leaves it out: its host never asks and its
guests never report. `coop_sync("on")` on the host tells every guest to report; `coop_sync("trace")` does the same and
also logs every report, player by player, next to where the host has that player; `coop_sync("report")` prints the
whole picture once and `coop_sync("off")` stops it. While on, the log says when a player changes map, when snapshots or
commands are lost or come late, and when a guest holds a player somewhere else (another map, or farther than 600
units) for more than two seconds, and again when it is back in sync. Every such line starts with the host's time and
world tick. The report lists every player's authoritative place (the host's own in its field, each guest's newest
valid state as the authority took it) and, per guest, what it holds, how many world ticks it is behind and what it
lost. Audit: [#359](audits/359-audit.md).
`coop_fell("<player>")` (same console, host only) fells that player's partner in the host's co-op battle, so the ally
countdown and the Aim of the bag can be checked without a long fight.

Tests: `packages/game/coop/tests/sync_watch_tests.cpp`, `apps/game/tests/coop/connection/` (four seats),
`apps/game/tests/coop_sync_tests.cpp` (2, 3 and 4 players headless over lossy links, converging, and one guest cut off
from the snapshots diverging alone) and the seat tests of
[dw-signal](https://github.com/Indie-Modding-Games/dw-signal) (`test/`).

### 5.10 Joining and rejoining a game in progress

What #352 and #356 add (protocol version 10, no new kinds: fields on `Hello`, `Welcome` and `Lobby`).

**Seats while playing.** A room of three or four keeps one host link waiting for the next guest after the game
starts, as it does in the lobby (even while every seat is taken, or the Worker forgets the room and the seat a leaving
guest frees finds `no-room`). The host's room option "open to new players" (on by default, `online.set_open_to_join`)
decides who takes it: open, anyone with the code or the listing; closed, only a guest coming back to its seat (any
other gets `RejectReason::Closed`, `room_closed` on the guest's screen). The signaling Worker lists such a game as one
to join while it has a free seat and is open ([dw-signal](https://github.com/Indie-Modding-Games/dw-signal), "Games in progress"); the rooms screen shows it
with its player count and the "game in progress" mode text.

**A late joiner** goes through the usual path: `Hello`, `Welcome` with the lowest free id, the lobby (`Lobby` says the
game is under way, `playing`) and its ready mark with its own save. The host then answers with the live world instead
of the start save: the field's current save (`PlaySession::reportSave`) as `HostSave` chunks and `JoinState`, so
the guest starts from where the game is now. On the host its gameplay bridge is attached only then, and
`CoopHostWorld` takes it in as a guest of any game: the world sync of §5.7/§5.8, the correction that puts it next to
the host and its partner spawned. The host sees a "joined" notice with its name. Where a name is shared (everyone
keeps the profile's default one), the notices and the duel menu add the player's place in the room after it, «Player 2»
(#444). The other players and their partners are left out of this player's own stones game (curling), as in its other
scenes of its own.

**A returning guest.** The host hands every guest a seat key in its `Welcome` (`seatKey`, random per seat). A guest
keeps it with the room code; when its link drops (silence or disconnect, not the host closing the room), it goes back
to the rooms screen, rejoins the same code with the key in its `Hello` (`rejoinKey`) and readies again with the save it
brought before. Within the grace window (`CoopRejoinGrace`, 5 minutes) the host gives it the same player id and key
back. The guest also writes the key into its settings (`coop_seat`), so a game restarted after a crash comes back to
its seat too. The key is the only proof: a guest without it (another machine) joins as a new player even
with the same name, so nobody who happens to share a name (the default "Player") takes a dropped seat. A guest whose
old link is still open (the host has not noticed the drop yet) takes its seat over with its key, and the old link is
closed. Past the grace window
it is a new player. A departed guest's id is held during the window, so a late joiner takes another free one; when no
other seat is free, the oldest held seat goes to the player joining now, so a held seat never makes the room «full»
(#444).

**Seat counts.** The signaling server holds a seat for a pair that said `done` only until the host next tells how many
guests it holds, or for 30 s (its game link may still fail). The host tells it again whenever one of its seats ends,
with or without a guest getting in, and a count told while its waiting seat's socket still connects goes once it opens,
so a failed rejoin no longer leaves the room «full».

**Where they stand.** A guest who joins or comes back stands on the nearest free spot around the host
(`GuestPlayers::addNearHost`: ring by ring, clear of the walls, the host pair, the NPCs and the other players and their
partners), the same search a map change uses to put everyone near the host, so three players who join one after the
other stand side by side instead of on one spot.

**In the game** (protocol version 12, UI API 0.27). The host's co-op settings live in the options' Game tab: "Open to
new players" (`coop_open_to_join`, on by default) is the room option above, kept in the host's settings: every room it
hosts starts with it, and switching it in the middle of a game applies at once (the Worker's listing follows with the
next seats notice). The room screen's own switch changes the option too. The host's `Lobby` also carries its co-op
difficulty (`difficulty`), so the room screen shows it to the guests before they ready (`online.current.coop_difficulty`).

**What is left out.** The returning guest plays from the host's world as any late joiner; its partner and bag are
the ones it took home when its link dropped (§5.6). Rooms of two keep closing their seat at
start (versus has no game to join).

Tests: `packages/protocol/tests/codec/CoopCheckTests.cpp` (fields round trip), `packages/game/coop/tests/LinkTests.cpp`
(admission through real `CoopLink`s),
`apps/game/tests/coop/connection/` (join at 2→3, drop and rejoin by key, no seat back without the key, taking a seat over, a closed game, the grace
window), `packages/engine/net/tests/signal_tests.cpp` and the game-in-progress tests of [dw-signal](https://github.com/Indie-Modding-Games/dw-signal) (`test/`).

## 6. Game decisions

Proposed on 2026-11-16 with a recommendation each; this is how they were built.

| # | Question | As built |
|---|---|---|
| 1 | What does the guest bring? | Their character and **their partner** from their own save, as a visitor in the host's world (§5.6). |
| 2 | Shared map? | Yes: the group goes where the host goes. A guest's own exits are held and the host's map change takes everyone (§5.7). Each game still knows its own map, so a player who is still loading is simply not drawn. The room option «Free roam» lets each player go its own way ([co-op free roam](coop-free-roam.md)). |
| 3 | Battle | **Every partner fights.** Whoever starts it, every free partner on that map joins, up to four (§6.1, [co-op combat](coop-combat.md) §12), and the enemies scale with how many fight ([co-op difficulty](coop-difficulty.md)). |
| 4 | Progress | The story, the triggers, the money and the world are **the host's**, saved in the host's own slot as single-player (§5.6). Every player's changes to that world go through the host (§5.8). The guest plays with its own partner, moves, raised species and bag with its bits, and takes them home to its own slot when it leaves and at safe points meanwhile (C4, §5.6); nothing of the host's world goes with them. |
| 5 | Pause and menus | A menu or Start's pause is that player's only, the host's too (#415): while others share the world it holds only that player's input, and the world, its clock and its battles go on for everyone. A battle that starts closes the game menu of whoever has it open. The host's scripts and full screens of its own (a talk, the gym's menu, a shop, the fishing) no longer stand the world's clock either: its partner stands and lives that time once let go ([training](coop-training.md) §4.8). Alone, menus, scripts and the pause stop the game as in the original (`shared_pause.hpp`). |
| 6 | Dialogs and scenes | A player's scripts run in that player's game: its dialogs and scenes are its own, and the others keep playing. What a scene changes in the world reaches the others through the host (§5.8), and the NPCs it brings or takes away show at once in every game. |

### 6.1 Battles (decision 3)

The guest runs its own copy of the host's world, so a battle both players share has to run in one place. It runs on
the **host's simulation**:

- **When it is shared (ticket #351).** Only while the other player stands on the same map. The guest hands its
  script's battles to the host only while the host's last snapshot names the guest's map (and no map change is under
  way); anywhere else the battle is the guest's own, solo, exactly as in single player, and nothing waits for the
  host. The host's battles are shown only to a guest on that map that is not in a solo battle of its own. Both sides
  ask the session's presence query (§5.7, `coopPlayerHere`): the host's authority, which also refuses an ask from a
  guest it does not place on its map, and the guest's newest snapshot.

- **Who fights.** The partner of the player whose map script started it (a wild enemy touched, an NPC talked to, a story
  fight). A battle the guest's script asks for goes to the host as `BattleAsk` (map, the enemies' NPC slots with the
  joiners already rolled, the fixed-fight and predefined flags, and the guest partner's fighter: species, stats, HP, MP,
  charge mode, equipped moves, condition, known moves). The host starts it with that visiting partner standing where the
  guest's partner stands in its field (`session::BattleRequest::visitor`); the host's own partner takes no part.
- **One battle at a time.** The shared world runs one battle, so one encounter never makes two. An ask while one
  runs is refused as busy (`BattleRefused`): the guest's script gets "not started", as when a battle cannot start in
  the original, and the guest is pulled into the running battle as its helper. An ask the host cannot take yet (it is
  in a screen, scene or script, a map change, the end of a battle, or its presence query does not place the guest
  there yet) waits on the host, at most `BattleAskWaitTicks` (10 seconds), and starts as soon as the host is free; one
  that waits longer is refused as busy. Only an ask from another map than the host's is refused as not here, and the
  guest's game then runs that battle itself, solo. So the guest never fights alone an encounter the host could still
  start, and one encounter is never fought twice. While its ask waits the guest keeps its partner offered, so a battle
  the host starts meanwhile takes it as an ally, not as a helper. Every battle the host starts on the guest's map (its
  story's, a tournament's) is shown to the guest the same way.
- **What the other player sees.** The host sends `BattleBegin`, then a `BattleFrame` every 3 ticks (phase, current
  order, the orders available, whether the bag can be used, the fighters' HP and MP, and every held figure: place,
  heading, clip and its start), then `BattleEnd`. The guest's field holds and draws its own actors where the frames put
  them; its `battle` screen shows the fight as the host's own HUD in its skin (the partners' current orders and status, its own
  partner's finisher gauge and Folder plate included, from the host's intro on), and the `coop_battle` screen only the end box.
  A helper's camera turns to the battle when it begins and comes back when it ends.
- **What each player can do.** The starter gives the orders (the strip's commands, the finisher) and closes the end
  box; the others see whom they wait on in its place (`Waiting for <name> to continue...`, `BattleMirror::waitingFor`)
  until the starter closes it. The end box's headline says how the battle ended (victory, defeat or a retreat; the
  frame's outcome, `coop_battle.outcome`), not the invitation the battle started with. Both can throw an item **from their own bag** (the guest's item leaves its bag; the host's game lends one and
  throws it) and **cheer** (a press of the finisher's charge). On the host, a guest's battle blocks the host's strip and
  finisher button; its bag works. The screen's buttons take the mouse, or the arrows and confirm; the field's extra
  button calls the finisher for the starter and cheers for the helper.
- **Who touched it.** On the host, an enemy that walks into the guest's body is only blocked by it: the guest's own game
  runs that touch and asks for the battle, so the host's script never starts it with the host's partner.
  The other way round, while the host fights on the map a guest left (or never joined) that battle on, the battle's
  enemies touch no one in that guest's game, and when the battle takes them off the map an event they started there
  ends with them (#444).
- **Rewards and defeat (decision 4).** Bits and drops go to the host's world. What the battle leaves the fighting
  partner (HP, MP, stat gains, learned moves, care, lives lost, injury, counters) goes back to the guest in `BattleEnd`
  and the guest's game applies it as its own battle's result, defeat included (its lives and its scenes). The NPCs the
  battle took off the map go in `BattleEnd` too, so both fields drop them.
- **Disconnection.** If the guest drops in its own battle, its partner fights on alone on its last order (its own call
  from then on) and nothing is sent back; the host keeps watching and helping and can close the end box. If the host
  drops, the guest's waiting ask becomes a solo battle of its own game, and the battle on screen goes (its script gets
  "not started"); nothing is left holding.

**Both partners fight together** (protocol version 6, [co-op combat](coop-combat.md) §12). When the guest's partner is
on the map where the host's encounter starts and is not busy (the guest sends `BattleOffer` when that changes), it
joins the host's battle as an **ally**, after the enemies: the guest's role is `ally`, it orders its own partner and
throws at it, and its partner's result comes back in the spoils. A partner away or busy is left out and its player
helps as above. Each partner runs or is knocked out on its own; the team loses only when no partner is left.

**No battle while a partner dies.** In the original no encounter starts while the death and the egg's rebirth play: the
death script holds the player, so no talk or touch reaches a battle. In co-op no battle starts while the partner of the
host, or of a guest on its map, dies or waits to be reborn (the death's scene runs or waits; the guest's offer says so):
the host's story battle is refused and its section ends where it stands, with no flight back to the previous screen
(the NPC can start it again), a guest's ask waits and is then refused because a partner is reborn, and a dying guest's
own story ends its section the same way. The player who asked sees a notice that the battle waits for a partner's
rebirth. A guest whose own partner dies stays on its wake map, out of the host's moves, until the
rebirth script ends; then it follows the host again. A death section that a map change drops before it runs is asked
for again while the partner stays dead. A death, an evolution or a lost life's scene is this player's own: the other
players and their partners are not drawn on its black stage and darken with its scenery. Single player is unchanged.

Limits of this first version: the techniques' effects, the damage numbers and the status marks are drawn only on the
host; the guest sees the fighters move and the life bars. Tournament fighters that are not map NPCs are not drawn on
the guest. A helper's item is drawn thrown from the host's tamer. The enemies jump to the host's places when the battle
starts (each game simulates its own NPCs until then). Drops fall only in the host's world. A battle no longer waits for the
host's menu or pause (#415). A battle another player watches or fights in keeps the original speed: the host's
quick battle (`battle_speed`) speeds up only its own battles, since the guests animate the frames at 1x. On the host,
a guest's battle shows the host's bag, revive countdown and finisher gauge for the partner the host commands. In the
field a partner is not stopped by another player's body (a tamer still is), so a partner left on another tamer after a
battle walks off it instead of being placed behind its player.

The battle messages (each guest's link carries its own):

| Type | Name | Channel | Direction | Content |
|---|---|---|---|---|
| `0x64` | `BattleAsk` | reliable | client → host | The guest's ask number, map, the enemies' NPC slots, the fixed-fight and predefined flags, and its partner's fighter, with (protocol version 17) the stance it starts a Folder battle in. |
| `0x65` | `BattleBegin` | reliable | host → client | Battle number, starter, the ask it answers, map, the enemies' NPC slots, every fighter's species, fixed fight, the allies' players, whether it is a Folder battle and (protocol version 15) every fighter's four equipped move ids, the enemies' empty, which name the partners' orders on the guest's HUD and (protocol version 17) a friendly duel's rival, whose partner is the starter's only enemy. |
| `0x67` | `BattleRefused` | reliable | host → client | The ask number and why (busy, not here, failed, a partner is reborn). |
| `0x68` | `BattleFrame` | unreliable | host → client | Battle and frame number, phase; for the guest's own partner (the fighting one for a helper) its current command, the strip, the bag, and (protocol version 15) its finisher gauge's progress and goal and, in a Folder battle, its plate (active order with phase and progress, commit, waiting orders with their targets, target, stance, defense bar and capacity, break seconds, the last order's notice); whether a finisher charges; every fighter's HP, MP, maxima, down, revive seconds and (protocol version 15) current order, stance, status and whether its HP bar shows and (protocol version 16) whether it ran off; the held figures; the items thrown; (protocol version 15) how the battle ended, once it has. |
| `0x69` | `BattleAction` | reliable | client → host | A command, an order, a stance, a cheer, the end box's close, or an item thrown with the partner it flies to (fighter plus one, 0 for its own or the fighting one). |
| `0x6B` | `BattleEnd` | reliable | host → client | Outcome, the NPCs that left the map, bits, and this guest's partner's spoils. |
| `0x80` | `BattleOffer` | reliable | client → host | Whether the guest's partner can join the host's battles, and as what fighter (with, from protocol version 17, the stance it starts a Folder battle in); (protocol version 15) whether it dies or waits to be reborn. |
| `0x81` | `DuelAsk` | reliable | client → host | (protocol version 17, #458) The player this one challenges to a friendly duel. |
| `0x82` | `DuelAnswer` | reliable | client → host | The duel's number, whether the challenged player accepts and, for a no its game gave by itself, why (battling, busy, asleep, reborn). |
| `0x83` | `DuelCancel` | reliable | client → host | The challenger calls its challenge off. |
| `0x84` | `DuelState` | reliable | host → client | The duel's number, its two players, whether it is asked or fighting, and the seconds left to answer. |
| `0x85` | `DuelClosed` | reliable | host → client | The duel's number, how it ended (won, draw, refused, expired, cancelled, left, failed, apart, battling, busy, asleep, reborn), the player it is about (the winner of a won one) and both players. |

### 6.2 Item trades (#360)

Two players of the same co-op game hand each other items. Money, partners and the shops' trades stay out.

- **Asking.** A player walks up to another one on the same map (at most 500 units apart, five collision cells) and
  presses `trade` (T; the pad's right stick press). The hint under the other player's tag shows the key while it can be
  asked. The other one gets a box to accept or refuse; the asker can call the ask off. A player in a battle, a screen,
  a scene or another trade is busy; an ask for a player who cannot see it now waits and the HUD says so once.
- **The table.** The `coop_trade` screen (the item trader's three columns, in every skin) shows the player's own bag,
  what it gives and what the other gives, with amounts, and each side's ready mark. Confirm puts one more of the focused
  bag item on the table or takes one back; `tab_next` (E) says ready; `cancel` (Ctrl) calls it off. The mouse clicks
  the rows and buttons. Every change of either offer takes both ready marks back, and a ready names the offers'
  revision, so a ready for something older is ignored.
- **What can be given.** What the original lets the player throw away and sell (`droppable`); key items stay. At most
  8 kinds and 999 of each per offer.
- **Who referees.** The host runs `game::coop::TradeBroker` for the whole session: it numbers each trade, keeps the
  two players' offers, checks that both are still near, free and on one map, and closes a trade when one of them
  leaves. Each player's game keeps its own bag (`TradeParty` on every player, the host's own fed locally) and only that
  game changes it; the host never writes a guest's bag.
- **Doing it.** When both are ready on the same revision the trade freezes (no change or cancel is taken) and the
  broker asks both games to check their side (`TradePrepare`: what it gives, what it gets). Each answers with its bag's
  check (`Inventory::canSwap`: it has every item, and what it gets fits). Only when both are fine does the broker send
  `TradeCommit`; each game then swaps in one step (`Inventory::swap`, all or nothing, nothing lost to a full stack)
  and says so. A side that fails at that point, or a player who leaves after the commit, makes the broker send
  `TradeRevert` to whoever may have swapped, which swaps back (what the bag took meanwhile stays; only if that no
  longer fits does the bag go back to its slots before the swap). The reliable lane keeps the revert after the commit,
  and a commit or revert for a trade a game no longer holds is ignored, so no item is doubled or lost.
- **Only between bags.** A trade moves items from one player's bag to another's and never touches a chest or the
  ground: taking an item from the world still goes only through the host's claims (`ItemClaim`, §5.8), so a trade is
  no second way to take one.
- **History.** The broker keeps the last 32 closed trades and their outcome; a message for a closed trade id does
  nothing.
- **Saves.** The host's side is the host's game, saved as single-player (§5.6). The guest's bag is its own, and goes
  home to its slot right after the trade closes (§5.6), so a traded item is never in both games' saves.

**Messages** (protocol version 8):

| Type | Name | Direction | Content |
|---|---|---|---|
| `0xB0` | `TradeAsk` | client → host | The player asked. |
| `0xB1` | `TradeAnswer` | client → host | Trade id, accept or refuse. |
| `0xB2` | `TradeOffer` | client → host | Trade id and the whole offer (items and amounts). |
| `0xB3` | `TradeConfirm` | client → host | Trade id, the revision it confirms, ready or not. |
| `0xB4` | `TradeCancel` | client → host | Trade id. |
| `0xB5` | `TradeState` | host → client | Trade id, its two players, phase, revision, both offers and both ready marks. |
| `0xB6` | `TradePrepare` | host → client | Trade id, what this side gives and gets. |
| `0xB7` | `TradeCommit` | host → client | Trade id: swap now. |
| `0xB8` | `TradeRevert` | host → client | Trade id: undo the swap. |
| `0xB9` | `TradeReply` | client → host | Trade id, step (prepared or applied) and the bag's check. |
| `0xBA` | `TradeClosed` | host → client | Trade id, outcome (done, refused, cancelled, left, busy, apart, missing, untradeable, no room) and who caused it. |

All of them go on the reliable lane.

Any two players of a room of up to four trade, two guests included: the host's game reads each guest's trade messages
from that guest's own link (the link says who sent them) and sends the broker's mail on the link of the player it is
for (its `CoopPeerSet`), so two guests trade through the host.

Limits: the host trusts a guest's check of its own bag (the guest's game is a copy it runs itself).

Tests: `packages/game/coop/tests/trade_tests.cpp` (the whole flow, ready marks and stale revisions, refusals, busy,
apart, full bags, missing and untradeable items, a failed swap reverted, players leaving before and after the commit,
four players in two trades and foreign messages), `packages/game/coop/tests/TradeMessageTests.cpp` (the codec and
directions), `packages/game/inventory/tests/bag_tests.cpp` (the swap) and `apps/game/tests/coop_trades_tests.cpp`.

## 7. Phases

The plan as written on 2026-11-16. C0 to C3 are built (§5, §6.1; every partner fights since #377); of C4 the names
over the players (`coop_hud.tag`) and the guest's progress back to its own game (§5.6) are built.

| Phase | Content | Closing criterion | Time |
|---|---|---|---|
| **C0, no network** | `PlayerCommands` and the three controllers; screens by actions; `FieldPlayer`; camera and off-screen test outside the renderer; `PlayerRegistry`. | The single-player game does not change (story chain green). A test with two scripted players in the same `Field` (only in tests, never as a local mode). | 2–3 weeks |
| **C1, see each other walk** | `game/coop` with handshake, joining at a safe point, snapshots, `WorldMirror`, own movement validated by the host. | Two PCs on the same map see each other walk, each with their partner behind, with simulated losses. | ~2 weeks |
| **C2, interact** | NPCs and tiles per player, replicated dialogs, group map change, menus without pause, disconnection and reconnection. | A stretch of the story played between two PCs. | ~3 weeks |
| **C3, battle** | According to decision 3 (§6.1). **Done, first version:** host-run battles for both players when they share a map (solo otherwise, #351), the other player's view, help and orders, rewards back to the guest, disconnection in battle; then both partners (#374) and every partner (#377). | A story battle won in co-op. | 2–6 weeks |
| **C4, guest** | The guest's progress back to their game (**done:** §5.6), names over the players, latency indicator, polish. | The guest returns to their game with what they earned. | — |

### 7.1 Tests

| Level | What is tested | How |
|---|---|---|
| Unit | Message codecs (round trip), `RemoteController` buffer (losses, duplicates, disorder), validation of `OwnPose` | doctest in `game/coop` |
| Simulation | Two `FieldPlayer` in the same `Field` with `ScriptedController`: partners that follow their owner, per-player triggers, group map change | doctest in `game/field` and `session` |
| Local network | Host and client in the same process over `net::loopback`, with simulated loss and delay | doctest in `game/coop` |
| Game | Two instances of the game on the same PC (two virtual screens) joined by a room; autotest route in each | new script next to `story-chain.sh` |
| Regression | The single-player game does not change | Full story chain green after each phase |

## 8. Risks

- **Scripts that assume a single player.** Solved by passing the id of the player who triggered the event (§4.4) and
  reviewing the scenes that move the player.
- **Transient state that is not in the save** (NPCs halfway along, running scripts). That is why joining waits for a
  safe point, and the live state travels in the snapshots, not in the save.
- **The render feeds the simulation** (`setCameraRest`, off-screen test). It is cut in C0.
- **Randoms outside `ruleset::Random`.** They do not affect the replica (only the host simulates), but it is a good idea to move them to the
  session's random so that replays are exact.
- **Cost of phase C3** if two partners are chosen in battle.

## 9. Open questions

- How to check that a guest's game was not tampered with. Today the `contentHash` of the handshake is all, as in
  versus.
- What the others should see of a scene only one player runs (§6, decision 6): today each player sees only its own.
- Whether the guest should take what it earned back to its own save (decision 4), and how without breaking its story.

## 10. How to resume

What is built, by ticket (the issues #351 to #362 are the player stories; they stay open as reference):

| Area | Where |
|---|---|
| Saves never touched by co-op (#350) | §5.6 |
| Authority, players, maps, interpolation (#353 to #356, #358) | §5.7 |
| Shared world: triggers, chests, ground items, poop piles, doors, NPCs shown at once (#357) | §5.8 |
| Rooms of four, sync diagnostics (#352, #359) | §5.9, [room browser](coop-browser-4p.md) |
| Joining and rejoining a game in progress (#352, #356) | §5.10 |
| Battles with every partner (#351, #362) and co-op difficulty (#361) | §6.1, [co-op combat](coop-combat.md), [co-op difficulty](coop-difficulty.md) |
| Item trades (#360) | §6.2 |
| The guest takes its partner and bag home (#355) | §5.6 |

What is left, as follow-ups:

- The guest's tamer record and cards stay in the host's world: only the partner, moves, raised species and bag go
  home (§5.6).
- One battle per map at once ([co-op combat](coop-combat.md) §12, task 12) and the optional battle mechanics of its §8.
- The NPCs that a map's own scripts place or move, and the spawns whose condition stays unknown (a random roll in the
  map head), still follow on the next load (§5.8, «World changes shown at once»).

To pick it up: the protocol's messages and what each version added are in `packages/protocol/netplay.yaml`; the game side starts in `apps/game/src/coop/`
(`world/CoopWorld.hpp` for the shared world, `lobby/CoopConnection.hpp` for rooms and seats) and the tests named at the
end of each section. Two games on one PC are the loopback harness of the co-op tests in `apps/game/tests`.

## 11. Related documents

- [Controls](controls.md) and [ADR 0014](../adr/0014-gamepads-and-input.md): action map.
- [Saving and loading](save-and-load.md) and [save](save.md): the `SaveFile` used for joining.
- [World and space](world-space.md): field coordinates.
- [net](../modules/engine/net.md), [versus](../modules/game/versus.md) and
  [signaling](../modules/services/versus-signal.md): the network that is reused.
- [field](../modules/game/field.md), [battle](../modules/game/battle.md) and [session](../modules/apps/session.md): the
  modules that change.
- [Co-op combat](coop-combat.md) (#362): every partner on one side, the next step after the first co-op battles.
- [Co-op difficulty](coop-difficulty.md) (#361): enemy scaling and rewards by the number of players.
- [Training in a shared world](coop-training.md) (#365): one world clock, the host's, and training without moving it.
- [Co-op free roam](coop-free-roam.md) and [ADR 0028](../adr/0028-co-op-free-roam.md): players on different maps of
  one world.
