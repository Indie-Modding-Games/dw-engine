// What the online screens read (the UI API's online.* settings).
#include <ScreenSettings.hpp>

#include <string>
#include <utility>

#include "online/rooms/OnlineRoomsState.hpp"

namespace dwe::app {
namespace {

using screens::listEntryName;

class SettingsOut {
public:
  void add(std::string name, ui::UiValue value) {
    out_.push_back({.name = std::move(name), .value = std::move(value)});
  }
  [[nodiscard]] screens::ScreenSettings take() { return std::move(out_); }

private:
  screens::ScreenSettings out_;
};

void addListing(SettingsOut& out, const OnlineRoomsState& s, std::size_t index,
                const RoomListing& room) {
  out.add(listEntryName("online.room", index, "id"), room.roomId);
  out.add(listEntryName("online.room", index, "code"), room.joinCode);
  out.add(listEntryName("online.room", index, "name"), room.name);
  out.add(listEntryName("online.room", index, "name_key"), room.nameKey);
  out.add(listEntryName("online.room", index, "message"), room.message);
  out.add(listEntryName("online.room", index, "host_name"), room.hostName);
  out.add(listEntryName("online.room", index, "state"), std::string{listingStateName(room.state)});
  out.add(listEntryName("online.room", index, "mode"), room.mode);
  out.add(listEntryName("online.room", index, "players"), static_cast<double>(room.players));
  out.add(listEntryName("online.room", index, "capacity"), static_cast<double>(room.capacity));
  out.add(listEntryName("online.room", index, "ping"), static_cast<double>(room.pingMs));
  out.add(listEntryName("online.room", index, "joinable"),
          hasSeat(room) && modeAvailable(s, room.mode));
}

void addList(SettingsOut& out, const OnlineRoomsState& s) {
  const RoomDirectory& directory = directoryOf(s);
  const DirectoryState state = directory.state();
  out.add("online.list.state", std::string{state == DirectoryState::Loading ? "loading"
                                           : state == DirectoryState::Ready ? "ready"
                                                                            : "unavailable"});
  out.add("online.list.error", std::string{directory.error()});
  const auto rooms = directory.rooms();
  out.add("online.rooms", static_cast<double>(rooms.size()));
  for (std::size_t index = 0; index < rooms.size(); ++index) {
    addListing(out, s, index, rooms[index]);
  }
}

void addProfile(SettingsOut& out, const OnlineRoomsState& s) {
  out.add("online.field", std::string{s.field == OnlineField::Filter ? "filter"
                                      : s.field == OnlineField::Code ? "code"
                                      : s.field == OnlineField::Name ? "name"
                                                                     : ""});
  out.add("online.profile.name", s.profile.name());
  out.add("online.profile.named", s.profile.named());
  out.add("online.profile.icon", s.profile.icon());
  out.add("online.profile.relay_only", s.profile.relayOnly());
  out.add("online.profile.wins", static_cast<double>(s.profile.wins()));
  out.add("online.profile.losses", static_cast<double>(s.profile.losses()));
  out.add("online.profile.draft", s.nameDraft);
  out.add("online.icons", static_cast<double>(OnlineProfile::Icons.size()));
  for (std::size_t index = 0; index < OnlineProfile::Icons.size(); ++index) {
    out.add(listEntryName("online.icon", index, "id"), std::string{OnlineProfile::Icons.at(index)});
  }
}

void addSearch(SettingsOut& out, const OnlineRoomsState& s) {
  out.add("online.can_retry", s.attempt.kind != RoomAttempt::Kind::None);
  out.add("online.filter", s.filter);
  out.add("online.code", s.code);
  out.add("online.code_length", static_cast<double>(s.desc.codeLength));
  out.add("online.quick", s.quick);
  out.add("online.notice", s.notice);
  out.add("online.modes", static_cast<double>(RoomModes.size()));
  for (std::size_t index = 0; index < RoomModes.size(); ++index) {
    out.add(listEntryName("online.mode", index, "id"), std::string{RoomModes[index].id});
    out.add(listEntryName("online.mode", index, "available"),
            modeAvailable(s, RoomModes[index].id));
  }
}

void addMember(SettingsOut& out, const OnlineRoomsState& s, std::size_t index,
               const RoomMember& member) {
  // This player shows with its profile's name and icon; the others with theirs when known.
  out.add(listEntryName("online.member", index, "name"),
          member.local && member.name.empty() ? s.profile.name() : member.name);
  out.add(listEntryName("online.member", index, "icon"),
          member.local ? s.profile.icon()
                       : (member.icon.empty() ? std::string{"egg"} : member.icon));
  out.add(listEntryName("online.member", index, "name_key"), member.nameKey);
  out.add(listEntryName("online.member", index, "host"), member.host);
  out.add(listEntryName("online.member", index, "ready"), member.ready);
  out.add(listEntryName("online.member", index, "local"), member.local);
  out.add(listEntryName("online.member", index, "arriving"), member.arriving);
}

void addRoom(SettingsOut& out, const OnlineRoomsState& s, const RoomView& room) {
  out.add("online.current.code", room.code);
  out.add("online.current.name", room.name);
  out.add("online.current.name_key", room.nameKey);
  out.add("online.current.host", room.isHost);
  out.add("online.current.listed", room.listed);
  out.add("online.current.phase", std::string{roomPhaseName(room.phase)});
  out.add("online.current.mode", room.isHost || room.mode.empty() ? s.mode : room.mode);
  out.add("online.current.capacity", static_cast<double>(room.capacity));
  out.add("online.current.error", room.error);
  out.add("online.current.can_start", room.canStart);
  out.add("online.current.can_ready", room.canReady);
  out.add("online.current.ready", room.localReady);
  out.add("online.current.members", static_cast<double>(room.members.size()));
  out.add("online.current.in_progress", room.inProgress);
  out.add("online.current.open_to_join", room.openToNewPlayers);
  out.add("online.current.coop_difficulty", room.coopDifficulty);
  out.add("online.current.coop_roam", room.coopRoam);
  out.add("online.current.species", room.species);
  out.add("online.current.start_anyway", room.startsAnyway);
  for (std::size_t index = 0; index < room.members.size(); ++index) {
    addMember(out, s, index, room.members[index]);
  }
}

} // namespace

screens::ScreenSettings roomSettings(const OnlineRoomsState& s) {
  SettingsOut out;
  out.add("online.open", s.open);
  out.add("online.sample", s.sample);
  out.add("online.sample_offered", s.sampleOffered);
  addList(out, s);
  addProfile(out, s);
  addSearch(out, s);
  const auto room = backendOf(s).room();
  out.add("online.current.active", room.has_value());
  if (room) {
    addRoom(out, s, *room);
  }
  return out.take();
}

} // namespace dwe::app
