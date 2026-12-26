# field

The field logic: the player moves around a map, collides, changes screens and talks to NPCs. CMake target `dwe::field`
(`game` layer) over `assets`, `core` and `scene`; `Field` owns one part per responsibility, with their sources under
`src/` by subsystem. Documentation: [modules/game/field](https://indie-modding-games.github.io/dw-engine/modules/game/field).

## Public files

- `Field.hpp`: the field itself: it owns the parts below and runs a tick
- `FieldBodies.hpp`: the scene world, the rules and the host's and partner's entities the parts share
- `FieldInput.hpp`: what a player wants this tick, the player ids and a body's state
- `FieldRules.hpp`: the field's tunables and warp tables read from the game pack
- `FieldGrid.hpp`: movement, sight and path search against a map's collision grid
- `FieldTerrain.hpp`: the map's document, collision, fixes and edits
- `SavedSpot.hpp`: where a saved player stands again when the save loads
- `PlayStage.hpp`: the map on stage: camera, map objects, script actors and holds
- `StageCamera.hpp`: the map's camera and the screen directions
- `MapObjects.hpp`: the map objects the scripts move
- `Figures.hpp`: the map's figures: where each one is now, and what the player does with them
- `FigurePushes.hpp`: the figures the player leans on until they move
- `FigureRide.hpp`: the player sitting on a figure, and the place it goes to
- `FigureRiders.hpp`: the other players of a shared game sitting on figures
- `FigureStore.hpp`: where the moved figures of every map stand, for the save
- `RideMarks.hpp`: the places a ridden figure can go to, marked on the ground
- `ScriptActors.hpp`: the actors a script puts and moves on the map
- `ScriptedMotion.hpp`: the root motion of the clips a script plays
- `FieldHolds.hpp`: what holds the world: a script, a care scene or an item
- `MapTransition.hpp`: the map change in flight, its fades and its choice of exit
- `MapChange.hpp`: a requested or pending map change
- `FadeIn.hpp`: the fade in after a map change
- `FadeOut.hpp`: the fade out before a map change
- `FieldTriggers.hpp`: the cells the player steps on, the exits and the talks
- `TriggerBands.hpp`: what the player's cell does by its collision value
- `ExitGate.hpp`: when an exit cell warps
- `TalkReach.hpp`: what the confirm button reaches
- `ScriptWarpRouter.hpp`: the script warps the field runs
- `FreeExploration.hpp`: the developer mode that walks every map freely
- `FieldScriptWarps.hpp`: the map changes the event scripts make, with their guards and the policy that decides them
- `FieldCharacters.hpp`: the host, the partner, the guests and how they keep apart
- `HostPlayer.hpp`: the host's body, input, walk and trail
- `PlayerWalk.hpp`: a player's walk by stick or by click
- `MoveTarget.hpp`: a click-to-move target and its path
- `GuestPlayers.hpp`: the other players and their partners
- `FieldPartner.hpp`: the partner's body, follow and clips
- `FollowBody.hpp`: the partner's follow state and its pose
- `PartnerCues.hpp`: the partner's mood, randomness and off-screen test
- `PartnerPlacement.hpp`: where the partner is put and the battle trail
- `CareWalks.hpp`: the partner's walks in care scenes
- `ActorSpacing.hpp`: placing characters and keeping them apart
- `OverlapWatch.hpp`: how often two characters stood in each other
- `FieldTiming.hpp`: the tick's frames and the drawn poses between them
- `FieldNpcSpawns.hpp`: the NPCs each map puts on it as it is entered
- `FieldNpcs.hpp`: the map's NPCs on the field: it owns the NPC parts below
- `NpcValues.hpp`: what the NPCs are and report: spawns, contacts, squares, bodies and poses
- `NpcRoster.hpp`: the map's NPC records and the NPCs put on the map from them
- `NpcScripts.hpp`: the holds, animations and restarts the scripts set on the NPCs
- `NpcMirrors.hpp`: a co-op guest's NPCs showing the host's poses
- `NpcTalk.hpp`: the player's touches of and talks to the NPCs
- `NpcWalk.hpp`: the NPCs' paths, reactions and collisions
- `NpcAbsences.hpp`: the slots a battle or a loaded save took off the map
- `FieldItems.hpp`: the items on the ground and the map's chests
- `FieldItemRules.hpp`: the item tunables the field reads
- `GroundItems.hpp`: the items lying on the ground
- `FieldChests.hpp`: the map's chests
- `FieldCollisionFixes.hpp`: fixes to cells of the original collision that trap or hide an exit
- `FieldExtraToilets.hpp`: optional extra toilet booths on any map
- `PartnerFollow.hpp`: how the partner follows the player
- `PartnerFrame.hpp`: the original's points, the partner's clips and what a follow frame sees
- `PartnerBody.hpp`: the partner's position, facing and clip in the original's integers
- `PartnerGait.hpp`: the partner runs, walks or stands by its distance to the player
- `PartnerSteps.hpp`: the partner's square against the map, the player and the NPCs
- `PartnerTrail.hpp`: the cells the partner walks back through to the player
- `PlayerTrail.hpp`: the way back the player keeps on each map
- `BossArrival.hpp`: the final boss's arrival, counted in frames of the original
- `BossArrivalEffects.hpp`: the rings, light squares and flashes of that arrival
- `WhiteFade.hpp`: the story's fade to white and back

## Diagram

```mermaid
graph LR
  App[apps/game field scene] --> Field
  Field --> Terrain[FieldTerrain]
  Field --> Stage[PlayStage]
  Field --> Transition[MapTransition]
  Field --> Triggers[FieldTriggers]
  Field --> Actors[FieldCharacters]
  Field --> Npcs[FieldNpcs]
  Stage --> Holds[FieldHolds]
  Actors --> Host[HostPlayer]
  Actors --> Partner[FieldPartner]
  Actors --> Guests[GuestPlayers]
  Actors --> Spacing[ActorSpacing]
  Actors --> Timing[FieldTiming]
  Partner --> Follow[PartnerFollow]
  Follow --> PBody[PartnerBody]
  Follow --> Gait[PartnerGait]
  Follow --> Steps[PartnerSteps]
  Follow --> PTrail[PartnerTrail]
  Host --> Trail[PlayerTrail]
  Triggers --> Warps[FieldScriptWarps]
  Terrain --> Grid[FieldGrid]
  Npcs --> Spawns[FieldNpcSpawns]
  Npcs --> Roster[NpcRoster]
  Npcs --> NpcWalk
  Npcs --> NpcTalk
```

Build and test only this package: `packages/tooling/dev.sh build --filter field` and
`packages/tooling/dev.sh test --filter field` (ctest label field).
