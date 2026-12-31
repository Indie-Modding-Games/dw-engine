#include "core/settings/OptionContents.hpp"

#include <AssetId.hpp>
#include <CardDuelFigures.hpp>
#include <CardDuelLoader.hpp>
#include <NotebookTable.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <array>
#include <string>

#include "core/settings/CardFiguresOptions.hpp"
#include "core/settings/CardMotionOptions.hpp"
#include "core/settings/NotebookStyleOptions.hpp"
#include "core/settings/StyleOptions.hpp"
#include "play/session/PlaySettings.hpp"

namespace dwe::app {
namespace {

struct OptionContent {
  std::string_view option;
  // The asset only the pack it needs brings.
  std::string_view sign;
};
constexpr std::array Contents{
    OptionContent{.option = CardShopSetting, .sign = game::card_duel::CardsAssetId},
    OptionContent{.option = CardMotionSetting, .sign = game::card_duel::CardsAssetId},
    OptionContent{.option = CardFiguresSetting, .sign = game::card_duel::FiguresAssetId},
    OptionContent{.option = NotebookStyleSetting, .sign = session::NotebookId},
    OptionContent{.option = NotebookHintsSetting, .sign = session::NotebookId}};

} // namespace

void publishOptionContents(ui::UiFrame& ui, const assets::VirtualFileSystem& files) {
  for (const OptionContent& content : Contents) {
    const auto sign = assets::AssetId::parse(content.sign);
    ui.setSetting(std::string{OptionsAvailablePrefix} + std::string{content.option},
                  sign && files.resolve(*sign) != nullptr);
  }
  ui.setSetting(std::string{OptionsAvailablePrefix} + std::string{MapArtSetting},
                std::ranges::any_of(files.packs(), [](const assets::MountedPack& pack) {
                  return pack.manifest.style == assets::MapArtStyle;
                }));
}

} // namespace dwe::app
