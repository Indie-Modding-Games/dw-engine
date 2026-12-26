#include <ApiRegistry.hpp>
#include <ScriptVm.hpp>
#include <SessionStoryLua.hpp>
#include <SessionStoryMotionApi.hpp>
#include <StoryLuaCalls.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

// The scripted moves' orders (script_interp.c: scriptInstruction46to58, scriptInstruction64to7E).
// Every one but play_animation and wait_for_entity freezes the world first (scriptPauseGame).
namespace dwe::session {
namespace {

using game::story::ScriptMotion;
using script::ApiCall;
using script::ApiValue;

constexpr std::size_t MaxOperands = 6;
using Operands = std::array<std::int64_t, MaxOperands>;

struct MotionOrder {
  std::string_view name;
  std::size_t operands = 0;
  // The operands that name a character.
  std::vector<std::size_t> characters = {};
  bool freezes = true;
  std::function<void(const Operands&)> run;
};

core::Result<Operands> readOperands(const ApiCall& call, std::size_t count) {
  Operands operands{};
  for (std::size_t index = 0; index < count; ++index) {
    const auto operand = call.integer(index);
    if (!operand) {
      return std::unexpected{operand.error()};
    }
    operands.at(index) = *operand;
  }
  return operands;
}

// The characters' turns, walks, moves and animations.
std::vector<MotionOrder> moveOrders(ScriptMotion& motion) {
  namespace api = story_motion_api;
  return {
      {.name = api::LookAt,
       .operands = 2,
       .characters = {0, 1},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.poses().lookAt(o[0], o[1]); }},
      {.name = api::SetRotation,
       .operands = 2,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.poses().setRotation(o[0], o[1]); }},
      {.name = api::WalkTo,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.walks().walkTo(o[0], o[1], o[2], o[3]); }},
      {.name = api::WalkToEntity,
       .operands = 3,
       .characters = {0, 2},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.walks().walkToCharacter(o[0], o[1], o[2]); }},
      {.name = api::MoveTo,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.slides().moveTo(o[0], o[1], o[2], o[3]); }},
      {.name = api::MoveToAxis,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.slides().moveToAxis(o[0], o[1], o[2], o[3]); }},
      {.name = api::MoveToEntity,
       .operands = 3,
       .characters = {0, 1},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.slides().moveToCharacter(o[0], o[1], o[2]); }},
      {.name = api::PlayAnimation,
       .operands = 2,
       .characters = {0},
       .freezes = false,
       .run = [&motion](const Operands& o) { motion.poses().playAnimation(o[0], o[1]); }},
  };
}

// The camera's pans and the walks and moves it follows.
std::vector<MotionOrder> cameraOrders(ScriptMotion& motion) {
  namespace api = story_motion_api;
  return {
      {.name = api::CameraTo,
       .operands = 3,
       .characters = {},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.scene().cameraTo(o[0], o[1], o[2]); }},
      {.name = api::CameraToEntity,
       .operands = 2,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.scene().cameraToCharacter(o[0], o[1]); }},
      {.name = api::WalkToWithCamera,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run = [&motion](
                  const Operands& o) { motion.walks().walkToWithCamera(o[0], o[1], o[2], o[3]); }},
      {.name = api::WalkToEntityWithCamera,
       .operands = 3,
       .characters = {0, 2},
       .freezes = true,
       .run =
           [&motion](const Operands& o) {
             motion.walks().walkToCharacterWithCamera(o[0], o[1], o[2]);
           }},
      {.name = api::MoveToWithCamera,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run = [&motion](
                  const Operands& o) { motion.slides().moveToWithCamera(o[0], o[1], o[2], o[3]); }},
      {.name = api::MoveToEntityWithCamera,
       .operands = 3,
       .characters = {0, 1},
       .freezes = true,
       .run =
           [&motion](const Operands& o) {
             motion.slides().moveToCharacterWithCamera(o[0], o[1], o[2]);
           }},
      {.name = api::MoveToAxisWithCamera,
       .operands = 4,
       .characters = {0},
       .freezes = true,
       .run =
           [&motion](const Operands& o) {
             motion.slides().moveToAxisWithCamera(o[0], o[1], o[2], o[3]);
           }},
  };
}

// The map's objects and sprites, and a character's origin.
std::vector<MotionOrder> objectOrders(ScriptMotion& motion) {
  namespace api = story_motion_api;
  return {
      {.name = api::ResetEntityOrigin,
       .operands = 1,
       .characters = {0},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.poses().resetOrigin(o[0]); }},
      // rotate_3d_object's second operand is never read by the original.
      {.name = api::Rotate3dObject,
       .operands = 3,
       .characters = {},
       .freezes = true,
       .run = [&motion](const Operands& o) { motion.scene().turnMapObject(o[0], o[2]); }},
      // move_object_to (slot, object, speed, steps, x, y): the emitter names the steps
      // target_entity; the original never reads the speed (script_interp.c:2070, 2335).
      {.name = api::MoveObjectTo,
       .operands = 6,
       .characters = {},
       .freezes = true,
       .run =
           [&motion](const Operands& o) {
             motion.scene().moveMapSprite(o[0], o[1], o[3], o[4], o[5]);
           }},
  };
}

// The operands as the emitter writes them; the walks' and entity_move_to's last operand is never
// read by the original.
std::vector<MotionOrder> motionOrders(ScriptMotion& motion) {
  std::vector<MotionOrder> orders = moveOrders(motion);
  std::ranges::move(cameraOrders(motion), std::back_inserter(orders));
  std::ranges::move(objectOrders(motion), std::back_inserter(orders));
  return orders;
}

// Tells `named` the characters the order names.
void tellNamed(const MotionOrder& order, const Operands& operands,
               const std::function<void(std::int64_t)>& named) {
  if (!named) {
    return;
  }
  for (const std::size_t operand : order.characters) {
    named(operands.at(operand));
  }
}

} // namespace

core::Result<void> StoryLuaHost::publishMotionApi(game::story::StoryRunner& runner,
                                                  ScriptMotion& motion,
                                                  std::function<void(std::int64_t)> named) {
  namespace api = story_motion_api;
  script::ApiRegistry registry = vm_->api();
  std::vector<core::Result<void>> published;
  published.push_back(registry.publishWaiting(
      StoryNamespace, api::WaitForEntity,
      [this, &waits = motion.waits()](const ApiCall& call) -> core::Result<ApiValue> {
        const auto what = call.integer(0);
        if (!what) {
          return std::unexpected{what.error()};
        }
        yield_.wait = game::story::UntilWait{.done = waits.waitFor(*what)};
        return ApiValue{};
      }));
  // The dialogue orders publish the same two script ids (story_dialogue.cpp); whichever family
  // comes first publishes them.
  for (const auto& [name, value] : {std::pair{api::Player, game::story::PlayerScriptId},
                                    std::pair{api::Partner, game::story::PartnerScriptId}}) {
    if (!registry.isPublished(StoryNamespace, name)) {
      published.push_back(registry.publishValue(StoryNamespace, name, ApiValue{value}));
    }
  }
  for (MotionOrder& order : motionOrders(motion)) {
    const auto name = order.name;
    published.push_back(registry.publish(
        StoryNamespace, name,
        [&runner, named, order = std::move(order)](const ApiCall& call) -> core::Result<ApiValue> {
          const auto operands = readOperands(call, order.operands);
          if (!operands) {
            return std::unexpected{operands.error()};
          }
          if (order.freezes) {
            runner.freezeWorld();
          }
          tellNamed(order, *operands, named);
          order.run(*operands);
          return ApiValue{};
        }));
  }
  return firstFailure(published);
}

} // namespace dwe::session
