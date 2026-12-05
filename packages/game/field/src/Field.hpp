#pragma once

#include <CoreError.hpp>
#include <FieldBodies.hpp>
#include <FieldCharacters.hpp>
#include <FieldNpcs.hpp>
#include <FieldTerrain.hpp>
#include <FieldTriggers.hpp>
#include <MapDocument.hpp>
#include <MapTransition.hpp>
#include <PlayStage.hpp>

#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::field {

// The field's logic for one map at a time (apps/docs/reference/field.md): the player moves by
// intents with the original's grid collision, steps on triggers and warps, and the partner follows.
// Player and partner are entities of the scene world, with the shared components the app draws
// (Transform, ModelRef, AnimationIntent, PlayerTag, PartnerTag). No rendering, input devices or
// file access: the app feeds input and map documents, and reads state and changes.
class Field {
public:
  // Creates the player and the partner in the world. The world must outlive the field. The cells of
  // the map's script ask the story for their sections (cellSections), which change the map
  // themselves (startScriptedMapChange). Until the story runs the map's cells (setStoryCells), and
  // under free exploration, the scripts' map changes of field/script_warps fire instead on stepping
  // on (or confirming on) their cells when their facts decide them taken, under the setup's unknown
  // policy for a recursion or a trigger it is told it cannot know (logged once per warp); the ones
  // it cannot decide are logged once and not taken. A warp taken writes the triggers it sets on its
  // way.
  Field(scene::World& world, FieldRules rules, ScriptWarpSetup scriptWarps = {});

  // Enters a map through one of its exits: the player appears at the exit's spawn and the partner
  // next to it (tamer.c: loadMapEntities), and the screen fades in (tamer.c: tamerTickChangeMap)
  // before the player can move. Fails if the map has no such exit.
  core::Result<void> enterMap(const assets::MapDocument& map, std::int32_t exit);

  // Enters a map at a given place, without a fade in, for a loaded game (startPlay then gives it
  // the start's fade in), tests and debug tools. The partner stands at `partner` when it is given
  // and free (main.c: initializeLoadedMap puts it back where the save left it), else next to the
  // player.
  void enterMapAt(const assets::MapDocument& map, assets::SpawnPoint spawn,
                  std::optional<assets::SpawnPoint> partner = std::nullopt);

  // Advances the logic by `seconds` (the app's fixed tick). On a warp the player walks on for the
  // fade out, without collision and without input; then nothing moves until the app enters the new
  // map and the fade in ends. The player and the partner walk on frames of the original
  // (`transition.frameSeconds`, 20 a second): a tick that starts a frame steps them a whole frame,
  // the ticks between leave them where they are (drawnPose draws them gliding). A press from
  // standing starts a frame on its own tick.
  void tick(float seconds);
  // A map editor's reload (dwe-game's reload_map): the field's rules and the scripts' map changes
  // read again from the packs replace the ones the field was built with. Map changes, fades and
  // the step cells use them from the next map entered; what the field built from the rules once
  // (the NPCs' movers, the partner's follow distance) keeps the old ones until a new game. A
  // choice of free exploration waiting is dropped, since it points at the old map changes.
  void reloadData(FieldRules rules, std::vector<ScriptWarp> scriptWarps);

  // The rules in use.
  [[nodiscard]] const FieldRules& rules() const { return bodies_.rules; }
  [[nodiscard]] const FieldBodies& bodies() const { return bodies_; }
  [[nodiscard]] auto& terrain(this auto& self) { return self.terrain_; }
  [[nodiscard]] auto& stage(this auto& self) { return self.stage_; }
  [[nodiscard]] auto& transition(this auto& self) { return self.transition_; }
  [[nodiscard]] auto& triggers(this auto& self) { return self.triggers_; }
  [[nodiscard]] auto& actors(this auto& self) { return self.actors_; }
  // The map's NPCs, which the story puts on the map and takes off (npcs.hpp).
  [[nodiscard]] auto& npcs(this auto& self) { return self.npcs_; }

private:
  FieldBodies bodies_;
  FieldTerrain terrain_;
  PlayStage stage_;
  MapTransition transition_;
  FieldTriggers triggers_;
  FieldCharacters actors_;
  FieldNpcs npcs_;
};

} // namespace dwe::game::field
