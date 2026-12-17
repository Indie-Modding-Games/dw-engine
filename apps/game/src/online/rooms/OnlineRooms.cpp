#include "online/rooms/OnlineRooms.hpp"

#include <algorithm>
#include <string>

namespace dwe::app {

bool roomCodeCharacter(char value) {
  return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'z') ||
         (value >= 'A' && value <= 'Z');
}

// The letters a room filter keeps: printable text, one line.
bool filterCharacter(char value) {
  return static_cast<unsigned char>(value) >= ' ' && value != '\x7f';
}

RoomDirectory& directoryOf(const OnlineRoomsState& s) {
  return s.sample && s.desc.sampleDirectory ? *s.desc.sampleDirectory : *s.desc.directory;
}

RoomBackend& backendOf(const OnlineRoomsState& s) {
  return s.sample && s.desc.sampleBackend ? *s.desc.sampleBackend : *s.desc.backend;
}

bool modeAvailable(const OnlineRoomsState& s, std::string_view mode) {
  const auto found = std::ranges::find(RoomModes, mode, &RoomMode::id);
  return found != RoomModes.end() && found->exists && backendOf(s).playable(mode);
}

void setSample(OnlineRoomsState& s, bool on, double nowSeconds) {
  if (on == s.sample || (on && (!s.desc.sampleDirectory || !s.desc.sampleBackend))) {
    return;
  }
  backendOf(s).leave();
  s.sample = on;
  s.quick.clear();
  s.notice.clear();
  directoryOf(s).refresh(nowSeconds);
}

void commitName(OnlineRoomsState& s) {
  s.field = OnlineField::None;
  if (s.profile.setName(s.nameDraft)) {
    s.profileChanged = true;
  } else {
    s.notice = "name_empty";
  }
  s.nameDraft = s.profile.named() ? s.profile.name() : std::string{};
}

void retry(OnlineRoomsState& s, double nowSeconds) {
  s.quick.clear();
  s.notice.clear();
  backendOf(s).leave();
  switch (s.attempt.kind) {
  case RoomAttempt::Kind::Host:
    s.mode = "campaign";
    backendOf(s).host(s.attempt.listed, nowSeconds);
    break;
  case RoomAttempt::Kind::Listing:
    s.mode = s.attempt.listing.mode;
    backendOf(s).join(s.attempt.listing, nowSeconds);
    break;
  case RoomAttempt::Kind::Code:
    s.mode = "campaign";
    backendOf(s).joinByCode(s.attempt.code, nowSeconds);
    break;
  case RoomAttempt::Kind::None:
    break;
  }
}

void joinTyped(OnlineRoomsState& s, double nowSeconds) {
  s.quick.clear();
  s.notice.clear();
  s.field = OnlineField::None;
  if (s.code.size() != s.desc.codeLength) {
    s.notice = "bad_code";
    return;
  }
  s.mode = "campaign";
  s.attempt =
      RoomAttempt{.kind = RoomAttempt::Kind::Code, .listed = false, .listing = {}, .code = s.code};
  backendOf(s).joinByCode(s.code, nowSeconds);
}

void quickMatch(OnlineRoomsState& s, double nowSeconds) {
  s.notice.clear();
  s.quick.clear();
  if (directoryOf(s).state() != DirectoryState::Ready) {
    s.quick = "none";
    return;
  }
  for (const RoomListing& room : directoryOf(s).rooms()) {
    if (hasSeat(room) && modeAvailable(s, room.mode)) {
      s.mode = room.mode;
      s.attempt = RoomAttempt{
          .kind = RoomAttempt::Kind::Listing, .listed = true, .listing = room, .code = {}};
      backendOf(s).join(room, nowSeconds);
      return;
    }
  }
  s.quick = "none";
}

void keepCode(OnlineRoomsState& s, std::string_view text) {
  s.code.clear();
  for (const char value : text) {
    if (roomCodeCharacter(value) && s.code.size() < s.desc.codeLength) {
      s.code.push_back(value);
    }
  }
}

void OnlineRooms::recordVersus(bool won) {
  state_.profile.recordVersus(won);
  state_.profileChanged = true;
}

void OnlineRooms::rejoin(std::string_view code, double nowSeconds) {
  static_cast<void>(handle(contract::CommandId::OnlineOpen, {}, false, nowSeconds));
  static_cast<void>(handle(contract::CommandId::OnlineCode, std::string{code}, false, nowSeconds));
  joinTyped(state_, nowSeconds);
}

namespace {

void typeName(OnlineRoomsState& s, std::string_view text, bool enter) {
  // Letters as typed (a letter may take several bytes); cleanName keeps the name's length.
  std::string draft = s.nameDraft;
  draft.append(text);
  s.nameDraft = OnlineProfile::cleanName(draft);
  if (draft.ends_with(' ') && !s.nameDraft.empty()) {
    s.nameDraft.push_back(' ');
  }
  if (enter) {
    commitName(s);
  }
}

} // namespace

void OnlineRooms::type(std::string_view text, bool enter, double nowSeconds) {
  if (!takesText()) {
    return;
  }
  OnlineRoomsState& s = state_;
  if (s.field == OnlineField::Name) {
    typeName(s, text, enter);
    return;
  }
  const bool code = s.field == OnlineField::Code;
  std::string& typed = code ? s.code : s.filter;
  const std::size_t limit = code ? s.desc.codeLength : FilterLength;
  for (const char value : text) {
    const bool fits = code ? roomCodeCharacter(value) : filterCharacter(value);
    if (fits && typed.size() < limit) {
      typed.push_back(value);
    }
  }
  if (enter && code) {
    joinTyped(s, nowSeconds);
  } else if (enter) {
    s.field = OnlineField::None;
  }
}

void OnlineRooms::tick(double nowSeconds) {
  directoryOf(state_).tick(nowSeconds);
  backendOf(state_).tick(nowSeconds);
}

} // namespace dwe::app
