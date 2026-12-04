#include "OnlineFeature.hpp"

#include <dwe/localization/catalog.hpp>
#include <dwe/net/rtc_peer_link.hpp>
#include <dwe/net/signal.hpp>

#include <memory>
#include <utility>

#include "coop/lobby/CoopScreen.hpp"
#include "dev_tools.hpp"
#include "online/rooms/OnlineCoopRoom.hpp"
#include "online/rooms/OnlineProfile.hpp"
#include "online/rooms/OnlineRooms.hpp"
#include "online/rooms/OnlineSignalDirectory.hpp"

namespace dwe::app {
namespace {

constexpr double SampleConnectSeconds = 1.2;

} // namespace

std::unique_ptr<OnlineFeature> OnlineFeature::create(const OnlineDeps& deps) {
  auto sampleDirectory = std::make_unique<SampleDirectory>();
  auto sampleBackend = std::make_unique<SampleRoomBackend>(*sampleDirectory, SampleConnectSeconds);
  auto rooms = std::make_unique<OnlineRooms>(OnlineRooms::Desc{
      .directory = std::make_unique<SignalRoomDirectory>(coopSignalServer(deps.files, deps.options),
                                                         net::openWebSocket,
                                                         deps.lobby.connection().player().compat()),
      .backend = std::make_unique<CoopRoomBackend>(deps.lobby),
      .sampleDirectory = std::move(sampleDirectory),
      .sampleBackend = std::move(sampleBackend),
      .sampleOffered =
          deps.options.onlineSample || deps.settings.app.devTools.value_or(DevToolsDefault),
      .codeLength = net::RoomCodeLength,
      .profile = OnlineProfile::fromSettings(deps.settings,
                                             localization::tr(OnlineProfile::DefaultNameKey))});
  return std::unique_ptr<OnlineFeature>{new OnlineFeature{std::move(rooms)}};
}

OnlineFeature::OnlineFeature(std::unique_ptr<OnlineRooms> rooms) : rooms_{std::move(rooms)} {}

OnlineFeature::~OnlineFeature() = default;

core::Result<void> OnlineFeature::addRoutes(routing::CommandRouter& /*router*/) {
  return {};
}

} // namespace dwe::app
