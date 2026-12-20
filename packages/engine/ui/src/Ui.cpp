#include <Ui.hpp>

#include <memory>
#include <utility>

namespace dwe::ui {

Ui::Ui(std::unique_ptr<Backend> backend)
    : UiScreens{backend->screens()}, UiAddonHost{backend->addons()}, UiLook{backend->look()},
      UiHudFeed{backend->hudFeed()}, UiFrame{backend->frame()}, UiInspection{backend->inspection()},
      backend_{std::move(backend)} {}

Ui::~Ui() = default;

} // namespace dwe::ui
