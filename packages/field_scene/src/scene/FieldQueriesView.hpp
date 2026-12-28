#pragma once

#include <AssetsImage.hpp>
#include <FieldQueries.hpp>
#include <MapDocument.hpp>
#include <MapTable.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::app {

struct FieldCore;
struct FieldStage;

// The field's answers to the other features (FieldQueries), read off the scene's core.
class FieldQueriesView final : public features::field::FieldQueries {
public:
  explicit FieldQueriesView(FieldCore& core) : core_(core) {}
  [[nodiscard]] const scene::World& world() const override;
  [[nodiscard]] const assets::MapDocument& map() const override;
  [[nodiscard]] const assets::Image& smallPicture() const override;
  [[nodiscard]] const std::string& mapNameKey() const override;
  [[nodiscard]] std::string nameKeyOf(std::string_view mapId) const override;
  [[nodiscard]] std::uint32_t mapSerial() const override;
  [[nodiscard]] const features::field::MapArrival& mapArrival() const override;
  [[nodiscard]] const std::optional<features::field::MapChangeTiming>&
  lastMapChange() const override;
  [[nodiscard]] const assets::MapTable* mapTable() const override;
  [[nodiscard]] const FieldStage& stage() const;

private:
  FieldCore& core_;
};

} // namespace dwe::app
