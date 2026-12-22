#include <Ui.hpp>
#include <UiBackendHost.hpp>

#include <memory>
#include <utility>

namespace dwe::ui {

Ui::Ui(std::unique_ptr<UiBackendHost> host, std::unique_ptr<Backend> backend)
    : UiScreens{backend->screens()}, UiAddonHost{backend->addons()},
      UiLook{backend->look(), host->gfx()}, UiHudFeed{backend->hudFeed()},
      UiFrame{backend->frame(), host->input(), host->gfx()}, UiInspection{backend->inspection()},
      host_{std::move(host)}, backend_{std::move(backend)} {}

Ui::~Ui() {
  host_->close();
}

} // namespace dwe::ui
