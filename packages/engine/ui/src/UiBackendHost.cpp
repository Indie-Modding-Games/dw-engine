#include <Ui.hpp>
#include <UiBackendHost.hpp>

#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {
namespace {

ContractScreens hostScreens(const UiDesc& desc) {
  ContractScreens screens{desc.contract};
  for (const UiScreenAlias& alias : desc.screenAliases) {
    screens.addName(alias.screen, alias.contract);
  }
  return screens;
}

// The game's texts, or the host's own without them.
const localization::Catalog* textsOf(const UiDesc& desc,
                                     const std::optional<localization::Catalog>& own) {
  return desc.texts != nullptr ? desc.texts : &*own;
}

} // namespace

Result<std::unique_ptr<UiBackendHost>> UiBackendHost::create(const UiDesc& desc) {
  if (desc.files == nullptr) {
    return fail(std::string{messages::NoFileSystem});
  }
  if (desc.engineCode.scripts == nullptr || desc.engineCode.documents == nullptr) {
    return fail(std::string{messages::NoEngineCodeRules});
  }
  std::optional<localization::Catalog> ownTexts;
  if (desc.texts == nullptr) {
    auto loaded = localization::Catalog::load(*desc.files, localization::FallbackLanguage);
    if (!loaded) {
      return fail(std::format(messages::NoTexts, loaded.error().message));
    }
    ownTexts = std::move(*loaded);
  }
  return std::unique_ptr<UiBackendHost>{new UiBackendHost{desc, std::move(ownTexts)}};
}

UiBackendHost::UiBackendHost(const UiDesc& desc, std::optional<localization::Catalog> ownTexts)
    : ownTexts_{std::move(ownTexts)},
      state_{
          .files = PackFiles{*desc.files, desc.engineCode},
          .time = AppClock{desc.clock},
          .texts = textsOf(desc, ownTexts_),
          .input = InputFeed{textsOf(desc, ownTexts_)},
          .gfx = RendererGfx{desc.renderer, desc.cursor},
          .contract = {.store = ContractStore{ContractKeys::interning(desc.contract)},
                       .screens = hostScreens(desc),
                       .crossing = ContractCrossing{textsOf(desc, ownTexts_)},
                       .answers = AnswerDesk{desc.answers, desc.files, textsOf(desc, ownTexts_)}}},
      tables_{hostTables(state_, state_.contract.store.keys().table())},
      backend_{.host = &tables_,
               .width = desc.width,
               .height = desc.height,
               .scale = desc.scale,
               .hotReload = desc.hotReload} {}

UiBackendHost::~UiBackendHost() {
  state_.gfx.submit({});
}

Result<std::unique_ptr<Ui>> createUi(const UiDesc& desc, const BackendCreate& create) {
  auto host = UiBackendHost::create(desc);
  if (!host) {
    return std::unexpected{host.error()};
  }
  auto backend = create((*host)->backendDesc());
  if (!backend) {
    return std::unexpected{backend.error()};
  }
  return std::make_unique<Ui>(std::move(*host), std::move(*backend));
}

} // namespace dwe::ui
