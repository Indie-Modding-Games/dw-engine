// The online_* commands of the rooms screens and the room steps of the co-op lobby, one handler
// each (OnlineRooms::handle).
#include <CommandId.hpp>

#include <algorithm>
#include <array>
#include <string>
#include <string_view>
#include <utility>

#include "online/rooms/OnlineRoomsState.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;

struct RoomCommandArgs {
  const std::string& text;
  bool flag = false;
  double now = 0.0;
};

using RoomCommandHandler = bool (*)(OnlineRoomsState&, const RoomCommandArgs&);

struct RoomCommand {
  contract::CommandId id;
  RoomCommandHandler handler;
};

void clearAnswers(OnlineRoomsState& s) {
  s.quick.clear();
  s.notice.clear();
}

// The room steps the co-op lobby already takes (CoopScreen: coop_host, coop_join with a code,
// coop_ready, coop_start) go through the backend, which hands them to the co-op lobby (or plays
// them on the sample rooms); a coop_join without a code is the lobby's own code entry.
bool coopHost(OnlineRoomsState& s, const RoomCommandArgs& args) {
  clearAnswers(s);
  s.mode = "campaign";
  s.attempt =
      RoomAttempt{.kind = RoomAttempt::Kind::Host, .listed = args.flag, .listing = {}, .code = {}};
  backendOf(s).host(args.flag, args.now);
  return true;
}

bool coopJoin(OnlineRoomsState& s, const RoomCommandArgs& args) {
  if (args.text.empty()) {
    return false;
  }
  keepCode(s, args.text);
  joinTyped(s, args.now);
  return true;
}

bool coopReady(OnlineRoomsState& s, const RoomCommandArgs& /*args*/) {
  // A toggle, as the lobby's.
  if (const auto room = backendOf(s).room()) {
    backendOf(s).setReady(!room->localReady);
  }
  return true;
}

bool coopStart(OnlineRoomsState& s, const RoomCommandArgs& /*args*/) {
  if (auto refused = backendOf(s).start()) {
    s.notice = std::move(*refused);
  }
  return true;
}

bool openRooms(OnlineRoomsState& s, const RoomCommandArgs& args) {
  s.open = true;
  s.field = OnlineField::None;
  clearAnswers(s);
  if (!backendOf(s).room()) {
    directoryOf(s).refresh(args.now);
  }
  return true;
}

bool closeRooms(OnlineRoomsState& s, const RoomCommandArgs& /*args*/) {
  s.open = false;
  s.field = OnlineField::None;
  return true;
}

bool refresh(OnlineRoomsState& s, const RoomCommandArgs& args) {
  s.quick.clear();
  directoryOf(s).refresh(args.now);
  return true;
}

bool pickField(OnlineRoomsState& s, const RoomCommandArgs& args) {
  const std::string& text = args.text;
  s.field = text == "filter" ? OnlineField::Filter
            : text == "code" ? OnlineField::Code
            : text == "name" ? OnlineField::Name
                             : OnlineField::None;
  if (s.field == OnlineField::Name) {
    s.nameDraft = s.profile.named() ? s.profile.name() : std::string{};
  }
  return true;
}

bool draftName(OnlineRoomsState& s, const RoomCommandArgs& args) {
  // The name being typed, as the screen has it now (an erased letter).
  s.nameDraft = OnlineProfile::cleanName(args.text);
  if (args.text.ends_with(' ') && !s.nameDraft.empty()) {
    s.nameDraft.push_back(' ');
  }
  return true;
}

bool saveName(OnlineRoomsState& s, const RoomCommandArgs& /*args*/) {
  commitName(s);
  return true;
}

bool pickIcon(OnlineRoomsState& s, const RoomCommandArgs& args) {
  if (s.profile.setIcon(args.text)) {
    s.profileChanged = true;
  }
  return true;
}

bool relayOnly(OnlineRoomsState& s, const RoomCommandArgs& args) {
  if (s.profile.relayOnly() != args.flag) {
    s.profile.setRelayOnly(args.flag);
    s.profileChanged = true;
  }
  return true;
}

bool retryRoom(OnlineRoomsState& s, const RoomCommandArgs& args) {
  retry(s, args.now);
  return true;
}

bool keepFilter(OnlineRoomsState& s, const RoomCommandArgs& args) {
  s.filter.clear();
  for (const char value : args.text) {
    if (filterCharacter(value) && s.filter.size() < FilterLength) {
      s.filter.push_back(value);
    }
  }
  return true;
}

bool typeCode(OnlineRoomsState& s, const RoomCommandArgs& args) {
  keepCode(s, args.text);
  return true;
}

bool joinListed(OnlineRoomsState& s, const RoomCommandArgs& args) {
  clearAnswers(s);
  const auto rooms = directoryOf(s).rooms();
  const auto found = std::ranges::find(rooms, args.text, &RoomListing::roomId);
  if (found == rooms.end()) {
    s.notice = "room_gone";
  } else if (!hasSeat(*found)) {
    s.notice = "room_full";
  } else if (!modeAvailable(s, found->mode)) {
    s.notice = "mode_unavailable";
  } else {
    s.mode = found->mode;
    s.attempt = RoomAttempt{
        .kind = RoomAttempt::Kind::Listing, .listed = true, .listing = *found, .code = {}};
    backendOf(s).join(*found, args.now);
  }
  return true;
}

bool joinCode(OnlineRoomsState& s, const RoomCommandArgs& args) {
  joinTyped(s, args.now);
  return true;
}

bool quick(OnlineRoomsState& s, const RoomCommandArgs& args) {
  quickMatch(s, args.now);
  return true;
}

bool openToJoin(OnlineRoomsState& s, const RoomCommandArgs& args) {
  backendOf(s).setOpenToNewPlayers(args.flag);
  return true;
}

bool coopRoam(OnlineRoomsState& s, const RoomCommandArgs& args) {
  backendOf(s).setCoopRoam(args.text);
  return true;
}

bool pickMode(OnlineRoomsState& s, const RoomCommandArgs& args) {
  const auto room = backendOf(s).room();
  if (room && room->isHost && modeAvailable(s, args.text)) {
    s.mode = args.text;
  }
  return true;
}

bool leave(OnlineRoomsState& s, const RoomCommandArgs& args) {
  backendOf(s).leave();
  s.notice.clear();
  directoryOf(s).refresh(args.now);
  return true;
}

bool sample(OnlineRoomsState& s, const RoomCommandArgs& args) {
  if (s.sampleOffered) {
    setSample(s, args.flag, args.now);
  }
  return true;
}

bool dismiss(OnlineRoomsState& s, const RoomCommandArgs& /*args*/) {
  clearAnswers(s);
  // A room that failed to open or closed stays until the player has read why.
  if (const auto room = backendOf(s).room(); room && room->phase == RoomPhase::Closed) {
    backendOf(s).leave();
  }
  return true;
}

constexpr auto RoomCommands = std::to_array<RoomCommand>({
    {.id = CommandId::CoopHost, .handler = coopHost},
    {.id = CommandId::CoopJoin, .handler = coopJoin},
    {.id = CommandId::CoopReady, .handler = coopReady},
    {.id = CommandId::CoopStart, .handler = coopStart},
    {.id = CommandId::OnlineOpen, .handler = openRooms},
    {.id = CommandId::OnlineClose, .handler = closeRooms},
    {.id = CommandId::OnlineRefresh, .handler = refresh},
    {.id = CommandId::OnlineField, .handler = pickField},
    {.id = CommandId::OnlineProfileName, .handler = draftName},
    {.id = CommandId::OnlineProfileSave, .handler = saveName},
    {.id = CommandId::OnlineProfileIcon, .handler = pickIcon},
    {.id = CommandId::OnlineProfileRelay, .handler = relayOnly},
    {.id = CommandId::OnlineRetry, .handler = retryRoom},
    {.id = CommandId::OnlineFilter, .handler = keepFilter},
    {.id = CommandId::OnlineCode, .handler = typeCode},
    {.id = CommandId::OnlineJoin, .handler = joinListed},
    {.id = CommandId::OnlineJoinCode, .handler = joinCode},
    {.id = CommandId::OnlineQuick, .handler = quick},
    {.id = CommandId::OnlineOpenToJoin, .handler = openToJoin},
    {.id = CommandId::OnlineCoopRoam, .handler = coopRoam},
    {.id = CommandId::OnlineMode, .handler = pickMode},
    {.id = CommandId::OnlineLeave, .handler = leave},
    {.id = CommandId::OnlineSample, .handler = sample},
    {.id = CommandId::OnlineDismiss, .handler = dismiss},
});

} // namespace

bool handleRoomCommand(OnlineRoomsState& s, contract::CommandId id, const std::string& text,
                       bool flag, double nowSeconds) {
  const auto found = std::ranges::find(RoomCommands, id, &RoomCommand::id);
  return found != RoomCommands.end() &&
         found->handler(s, {.text = text, .flag = flag, .now = nowSeconds});
}

} // namespace dwe::app
