#pragma once

#include <FieldActorsPort.hpp>
#include <FieldWarpsPort.hpp>
#include <dwe/core/error.hpp>
#include <dwe/game/field/field.hpp>
#include <dwe/scene/world.hpp>

#include <glm/vec3.hpp>

#include <cstdint>
#include <optional>

namespace dwe::app {

class MapEntry;
struct FieldActors;
struct FieldCore;

// FieldActorsPort over the characters' parts.
class FieldActorsAdapter final : public features::field::FieldActorsPort {
public:
  explicit FieldActorsAdapter(FieldActors& actors) : actors_(actors) {}
  void playPartnerClip(std::optional<std::uint32_t> clip, bool moves) override;
  void playPartnerClipOnce(std::uint32_t clip) override;
  [[nodiscard]] bool partnerClipFinished() const override;
  [[nodiscard]] double partnerClipFramesLeft() const override;
  void setPlayerClip(std::optional<std::uint32_t> clip) override;
  void playPlayerSceneClip(std::optional<std::uint32_t> clip) override;
  [[nodiscard]] bool playerClipPlaying() const override;
  [[nodiscard]] bool playerClipPlayedThrough() const override;
  void setPlayerYaw(float yaw) override;
  void setEntityYaw(scene::Entity entity, float yaw) override;
  [[nodiscard]] std::optional<glm::vec3> playerNodePoint(std::uint32_t node,
                                                         glm::vec3 offset) const override;
  [[nodiscard]] std::optional<glm::vec3> entityNodePoint(scene::Entity entity, std::uint32_t node,
                                                         glm::vec3 offset) const override;

private:
  FieldActors& actors_;
};

// FieldWarpsPort over the map entry and the field's scripted map changes.
class FieldWarpsAdapter final : public features::field::FieldWarpsPort {
public:
  FieldWarpsAdapter(FieldCore& core, MapEntry& entry) : core_(core), entry_(entry) {}
  core::Result<void> enterOriginalMap(std::int32_t index, std::int32_t exit) override;
  core::Result<void> reloadMap(std::optional<std::int32_t> exit) override;
  void startScriptedMapChange(game::field::MapChange change, bool showName) override;

private:
  FieldCore& core_;
  MapEntry& entry_;
};

} // namespace dwe::app
