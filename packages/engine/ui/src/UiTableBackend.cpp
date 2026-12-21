#include <UiAddon.hpp>
#include <UiHostServices.hpp>
#include <UiTableBackend.hpp>

#include <memory>
#include <utility>

#include "table/DocumentsCalls.hpp"
#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

dwe_ui_create configOf(const BackendDesc& desc) {
  constexpr std::string_view Folder = "ui";
  return {.size = sizeof(dwe_ui_create),
          .width = desc.width,
          .height = desc.height,
          .scale = desc.scale,
          .flags = desc.hotReload ? std::uint32_t{DWE_UI_CREATE_HOT_RELOAD} : 0U,
          .pack_folder = Folder.data(),
          .pack_folder_len = static_cast<std::uint32_t>(Folder.size()),
          .limits = {}};
}

const dwe_ui_documents_api* documentsOf(const dwe_ui_backend_api& api) {
  const auto* docs = static_cast<const dwe_ui_documents_api*>(
      ui_backend::extensionOf(api, DWE_UI_DOCUMENTS_EXTENSION));
  return docs != nullptr && documentsComplete(*docs) ? docs : nullptr;
}

} // namespace

BackendCreate tableBackend(dwe_ui_backend_entry_fn entry, std::shared_ptr<void> library) {
  return [entry, library = std::move(library)](
             const BackendDesc& desc) -> Result<std::unique_ptr<Backend>> {
    const dwe_ui_host& host = *desc.host;
    auto& state = *static_cast<HostState*>(host.user);
    auto api = ui_backend::Instance::table(entry, host);
    if (!api) {
      return std::unexpected{Error{std::move(api.error())}};
    }
    if (auto checked = checkBackendUiApi((*api)->info, host.contract); !checked) {
      return std::unexpected{checked.error()};
    }
    auto instance = ui_backend::Instance::create(**api, host, configOf(desc));
    if (!instance) {
      return std::unexpected{Error{std::move(instance.error())}};
    }
    TableLink link{.library = library,
                   .instance = std::move(*instance),
                   .store = &state.contract,
                   .host = &host,
                   .docs = documentsOf(**api)};
    if (link.docs != nullptr) {
      return std::make_unique<DocumentsBackend>(std::move(link));
    }
    return std::make_unique<TableBackend>(std::move(link), desc.width, desc.height, desc.scale);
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
