#include <Ui.hpp>
#include <UiBackendHost.hpp>

#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::ui {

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
      state_{.files = PackFiles{*desc.files, desc.engineCode},
             .time = AppClock{desc.clock},
             .texts = desc.texts != nullptr ? desc.texts : &*ownTexts_,
             .input = InputFeed{desc.texts != nullptr ? desc.texts : &*ownTexts_},
             .gfx = RendererGfx{desc.renderer, desc.cursor},
             .contract = ContractStore{ContractKeys{desc.contract}}},
      tables_{hostTables(state_, desc.contract)}, backend_{.host = &tables_,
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
