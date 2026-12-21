#include <UiHostServices.hpp>
#include <UiTableBackend.hpp>

#include <memory>
#include <utility>

#include "table/TableCalls.hpp"

namespace dwe::ui {

BackendCreate tableBackend(dwe_ui_backend_entry_fn entry) {
  return [entry](const BackendDesc& desc) -> Result<std::unique_ptr<Backend>> {
    const dwe_ui_host& host = *desc.host;
    auto& state = *static_cast<HostState*>(host.user);
    constexpr std::string_view Folder = "ui";
    const dwe_ui_create config{.size = sizeof(dwe_ui_create),
                               .width = desc.width,
                               .height = desc.height,
                               .scale = desc.scale,
                               .flags =
                                   desc.hotReload ? std::uint32_t{DWE_UI_CREATE_HOT_RELOAD} : 0U,
                               .pack_folder = Folder.data(),
                               .pack_folder_len = static_cast<std::uint32_t>(Folder.size()),
                               .limits = {}};
    auto instance = ui_backend::Instance::create(entry, host, config);
    if (!instance) {
      return std::unexpected{Error{std::move(instance.error())}};
    }
    return std::make_unique<TableBackend>(
        TableLink{.instance = std::move(*instance), .store = &state.contract, .host = &host},
        desc.width, desc.height, desc.scale);
  };
}

} // namespace dwe::ui
