#pragma once

#include <CoreError.hpp>
#include <NpcOrders.hpp>
#include <PartnerRoutines.hpp>
#include <ScriptMotion.hpp>
#include <SectionHost.hpp>
#include <StoryBattle.hpp>
#include <StoryModules.hpp>
#include <StoryOrders.hpp>
#include <StoryRoutines.hpp>
#include <StoryRunner.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::game::story {
class StoryRunner;
} // namespace dwe::game::story

namespace dwe::species {
class OriginalIndex;
} // namespace dwe::species

namespace dwe::script {
class ScriptVm;
} // namespace dwe::script

namespace dwe::game::story {
class Dialogue;
} // namespace dwe::game::story

namespace dwe::session {

inline constexpr std::string_view StoryNamespace = "story";

// The folder of the story patches
// (apps/docs/architecture/story-interpreter.md#moddability-how-a-mod-changes-a-section): each
// story/patches/<name>.lua returns `{ script = N, sections = { [S] = function(original) ... end }
// }` and its sections replace those of story/NNN without copying the module. Its `rewrites` table
// (same shape, functions without `original`) takes the place of the module's sections instead: the
// `sections` patches of every pack run over a rewrite as over the module's own section.
inline constexpr std::string_view StoryPatchFolder = "story/patches/";
inline constexpr std::string_view StoryPatchSections = "sections";
inline constexpr std::string_view StoryPatchRewrites = "rewrites";
// Its `faces` table gives, by name, functions of the degrees the maps' pieces of that name look
// (assets::MapPiece::faces).
inline constexpr std::string_view StoryPatchFaces = "faces";

// Spelled here because the runtime never depends on formats; a session test checks them against
// the emitter's names (story_api_names.hpp).
namespace story_api {
inline constexpr std::string_view Ended = "ENDED";
inline constexpr std::string_view Trigger = "trigger";
inline constexpr std::string_view Variable = "var";
inline constexpr std::string_view SetTrigger = "set_trigger";
inline constexpr std::string_view UnsetTrigger = "unset_trigger";
inline constexpr std::string_view SetVariable = "set_var";
inline constexpr std::string_view AddToVariable = "add_to_var";
inline constexpr std::string_view ReduceVariable = "reduce_var";
inline constexpr std::string_view CopyVariable = "copy_var";
inline constexpr std::string_view StoreRandom = "store_random";
inline constexpr std::string_view Delay = "delay";
inline constexpr std::string_view JumpToFile = "jump_to_file";
inline constexpr std::string_view PlaySound = "play_sound";

inline constexpr std::array Published{
    Ended,          Trigger,      Variable,    SetTrigger, UnsetTrigger, SetVariable, AddToVariable,
    ReduceVariable, CopyVariable, StoreRandom, Delay,      JumpToFile,   PlaySound};

// The scenes' orders (story_scenes.hpp), published apart once their system binds.
inline constexpr std::string_view CallRoutine = "call_routine";
inline constexpr std::string_view StartBattle = "start_battle";
inline constexpr std::string_view CallPartnerRoutine = "call_partner_routine";

// The props' orders (story_props.hpp), published apart (StoryLuaHost::publishPropApi).
inline constexpr std::string_view SpawnBoulder = "spawn_boulder";
inline constexpr std::string_view MoveBoulder = "move_boulder";
inline constexpr std::string_view DespawnBoulder = "despawn_boulder";
inline constexpr std::string_view SpawnSpriteAtEntity = "spawn_sprite_at_entity";

inline constexpr std::array ScenePublished{CallRoutine, StartBattle, CallPartnerRoutine};
inline constexpr std::array PropPublished{SpawnBoulder, MoveBoulder, DespawnBoulder,
                                          SpawnSpriteAtEntity};
} // namespace story_api

// What the props' orders change (story_props.hpp): the story's state of the boulder and the map
// sprites it moves to a character.
class StoryPropOrders {
public:
  StoryPropOrders() = default;
  StoryPropOrders(const StoryPropOrders&) = delete;
  StoryPropOrders& operator=(const StoryPropOrders&) = delete;
  StoryPropOrders(StoryPropOrders&&) = delete;
  StoryPropOrders& operator=(StoryPropOrders&&) = delete;
  virtual ~StoryPropOrders() = default;

  // spawn_boulder (map_object.c: spawnBoulder): the boulder at its start, unturned.
  virtual void spawnBoulder() = 0;
  // move_boulder (map_object.c: moveBoulder): the boulder goes `down` lower (the original's y)
  // and `forward` along z, and turns a step about its x axis; the section waits a frame.
  virtual void moveBoulder(std::int64_t down, std::int64_t forward) = 0;
  // despawn_boulder: the boulder goes away.
  virtual void despawnBoulder() = 0;
  // spawn_sprite_at_entity (overworld.c: spawnSpriteAtEntity).
  virtual void spriteAtCharacter(std::int64_t character, std::int64_t node,
                                 std::int64_t object) = 0;
};

// What the scenes' orders run: the routine table, the scripted battles and the partner's scenes,
// and how the world freezes for a scene. They must outlive every script call of the VM.
struct StorySceneOrders {
  game::story::RoutineTable* routines = nullptr;
  game::story::StoryBattles* battles = nullptr;
  game::story::PartnerRoutines* partner = nullptr;
  std::function<void()> freeze;
};

// Runs the story's sections as coroutines of the script VM: script N is the module story/NNN of
// the pack that provides it, and section S is its function sections[S], unless a story patch
// (StoryPatchFolder) has that section: then the patch's function runs, in its pack's environment,
// with the module's function as its argument `original` (nil when the module has none). Of two
// patches of one section the one higher in the pack stack wins (the later id within a pack), and
// the log says which lost. A patch's rewrite of a section stands in for the module's function,
// both when it runs alone and as the `original` of a `sections` patch.
class StoryLuaHost final : public game::story::SectionHost {
public:
  // The VM and the file system must outlive the host.
  StoryLuaHost(script::ScriptVm& vm, const assets::VirtualFileSystem& files);

  // Once per VM. The published functions point to the host, the state, the orders and the sound,
  // which must outlive every script call of the VM.
  core::Result<void> publishApi(game::story::StoryStatePort& state,
                                game::story::StoryOrders& orders, game::story::SoundPort& sound);
  // The NPC orders (story_npcs.hpp: story_api::NpcPublished), once per VM; the orders and the
  // numbers a species order may still be given (the original's) must outlive every script call of
  // the VM.
  core::Result<void> publishNpcApi(game::story::NpcOrders& orders,
                                   const species::OriginalIndex& originals);
  // The script flow orders (story_flow.hpp: story_api::FlowPublished), once per VM: set_script and
  // section_on_exit go to the runner `runner` gives (none yet: the order fails), warp_to and
  // teleport end the section with a map change. The orders must outlive every script call.
  core::Result<void> publishFlowApi(game::story::StoryOrders& orders,
                                    const std::function<game::story::StoryRunner*()>& runner);

  // Once per VM, after publishApi: the textbox orders (story_dialogue.cpp), which point to the
  // dialogue; it must outlive every script call of the VM.
  core::Result<void> publishDialogue(game::story::Dialogue& owner);

  // Once per VM, after publishApi: call_routine, start_battle and call_partner_routine. A section
  // that waits on one of them waits on its task (story_task.hpp), which the host ticks once a
  // frame.
  core::Result<void> publishSceneApi(StorySceneOrders orders);
  // Once per VM, after publishApi: the props' orders (story_api::SpawnBoulder and the next three),
  // which point to `props`; it must outlive every script call of the VM.
  core::Result<void> publishPropApi(StoryPropOrders& props);

  // Once per VM: the scripted moves' orders (story_motion_api.hpp); the freezing ones freeze
  // through the runner. Both must outlive every script call of the VM. `named` hears the characters
  // an order names, before it runs.
  core::Result<void> publishMotionApi(game::story::StoryRunner& runner,
                                      game::story::ScriptMotion& motion,
                                      std::function<void(std::int64_t character)> named = nullptr);

  // The modules, patches and sent section the sections run.
  template <class Self>
  [[nodiscard]] auto& modules(this Self& self) {
    return std::forward_like<Self&>(self.modules_);
  }

  // A map editor's reload (the control channel's reload_map, apps/docs/guides/remote-control.md):
  // drops the loaded story modules and patches, so the next section reads them again from the packs
  // (after VirtualFileSystem::rescan, new files too). The story's state is not touched. Fails while
  // a section runs, as its coroutine runs in the loaded modules.
  core::Result<void> reloadScripts();

  core::Result<game::story::SectionHandle> start(game::story::SectionRef section) override;
  [[nodiscard]] std::vector<std::int32_t> lines(game::story::SectionHandle handle) const override;
  game::story::SectionStep resume(game::story::SectionHandle handle,
                                  game::story::ResumeValue value) override;
  void close(game::story::SectionHandle handle) override;

private:
  // What the order a section waits on left: a wait for the runner, or a task the host ticks.
  struct Yield {
    std::optional<game::story::Wait> wait;
    std::shared_ptr<game::story::StoryTask> task;
  };

  // A section that waits on a task, and the subroutine calls it waits in.
  struct WaitingTask {
    std::shared_ptr<game::story::StoryTask> task;
    std::uint32_t linkDepth = 0;
  };

  // Ticks the section's task: its step, or nothing once it is done and the section resumes.
  std::optional<game::story::SectionStep> driveTask(game::story::SectionHandle handle,
                                                    game::story::ResumeValue& value);

  script::ScriptVm* vm_;
  StoryModules modules_;
  std::map<game::story::SectionHandle, script::ScriptCoroutine> sections_;
  game::story::SectionHandle nextHandle_ = 1;
  Yield yield_;
  std::map<game::story::SectionHandle, WaitingTask> tasks_;
};

} // namespace dwe::session
