# Co-op free roam (design document)

**Status:** design approved by the coordinator (2026-11-28); all phases (F1 to F5) built on branch
`feat/coop-free-roam`; free roam is the rooms' default since F5. ADR:
[0028](../adr/0028-co-op-free-roam.md). Builds on [online co-op](multiplayer.md) (§5.7, §5.8, §6), [co-op
combat](coop-combat.md) and [training in a shared world](coop-training.md).

## 0. What is asked

In co-op today the group goes where the host goes: a guest's own exits are held (`Field::holdExits`) and the host's
map change takes everyone (multiplayer.md §5.7, decision 2). Free roam lets two to four players split up: one talks to
Coelamon to recruit him while another pushes through Drimogemon's cave, each moving the same story forward on their
own side of the same world.

Fixed by the coordinator:

- It is a **room option** the host picks: «Together» (today's behaviour, the default until free roam passes a live
  round) or «Free roam».
- **One world, one clock** (the host's). The host stays the authority over the world: story triggers and variables,
  recruits and prosperity, chests, items on the ground, poop piles, saves. Each player keeps its own partner, bag,
  bits and lives, as today.
- Each player may be on any map. Players on the same map see each other and share battles as today; players on other
  maps show as a marker with their zone's name.
- Single player and «Together» do not change.

## 1. What the code already gives

Free roam is cheaper than it looks because co-op was never "the host simulates the guest's map":

- **Every game runs its own copy of the host's world** (multiplayer.md §5.8, §6.1). A guest runs its own scripts,
  dialogs, scenes, shops and training; only what is shared travels: facts (`WorldAsk` → `WorldLedger` →
  `WorldChange`), claims on items (`ItemClaim`), poop piles (`PileAsk`), event holds (`EventStatus`).
- **On a map the host is not on, a guest already runs it alone**: its NPCs walk on their own (`CoopNpcMirror` only
  mirrors the host's snapshot when it names the guest's map), its ground is its own (no claim), and a battle its
  script asks for is refused as `NotHere` and runs solo in its own game (§6.1). Today that only happens for the
  frames a guest is behind the host; free roam makes it the normal case.
- **Facts are not tied to a map.** `WorldLedger::take` keeps a guest's triggers and variables whatever map it asks
  from; only live map edits (doors, closed cells) are kept for the host's map (`AskVerdict::WrongMap`). Chest claims
  check the trigger, not the map. Pile asks name their map.
- **Event holds are per map** (`CoopEvents::heldBy(mapId)`), the clock is per world (`WorldClock`), and the guest's
  progress goes home by sections (§5.6) whatever map it stands on.

What stands in the way is only the "group goes where the host goes" glue:

| Glue | Where | Free roam |
|---|---|---|
| The guest's exits held | `net/CoopPeerSync.cpp`, `Field::holdExits(true)` on the guest | open |
| A state on another map refused | `WorldAuthority::accept`, `StateVerdict::WrongMap` | accepted: a map change of that player |
| Every guest relocated when the host's map changes | `CoopHostWorld::tick`, `placed_` cleared per map | only a reload of the same map (a room reset, #422) relocates, and only the guests on it |
| Every guest's body in the host's field | `net/CoopPeerSync.cpp` adds a body per peer; `Field::placeOtherPlayersNearHost` | only the guests on the host's map have a body there |
| The zone notice before following | `CoopGuestWorld::takeZoneChange`, `online.coop.host_changed_zone` | none: nobody follows; a zone notice per player instead |

## 2. Who simulates what

**Decision: a map is simulated by the games of the players standing on it.** The host keeps simulating its own map as
today. A map with no host on it is run by the guest's own game; when several guests share a host-less map, one of them
is the **map's lead** and the others mirror it (F3).

Why not the host off-screen:

| | Guest runs it (chosen) | Host runs every occupied map |
|---|---|---|
| Cost | None new on the host; the guest already runs its map | A second `Field`, `StoryAdapter` stage and NPC set per occupied map on the host; `FieldFeature` and the story are single-map |
| Latency | The guest's talks, touches and battles are local | Every talk and touch of a guest waits a round trip, as a remote screen |
| Cheating | The guest could forge facts, as it can today on the host's map; the ledger takes only shared facts | Harder to forge, but the guest is already trusted with its partner, bag and training (ADR 0024) |
| Determinism | Not needed: one game leads a map | Not needed either, but the host must run scripts it does not show |

The host stays the judge of what becomes the world: a guest's facts go through `WorldLedger` (shared facts only,
first come first served, overtaken asks dropped), its takes through claims and its piles through pile asks, exactly as
today. Checking a guest's facts against what its map's scripts can set is a hardening step for later (§9).

**The map's lead (F3).** Several guests on a host-less map would each walk their own NPCs, so one wild enemy would
stand in two places and could be fought twice. The host names one lead per host-less map: the first guest that
arrived (stable: another arrival never takes the lead away), then the next by arrival when it leaves or goes quiet
(unheard for 3 seconds and for 40 of the host's snapshot paces, `CoopHostWorld::LeadQuiet` and `LeadQuietPaces`, so
one slow frame on either side drops no lead). The lead's game simulates the map's NPCs and sends them to the host (`LeadNpcs`, the snapshot's NPC
encoding); the host relays them to the other guests on that map, whose `CoopNpcMirror` takes them as it takes the
host's snapshot. The lead's ground is the map's ground: the others see its list and claim through the host (§12). When the host enters a map, it becomes the lead there at once (its field loads the map from the world's facts,
as today; the guests there switch to mirroring the host's snapshot, which `CoopNpcMirror` already does when the
snapshot names their map). The host's field takes the lead's NPCs where the lead's game had them (F4, §13), so
nothing jumps.

## 3. Story scripts on a guest's map

Each player's scripts run in its own game (decision 6). Their effects:

| Effect | How it reaches the world | Conflicts |
|---|---|---|
| Triggers and variables (an event played, a recruit, a shop opened, prosperity) | `WorldAsk` → host's `WorldLedger` → `WorldChange` to every guest, from any map (built) | Host's order decides; values are absolute, so a repeated set is one set. A fact another player changed after the revision the asker had seen overtakes the ask and is told back (#422). |
| Player-own facts (rods, medals, the meat farm, the canyon shop's job) | never sent (`player_own_variables`, `player_own_triggers`) | none |
| A recruit already taken | The recruit's NPC stands on one map. On the same map, the event hold (#417) keeps a second player from starting it; on another map the NPC is not there | Two players on one host-less map before F3 could both start it within one round trip: the second set is the same value, so the world gets one recruit |
| Chests | `ItemClaim` by trigger, any map (built) | first claim wins, `online.coop.item_gone` for the second |
| Items on the ground of a host-less map | the guest's own ground (built) | before F3 two guests there each see their own random items; the lead's ground (F3) |
| Doors and mechanisms (live map edits) | F1: kept in the guest's own game only (`AskVerdict::WrongMap` on the host); F2: the ledger takes edits for the asker's map and sends them to the players on that map | per map load, as #422 |
| Warps a script makes (a scene sends the player to File City) | the guest's own map change; free roam accepts the new map | none |
| Money and items given by a script | the player's own bits and bag (built, §5.6) | none |
| Partner changes (evolution, death, rebirth) | the player's own (built) | none |
| Cutscenes | the player's own (built); its NPC changes reach others through facts and `CoopNpcPresence` | none |
| A flag one script needs while another changes it | the guest's replica takes the host's change between ticks; a running section reads the replica as alone | a fact changed under a running scene is the same as the host's change today |

**Group maps.** Some places change the game for everyone at once, so the group goes in together. They are listed in
the story rules (`coop_group_maps`, map patterns as the story lock's): in the base rules Mt Infinity (`mgen01`–`mgen10`,
`mgen98`, `mgen99`) and the ending (`tend*`). In free roam a guest's exit or script warp into a group map is refused
while the host is not on that map, with the notice `online.coop.group_map`; the host goes in first and the others
follow. Jijimon's house (`room08`) and the boss gates are not group maps: their scenes are each player's own and their
effects are facts.

**Host-only, whatever the map.** Saving the world (the host's slot), the world's clock (its sleep, its scripts' time
skips), joining and the room's options stay the host's, as today.

## 4. Clock and time

- One clock, the host's (`WorldClock`, coop-training.md §4.1), whatever map each player is on. Nothing changes.
- **Sleeping:** the host's sleep moves the world; a guest's sleep waits in the dark for the world's morning
  (`SleepScreen`, coop-training.md §4.5). Unchanged.
- **Training:** each game runs its own course; the partner pays its hour on the world's clock (#446 lets the player go
  after the animation). Unchanged.
- **Shops and screens:** a guest's own screen stands its clock and catches up afterwards; the host's no longer stand
  the world (coop-training.md §4.8). Unchanged.
- **The host's map change** still stands the world's clock for its fade (coop-training.md §4.8, "What still stands it:
  a map change (it takes every player)"). In free roam it takes only the host, so it no longer stands the world (F2).
- **A guest's own cutscene** follows the world's clock and its partner lives that time once let go
  (`heldByOwnScript` in `SessionWorldClock.cpp`). Unchanged.

## 5. Battles

- **Per map.** A battle belongs to the map it starts on. On the host's map it is the host's, as today: every free
  partner on that map joins (`coopPlayerHere`, presence by map).
- **A guest alone on a host-less map** fights solo in its own game (`BattleRefused::NotHere`, built). Its partner's
  result is its own; its bits are its own; story triggers the battle sets (a boss beaten) go to the world as facts.
- **Several guests on a host-less map (F4, §13):** the map's lead runs the battle with the host's battle code
  (`HostBattles`) and the host relays the battle messages between the lead and the others on that
  map (`LeadBattle`). A wild enemy one guest fights is still not fought by another at the same time (F3: the host
  answers that ask `Busy`), so nobody gets a double.
- **The host's battle while a guest is elsewhere:** the guest is not in it (presence) and does not see it; its marker
  says the host fights (F2).
- **Enemies' beaten state.** Wild enemies come back on each map load in the original; a battle takes its NPCs off the
  map of the game that ran it (and of the others on that map through `BattleEnd`, or `NpcsGone` on a host-less map,
  F3). Story bosses are triggers, so they are beaten for everyone. No per-map respawn state is added.

## 6. Saving, going home, disconnects

- **Saving:** the host saves its own world as single player (§5.6). Guests' places are not in it. Unchanged.
- **Going home:** a guest's partner, moves, raised species, bag and bits go home at safe points and at the end (§5.6),
  whatever map it stands on. Unchanged.
- **A guest that drops** keeps its seat for the grace window (§5.10). F1: it comes back next to the host, as any
  joiner. F5: the seat keeps the guest's last map and place; a returning guest starts on the host's map (its copy of
  the world is the host's save) and the host sends it a correction to that map and place, so it walks on where it
  dropped. A group map, or the host's own map, puts it next to the host instead (§14).
- **The host drops:** the room ends, as today.

## 7. Network

Protocol **17** (from 16) carries F1 and F2, **18** carries F3; F4 and F5 move it on:

| Version | Change | Phase |
|---|---|---|
| 17 | `Lobby.roam` (`CoopRoam`: together or free); `RosterEntry.mapId` (where each player stands; the roster's revision moves when a player changes map) | F1 |
| 17 | `MapPlayers` (`0x74`, unreliable, host → guest): the players and partners on a host-less map, for the guests on it | F2 |
| 17 | `MapEdits` (`0x76`, reliable, host → guest): a map's live edits for a guest that comes to it; `WorldAsk` map edits for the asker's own map, kept per map by the host | F2 |
| 17 | `PlayerState.fighting`, `RosterEntry.fighting`: who fights, for the island map's markers | F2 |
| 18 | `LeadNpcs` (`0xD0`, unreliable, lead → host → followers): the map's NPCs; `RosterEntry.lead` | F3 |
| 18 | `NpcsGone` (`0xD1`, reliable, guest → host → the others there): the NPCs a battle took off a host-less map | F3 |
| 18 | `GroundTaken` (`0xD2`, reliable, host → lead): an item of the lead's ground another player was granted; `GroundItems` also guest → host (the lead's ground) | F3 |
| 19 | `LeadBattle` (`0xD3`, guest → host → guest): one battle message (`BattleAsk`, `BattleBegin`, `BattleRefused`, `BattleFrame`, `BattleAction`, `BattleEnd`, `BattleOffer`) wrapped with the other guest's id: the target on the way to the host, the sender on the way on; unreliable when it carries a frame | F4 |
| 20 | `TravelAsk` (`0xD4`, reliable, guest → host): «Go to» another player; the host answers with a `PlayerCorrection` to that player's place, or not at all | F5 |

**Snapshots keep their meaning:** the host's `Snapshot` is the host's map only, and its `mapId` tells a guest where
the host is (battles, NPC mirroring and claims read it that way). Players on another map are never in it: their place
comes in `MapPlayers` (F2) and their zone in the roster.

The F3 to F5 kinds have their own range (`0xD0`–`0xD4`) so they never meet the kinds other branches add below it; the
uniqueness test (`CoopCheckTests.cpp`) checks every kind byte.

**Bandwidth.** A snapshot is at most 1200 bytes at 20 Hz, about 24 KB/s per guest, as today. `MapPlayers` is sent only
to a guest that shares a host-less map with another player: two to three players, about 150 bytes, 3 KB/s. A lead's
`LeadNpcs` is at most one datagram at 20 Hz (24 KB/s up from the lead, relayed to at most two followers). Worst case
on the host, four players on three maps: 3 × 24 KB/s of snapshots plus 2 × 24 KB/s relayed, under 150 KB/s up. A
lead's battle frames go through the host as the host's own go to a guest (one frame every 3 ticks, trimmed to one
datagram), only while that battle runs.

## 8. UI

- **The room option.** The co-op settings in the options' Game tab gain «Exploration» (`coop_roam`: free, the
  default since F5, or together). The room screen shows it in the room's info (`online.info.roam`) for everyone and lets the host
  switch it before the game starts (`tab_next`, `online.set_coop_roam`). It is sent in the host's `Lobby` and fixed
  for the game once it starts.
- **Where everyone is.** In free roam the co-op HUD lists each player on another map with its zone's name (the map's
  loading name, as the world map shows it): `coop_hud.away.<n>.*`, under the minimap. Players on this map keep their
  name tags over their heads.
- **Zone notices.** When another player enters a zone with another name, «{name} entered {zone}»
  (`online.coop.entered_zone`), at most once every 10 seconds per player; a player that comes to this map says
  «{name} is here» (`online.coop.came_here`).
- **Group maps.** The refused way says `online.coop.group_map`.
- **Island map (F2).** In free roam the world map screen (M) marks where every other player is with their
  partner's portrait and their name, in red with «fighting» (`world_map.fighting`) while that player fights, and lists
  them in a corner.
- **«Go to {name}» (F5).** On the same island map, the companion key (or a click on a marker or on the list) picks the players in
  turn; with one this player may go to now, «{confirm} Go to {name}» shows (`world_map.go_to`) and confirm travels there:
  a map change to that player's map, beside it, only from a free field and into a group map only with the host there.
  A refused one says `online.coop.go_to_closed` (§14).

## 9. Phases

All phases land in one branch (`feat/coop-free-roam`) that merges into main once every phase is done. Each phase keeps
the build and the tests green and builds on the one before.

| Phase | Content | Tests | Live check |
|---|---|---|---|
| **F1** (done, §10) | Room option end to end (setting, room screen, `Lobby`, protocol 17). Guests' exits open; the authority takes states on any map; the host relocates nobody on its map change (only a room reset, for the guests on that map); the host's field holds only the bodies of the guests on its map. Roster with each player's map; HUD list of players elsewhere with their zone; zone notices. Group maps refused with a notice. Battles off the host's map solo (as built). | authority (any map, roster revision, together unchanged), host world (no relocation, reset relocation), whereabouts and notices, group gate, protocol round trip, story rules | Two PCs: split up, recruit on one side and walk a cave on the other; host and guest each see the other's zone; Mt Infinity refused for the guest alone |
| **F2** (done, §11) | Guests on a host-less map see each other (`MapPlayers`); live map edits per map; the host's map change no longer stands the clock; world map markers; the marker says a player fights | relay with two guests on one map, edits forwarded only to that map, clock | Three PCs: two guests together in a cave without the host |
| **F3** (done, §12) | Map lead: NPCs of a host-less map simulated by the lead and mirrored; the lead's ground; lead hand-over; a wild enemy fought by one guest at a time; protocol 18 | lead election and hand-over, mirror from a lead, engagements, the lead's ground claimed | Two guests fight the same wild enemy without a double |
| **F4** (done, §13) | Shared battles on a host-less map run by its lead, relayed by the host; co-op difficulty by the fighters there | lead battle over loopback links, disconnection of the lead | Two guests beat a boss together away from the host |
| **F5** (done, §14) | Rejoin onto one's own map; «Go to {name}»; a lead kept through slow frames; protocol 20; default switched to free roam after a live round | seat keeps the map, travel rules, lead hand-over by missed paces | Full live round of four |

**Risks.** Scripts that assumed the group moved with the host (a story warp of the host used to take everyone; now it
takes only the host). Map heads that place NPCs from facts another player changed elsewhere (`CoopNpcPresence`
handles the current map; the next load reads the new facts). Two guests on one host-less map before F3 each run their
own NPCs and ground. The host removing and adding guest bodies costs a model load per arrival (one guest a frame, as
today). A guest could forge facts from a map it is not on (as today on the host's map).

**Out of scope.** Separate clocks per player; per-player story progress; a dedicated server; moving the authority to
another player when the host leaves; local split screen.

## 10. F1 in detail

- **Protocol 17.** `game::coop::CoopRoam` (`Together`, `Free`), `Lobby::roam`, `RosterEntry::mapId`.
- **Authority.** `WorldAuthority::setRoam`: in free roam a state on another map than the host's is taken as that
  player's map change (no reach check across maps); the roster's revision moves whenever a player's map changes
  (`WorldAuthority::accept`, `setHostPose`, `relocate`), so every game learns where everyone is.
- **Host world.** `CoopHostWorld::setRoam`: in free roam the host's map change relocates nobody; a reload of the same
  map (a room reset) relocates the guests on it, as «Together» does. `CoopHostWorld::bodyWanted` says which guests have
  a body in the host's field (those reporting the host's map); `net/CoopPeerSync.cpp` removes the others' bodies and adds them
  back when they arrive, outside battles.
- **Guest.** Its exits stay open in free roam. Its own warps stand: the host takes its states on the new map.
- **Where everyone is.** `CoopWhereabouts` (`apps/game/src/coop/roam/CoopRoam.hpp`) turns the roster (guest) or the
  authority's records (host) into the HUD's list of players on other maps and the zone notices.
- **Group maps.** `coop_group_maps` in the story rules (`StorySectionRules::coopGroupMaps`); the guest's
  `StoryFieldLink` refuses an exit or a script's map change into one while the host's roster entry names another map,
  with `online.coop.group_map`.
- **UI.** `coop_roam` option (Game tab), `online.current.coop_roam`, `online_coop_roam` command, the room screen's info
  row and switch (the host presses E, the next-tab key, before the game starts; the choice is saved as `coop_roam`);
  strings in the nine languages.

Not in F1 (F2 onward, see §11): guests seeing each other on a host-less map, live map edits there, the map's lead, shared
battles away from the host, rejoin onto one's map, the world map markers.

Tests: `packages/game/coop/tests/authority_tests.cpp` (free roam cases), `packages/protocol/tests/codec/`
(lobby and roster round trip), `apps/game/tests/coop_roam_tests.cpp`, `apps/game/tests/coop/world/` (no
relocation on the host's map change in free roam, a reset still relocates), `packages/session/tests/StoryAdapterRulesTests.cpp`
(`coop_group_maps`).

## 11. F2 in detail

- **Guests together without the host.** The host keeps each guest's newest state (`CoopHostWorld::receive`) and, at
  the snapshot's cadence, sends every guest on a map the host is not on the states of the others there
  (`CoopHostWorld::mapPlayers`, `MapPlayers`); once nobody is left with it, one empty list says so. On the guest,
  `CoopMapPlayers` (`apps/game/src/coop/roam/CoopMapPlayers.hpp`) puts each player and partner on a track of its own,
  timed by that player's own sequence, with its clips (the w170 replication), and `net/CoopPresent.cpp` presents it
  instead of the host's snapshot while the snapshot names another map. A player in a scene of its own is not drawn; one
  the host has not heard for a second (a dropped link whose seat waits) is not relayed, so it never stands frozen.
- **Live map edits per map.** In free roam the ledger takes a guest's door or mechanism edits on the asker's own map
  (`WorldLedger::setRoam`); the change names that map and only the guests standing there move it. The host moves it
  in its own field only on its own map. `MapEditLog` keeps each occupied map's live edits (a door's newest flag, a
  closed rectangle once): a guest that comes to that map gets them (`MapEdits`, in batches), the host's field takes
  them when the host comes to a map the guests stand on, and a map nobody stands on any more is dropped, so it loads
  fresh as in the single game. «Together» keeps no log.
- **Figures** (protocol 27). A map's [figures](../formats/maps.md#figures) stand where the host says, in «Together» too:
  a guest's game asks (`WorldEditKind::MapFigure`, `MapFiguresHome`) and moves nothing until the change comes back, so
  no two games ever have different ones. The host refuses a place its field has no room for, or one asked before seeing
  the figure's last move. On a map it is not on it only knows that map's live edits: it refuses a point another figure
  took. A guest that loads a map with figures asks where they stand (`MapFiguresAsk`) and gets them as `MapEdits`; the
  changes of the maps it is not on go to its own `FigureStore` (`apps/game/src/coop/world/CoopFigures.hpp`). Two maps
  with [the same figures](../formats/maps.md#one-place-two-maps) share all of this: every figure edit names the map that
  declares them, apart from the doors' and the story's, and the question carries the number of the map the guest stands
  on, so the host keeps their live edits while anyone is on either.
- **Riders** (protocol 27). A player's state says which figure he rides (`PlayerState::riding`, the figure's number on
  the map that declares it); the host's snapshot lists who rides its map's figures and `MapPlayers` carries the rest. A
  seat belongs to the first player whose state the host took on it, and to the host when both got on in one tick
  (`apps/game/src/coop/world/CoopRiders.hpp`). A state on a seat somebody else has is refused
  (`StateVerdict::SeatTaken`): after three the usual correction puts that player beside the figure, off it and with
  nothing left to push. The host also refuses anybody else's move of a ridden figure. The seat is free with the rider's
  first state without it, from another map or from a scene of his own, and when he leaves. Every game draws a rider on
  its own copy of the figure (`FigureRiders`), so the two never part; a number it does not know seats nobody.
- **Clock.** The host's own map change no longer stands the shared clock in free roam
  (`SessionWorldClock::setRoamsFree`, `heldByOwnMapChange`): only its scripts do, as a guest's do.
- **Island map.** `WorldMapPlayer`, `worldMapPlayerMarks` (`apps/game/src/world_map.hpp`) and
  `WorldMapScreen::setPlayers` publish `world_map.players` and `world_map.player.<i>.*`; `WorldMapFriends` places up to
  three of them, side by side when they stand together, and the document draws their markers and the list. `RosterEntry.fighting` (from a guest's
  `PlayerState.fighting`, the host's battle screen and the shared battles' fighters) turns a dot red.
- **Late join, leave, come back.** A joining guest gets the roster and the story sync as before, then the edits of the
  map it reports. A guest that leaves is dropped from the relay and the edit bookkeeping; the others on its map get
  the shorter list. Coming back to a map that was left empty loads it fresh.
- **Not in F2 (F3):** the NPCs and the ground items of a host-less map stay each guest's own until the map's lead
  runs them; battles there stay solo.

Tests: `packages/protocol/tests/codec/` (`MapPlayers`, `MapEdits`, fighting flags, directions),
`packages/game/coop/tests/authority_tests.cpp` (fighting in the roster), `packages/game/coop/tests/world_state_tests.cpp`
(free roam ledger, `MapEditLog`), `apps/game/tests/coop/world/` (relay with two guests on one host-less map,
leaving, together unchanged), `apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (edits only on that map, on arrival, on the
host's arrival, dropped once empty), `apps/game/tests/coop_map_players_tests.cpp`, `apps/game/tests/world_map_tests.cpp`,
`apps/game/tests/coop_host_clock_tests.cpp`.

## 12. F3 in detail

- **Election and hand-over.** `MapLeads` (`packages/game/coop/src/CoopMapLead.hpp`) keeps every guest
  heard within a second in the order it came to its map; the first on a map the host is not on leads it. A lead that
  leaves the map, leaves the session or goes quiet (`CoopHostWorld::MapPlayersQuiet`) hands it to the next by arrival;
  coming back it queues behind. The host's map has no guest lead. The host elects at the snapshots' pace
  (`CoopHostWorld::mapPlayers`, through `CoopRoamMaps`) and the roster says who leads (`RosterEntry.lead`).
- **NPCs.** The lead's game sends its NPCs every 3 ticks while another player stands there
  (`CoopGuestWorld::leadNpcs`, `makeCoopLeadNpcs`); the host takes them only from that map's lead on that map and
  relays the newest to the others there. A follower's bridge plays them on a track of their own
  (`CoopHostView::presentedLeadNpcs`, dropped after a second without word) and `CoopNpcMirror` mirrors them as
  it mirrors the host's snapshot. The lead itself mirrors nothing: its NPCs are its own.
- **No double.** A guest on a host-less map shared with another guest asks the host for its battles too
  (`GuestBattles::setRoamShared`). In free roam an ask from another map is the guest's own battle even while the host
  fights (`HostMoment::roamsFree`, `NotHere` before `Busy`); the host notes which enemies that guest fights
  (`NpcEngagements`) and refuses another player's ask with one of them (`Busy`) until the first stops fighting,
  leaves the map or never shows a fight within 5 seconds. An NPC section another player's event holds is dropped
  first anyway (`CoopEvents::heldByOthers`), so in play the gate catches the touches that land together. Only the
  enemies a battle took off are told to the host (`NpcsGone`, `CoopGuestWorld::noteFought`, taken even while the
  battle's stage still hides the others), relayed to the others there and to whoever comes later while someone stays;
  a map left empty loads fresh. A follower's battle leaves the lead's other NPCs alone
  (`BattleScreen::setNpcsMirrored`): the ones off its screen do not leave the map, and after the fight only the
  enemies go.
- **Ground.** The lead's game lists its ground for the host (`CoopGroundTracker`, `GroundItems` guest → host); the
  host keeps the list of that lead (dropped when the lead changes) and sends it to the others there and to newcomers.
  A follower's `CoopGroundMirror` keeps the list of the map it stands on; a pick-up is claimed by the item's id and
  the host grants the first claim (`CoopRoamMaps::grant`), tells the lead (`GroundTaken`) and sends the shorter list.
  The lead's own pick-ups on a shared map are claimed the same way.
- **The host comes.** On the host's map its snapshot and ground win at once; the lead there stops leading.

Not in F3 (F4): battles shared between guests on a host-less map (each still fights solo), the lead's battle relayed
by the host, the NPC positions handed over when the host arrives (they jump to the host's once).

Tests: `packages/game/coop/tests/map_lead_tests.cpp` (election, hand-over on leave and drop, host's map, engagements),
`packages/game/coop/tests/BattleRefereeTests.cpp` (free roam judge), `packages/protocol/tests/codec/` (the
three kinds, `RosterEntry.lead`, directions), `apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (relay of the lead's
NPCs, NPCs gone even from a guest in battle, the lead's ground claimed by the other guest and by both at once,
hand-over, arrivals, empty map; a guest tells only its fought enemies and takes off the ones told),
`apps/game/tests/coop/world/` (the lead sends its NPCs only while shared),
`apps/game/tests/coop_gameplay_bridge_tests.cpp` (routing on host and guest).

## 13. F4 in detail

- **Who runs a battle.** On a guest, `CoopLeadBattles` (`apps/game/src/coop/battle_view/CoopLeadBattles.hpp`) picks its
  part each tick: on a free-roam map the host is not on and another guest shares, the map's lead runs the battles there
  and every other guest follows them. The lead's `HostBattles` plays the host's role with one relay link per other guest
  (`CoopBattleLink`); a follower's plays the guest's role with one link, to its lead. Elsewhere the battles go to the
  host as before. A part held while its battle runs, or while an ask waits, stays until that ends, whoever leads the map
  by then.
- **Relay.** Every battle message between them travels in a `LeadBattle` through the host, which passes it on only
  between two seated guests of a free-roam session. The lead sends exactly what the host would send (its own partner
  under the host's id); the follower swaps the host's id and the lead's on receipt (`swapBattlePlayers`), so the
  lead's partner is shown as the lead's. Frames are trimmed to one datagram. An ask that reaches a game that no longer
  leads is refused `NotHere` and the asker fights it on its own.
- **Allies and difficulty.** The lead places the other guests' partners from its field bodies, or from their drawn
  poses when they are not in its field (`CoopViews::coopStandingOf`). The battle scales with the host's co-op
  difficulty (a guest takes it from the lobby, `HostBattles::setSessionLevel`) and the guests on that map who do not
  fight help, as on the host's map (`CoopGuestWorld::playersOn`).
- **The lead goes.** A follower drops the lead's battle (`GuestBattles::hostLeft`, as when the host leaves) once the
  lead left the session, once another guest leads the map and the lead has been quiet for a second
  (`CoopLeadBattles::LeadQuiet`; any message of the lead counts as word, F5), or after 10 seconds without word anyway (`RunnerQuiet`); it is back in its field and
  the next battle there is the new lead's. A lead whose follower left goes on without it (`HostBattles::guestLeft`).
- **The host comes.** The host keeps each host-less map's newest `LeadNpcs` (5 seconds) and the NPCs a battle took
  off there (`CoopRoamMaps::handOver`). When its own map changes onto such a map, its field places each NPC once
  where the lead's game had it and keeps the gone ones off until the next load (`CoopHostWorld`, 60 ticks); then the
  host's NPCs are the map's and the guests mirror its snapshot. A lead alone on its map still sends its NPCs every
  30 ticks, so the host finds them where they stand.

Live check (host on room08, two guests away): the lead runs a wild battle and a story battle with the other guest's
partner beside its own or helping; both games end it together. Stopping the lead's game mid-battle hands the map to
the other guest, which drops the battle after a second and takes the next one. The host warping onto the map finds
the wild enemy where the lead had it.

Tests: `packages/protocol/tests/codec/` (`LeadBattle` round trips, wrong inner kinds, directions, the
kind's uniqueness), `packages/game/coop/tests/BattleRefereeTests.cpp` (the lead's partner shown as the lead's),
`apps/game/tests/coop_lead_battles_tests.cpp` (a lead's battle through the host to the other guest and its command
back, the relay only in free roam, a lost lead, refusal of an ask, guests that left),
`apps/game/tests/coop/world/` (the alone lead's NPC pace, the host taking a map over from its lead).

## 14. F5 in detail

- **Back in one's seat.** When a guest leaves a free-roam game, `CoopHostWorld::leave` keeps its newest pose as its
  seat's place if it stood on another map than the host's. The seat lasts while the room holds it (`CoopConnection::
  held`, the 5-minute grace) or the guest is on its way back (`keepSeats`, each frame); a world dropped with its last
  guest hands the places to the next one (`seats`, `restoreSeats`). A guest that joins again with that id is not put
  next to the host: the host's next tick sends it a correction to that map and place, and its body leaves the host's
  field. A place on the host's map, or on a group map (story.yaml: `coop_group_maps`, `setGroupMaps`), puts it next to
  the host as any joiner.
- **«Go to {name}».** The island map lists, for each other player, its id and whether this player may go to it now
  (`WorldMapPlayer::canGo`): this player is in a free field (no battle, no map change, no death scene) and
  `coopTravelOpen` says that player stands on another map that is open to it (a group map only while the host is
  there; the host goes anywhere). The pick sends `world_map_go_to` with the id; `PlaySession` closes the map and keeps
  it for `takeCoopGoTo`. The host goes there itself (`CoopViews::moveCoopSelf` to that player's newest pose); a guest
  sends `TravelAsk` and the host, after checking the same rules against its own records (the asker reports a free
  field, no move of its is pending), puts it there with a correction (`CoopHostWorld::travel`). A refusal shows
  `online.coop.go_to_closed`. Either way the arriving game stands beside that player, not on it: the nearest free spot
  a player's width and a step away, its sides first, with no wall between, facing it (`ActorSpacing::spotBeside`), and the
  partner after it. A guest knows a correction is that one because it lands on the map it asked for
  (`CoopGuestWorld::askedToGo`); the host takes its states from there as from any arrival.
- **Moves to another map.** A seat or a «Go to» sets the guest's whereabouts to the new map at once and keeps them
  there until its states carry the correction's epoch, so what it still reports from the old map on its way never
  puts a body back in the host's field (`CoopHostWorld::moveTo`).
- **Slow frames.** The host hands a map over only when its lead has been unheard for `LeadQuiet` (3 seconds) and for
  `LeadQuietPaces` (40) of its own snapshot paces: a long frame of the lead's game, or of the host's own, no longer
  drops a lead. A follower counts any message of its lead as word before it looks at the lead's silence.
- **Default.** The rooms' «Exploration» option starts at free roam (`ui/api/option_list/game_coop.lua`,
  `coop_roam`); the original-like preset keeps «Together».

Live check (four games: the host and three guests, debug builds, about 35 minutes): the guests split from the host,
two of them on one map and one on another, each map with its own lead; the two together fought a wild battle run by
their lead, lost it and woke up on room08. The island map showed the other players' markers and the «Go to»
row; a guest went to another guest's map and the host went to a guest's map, taking it over from its lead with its
NPCs where they stood. A guest whose link dropped for 20 seconds rejoined on its own map, on the spot it left; a guest
that joined after the grace landed next to the host. Random walks and map changes on all four games ran on with no
crash, no refused lead and both games of a shared map agreeing on its NPCs.

Tests: `packages/protocol/tests/codec/` (`TravelAsk` round trip and the kind's uniqueness),
`apps/game/tests/coop/world/` (a guest back in its seat, the stale states on its way, a held seat, a group
map and the host's map; «Go to» by the rules: self, group map, fighting, a pending move, to the host, together),
`apps/game/tests/coop_roam_tests.cpp` (`coopTravelOpen`), `apps/game/tests/coop/world/CoopWorldState*Tests.cpp` (a hitch of the
lead's game or of the host's own keeps the lead), `apps/game/tests/coop_lead_battles_tests.cpp` (word behind a hitch
counts before the quiet), `apps/game/tests/coop_gameplay_bridge_tests.cpp` (a `TravelAsk` reaches the host's world),
`packages/game/field/tests/OtherPlayersTests.cpp` and `apps/game/tests/coop/world/` (landing beside the player, on
its side of a wall, and only after a «Go to»).
