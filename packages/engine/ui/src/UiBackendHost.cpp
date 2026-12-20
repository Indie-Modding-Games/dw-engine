#include <Ui.hpp>
#include <UiBackendHost.hpp>
#include <UiHostServices.hpp>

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
      files_{std::make_unique<PackFiles>(*desc.files, desc.engineCode)},
      log_{std::make_unique<ProcessLog>()}, time_{std::make_unique<AppClock>(desc.clock)},
      text_{std::make_unique<CatalogText>(desc.texts != nullptr ? *desc.texts : *ownTexts_)},
      input_{desc.texts != nullptr ? *desc.texts : *ownTexts_}, gfx_{desc.renderer, desc.cursor},
      host_{.files = *files_,
            .log = *log_,
            .time = *time_,
            .text = *text_,
            .input = input_,
            .gfx = gfx_},
      backend_{.host = &host_,
               .width = desc.width,
               .height = desc.height,
               .scale = desc.scale,
               .hotReload = desc.hotReload} {}

UiBackendHost::~UiBackendHost() = default;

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
