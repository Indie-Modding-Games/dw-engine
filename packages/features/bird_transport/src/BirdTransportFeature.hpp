#pragma once

#include <BirdTransportDeps.hpp>
#include <BirdTransportPort.hpp>
#include <CommandRouter.hpp>
#include <dwe/core/error.hpp>

#include <memory>

namespace dwe::features::bird_transport {

class BirdTransportController;
class BirdTransportPresenter;
class BirdTransportService;

// The bird transport the story opens (call_routine 10 -> shop/script_menu.c: tickBirdraTransport)
// on the bird_transport document: the carrier asks where to, the money box and the list of places
// with their price come up, the player picks one he can pay for and the story lock leaves open,
// says yes or no, and the yes pays and flies him to the MAPHEAD section of the trip.
class BirdTransportFeature final : public BirdTransportPort {
public:
  [[nodiscard]] static std::unique_ptr<BirdTransportFeature> create(BirdTransportDeps deps);
  ~BirdTransportFeature() override;
  BirdTransportFeature(const BirdTransportFeature&) = delete;
  BirdTransportFeature& operator=(const BirdTransportFeature&) = delete;
  BirdTransportFeature(BirdTransportFeature&&) = delete;
  BirdTransportFeature& operator=(BirdTransportFeature&&) = delete;

  void open(const BirdTransportOpening& opening) override;
  void update(session::StoryScenes& scenes) override;
  void press(const input::InputState& input) override;
  [[nodiscard]] bool active() const override;

  // Adds the document's routes (BirdTransportController::routes) to the command router.
  core::Result<void> addRoutes(routing::CommandRouter& router);
  [[nodiscard]] const BirdTransportService& service() const { return *service_; }

private:
  explicit BirdTransportFeature(BirdTransportDeps deps);

  BirdTransportDeps deps_;
  std::unique_ptr<BirdTransportService> service_;
  std::unique_ptr<BirdTransportPresenter> presenter_;
  std::unique_ptr<BirdTransportController> controller_;
};

} // namespace dwe::features::bird_transport
