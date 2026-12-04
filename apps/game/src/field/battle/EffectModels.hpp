#pragma once

#include <dwe/assets/model_data.hpp>
#include <dwe/game/battle/effect_runner.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "field/battle/BattleTypes.hpp"

namespace dwe::app {

struct FieldCore;

class EffectModels {
public:
  explicit EffectModels(FieldCore& core) : core_(core) {}
  const EffectModelEntry* effectModel(const std::string& move,
                                      const game::battle::EffectPalettes& palettes);
  const EffectModelEntry* statusModel(std::string_view model);
  // The model with the images of its materials on CLUT row `row` drawn with the palette `palette`
  // of `image` instead (buff_model.c: morphBuffModel points DEFEFF's disk at another row).
  const EffectModelEntry* repaintedStatusModel(std::string_view model, std::uint32_t row,
                                               std::string_view image, std::int32_t palette);

private:
  std::set<std::int32_t> repaintEffectModel(const std::string& move,
                                            const game::battle::EffectPalettes& palettes,
                                            assets::ModelData& data) const;
  FieldCore& core_;
  std::map<std::pair<std::string, game::battle::EffectPalettes>, std::optional<EffectModelEntry>>
      effectModels_;
  // The CLUT rows of the effect's texture its model's materials read, by move.
  std::map<std::string, std::set<std::int32_t>, std::less<>> effectModelRows_;
  std::map<std::string, std::optional<EffectModelEntry>, std::less<>> statusModels_;
};

} // namespace dwe::app
