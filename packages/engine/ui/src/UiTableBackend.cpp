#include <UiAddon.hpp>
#include <UiHostServices.hpp>
#include <UiTableBackend.hpp>

#include <memory>
#include <utility>

#include "table/DocumentsCalls.hpp"
#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

dwe_ui_create configOf(const BackendDesc& desc, const BackendPack& pack) {
  const std::string_view folder = pack.folder.empty() ? DefaultUiFolder : pack.folder;
  return {.size = sizeof(dwe_ui_create),
          .width = desc.width,
          .height = desc.height,
          .scale = desc.scale,
          .flags = desc.hotReload ? std::uint32_t{DWE_UI_CREATE_HOT_RELOAD} : 0U,
          .pack_folder = folder.data(),
          .pack_folder_len = static_cast<std::uint32_t>(folder.size()),
          .limits = {}};
}

const dwe_ui_documents_api* documentsOf(const dwe_ui_backend_api& api) {
  const auto* docs = static_cast<const dwe_ui_documents_api*>(
      ui_backend::extensionOf(api, DWE_UI_DOCUMENTS_EXTENSION));
  return docs != nullptr && documentsComplete(*docs) ? docs : nullptr;
}

} // namespace

BackendCreate tableBackend(dwe_ui_backend_entry_fn entry, std::shared_ptr<void> library,
                           BackendPack pack) {
  return [entry, library = std::move(library),
          pack = std::move(pack)](const BackendDesc& desc) -> Result<std::unique_ptr<Backend>> {
    const dwe_ui_host& host = *desc.host;
    auto& state = *static_cast<HostState*>(host.user);
    auto api = ui_backend::Instance::table(entry, host);
    if (!api) {
      return std::unexpected{Error{std::move(api.error())}};
    }
    if (auto checked = checkBackendUiApi((*api)->info, host.contract); !checked) {
      return std::unexpected{checked.error()};
    }
    state.contract.crossing.setTyped(((*api)->info.uses_caps & DWE_UI_CAP_TYPED_VALUES) != 0);
    auto instance = ui_backend::Instance::create(**api, host, configOf(desc, pack));
    if (!instance) {
      return std::unexpected{Error{std::move(instance.error())}};
    }
    TableLink link{.library = library,
                   .instance = std::move(*instance),
                   .store = &state.contract.store,
                   .contractScreens = &state.contract.screens,
                   .crossing = &state.contract.crossing,
                   .answers = &state.contract.answers,
                   .host = &host,
                   .docs = documentsOf(**api),
                   .choice = pack.choice};
    std::unique_ptr<Backend> backend;
    if (link.docs != nullptr) {
      backend = std::make_unique<DocumentsBackend>(std::move(link));
    } else {
      backend =
          std::make_unique<TableBackend>(std::move(link), desc.width, desc.height, desc.scale);
    }
    state.contract.answers.setScreens([screens = &backend->screens()](std::string_view screen) {
      return screens->isScreenOpen(screen);
    });
    return backend;
  };
}

std::string_view tableBackendName(const Backend& backend) {
  const TableLink* link = nullptr;
  if (const auto* table = dynamic_cast<const TableBackend*>(&backend)) {
    link = &table->link();
  } else if (const auto* documents = dynamic_cast<const DocumentsBackend*>(&backend)) {
    link = &documents->link();
  }
  return link != nullptr && link->api().info.name != nullptr
             ? std::string_view{link->api().info.name}
             : std::string_view{};
}

} // namespace dwe::ui
