#pragma once

#include <BirdTransportPort.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstdint>
#include <string>
#include <string_view>

namespace dwe::assets {
struct DigimonTable;
} // namespace dwe::assets

namespace dwe::session {
class GameSession;
} // namespace dwe::session

namespace dwe::ui {
class Ui;
} // namespace dwe::ui

namespace dwe::features::bird_transport {

class BirdTransportService;

struct BirdTransportPresenterDeps {
  const BirdTransportService& service;
  ui::Ui& ui;
  const session::GameSession& session;
  const assets::DigimonTable& species;
};

// Shows the bird_transport document while the talk lasts and publishes it as the bird.* settings
// of the UI contract, bumping bird.revision once per change.
class BirdTransportPresenter {
public:
  explicit BirdTransportPresenter(BirdTransportPresenterDeps deps) : deps_(deps) {}

  void show();
  void hide();
  void publish() const;
  [[nodiscard]] screens::ScreenSettings settings() const;

private:
  void addRows(screens::ScreenSettings& out) const;
  [[nodiscard]] std::string speaker() const;
  [[nodiscard]] std::string playerName() const;
  [[nodiscard]] std::int32_t line() const;

  BirdTransportPresenterDeps deps_;
};

} // namespace dwe::features::bird_transport
