#pragma once

#include <CommandId.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "online/rooms/OnlineProfile.hpp"
#include "online/rooms/RoomBackend.hpp"
#include "online/rooms/RoomDirectory.hpp"

namespace dwe::app {

// The game modes a room offers, in the screens' order. Training and free play exist in rooms only
// as names for now: the screens show them as unavailable.
struct RoomMode {
  std::string_view id;
  // Played over rooms at all (the backend can still refuse it, RoomBackend::playable).
  bool exists = false;
};

inline constexpr auto RoomModes = std::to_array<RoomMode>({
    {.id = "campaign", .exists = true},
    {.id = "versus", .exists = true},
    {.id = "training", .exists = false},
    {.id = "free", .exists = false},
});

// The text field of the search screen that takes the keyboard's letters.
enum class OnlineField { None, Filter, Code, Name };

// What OnlineRooms is built from.
struct OnlineRoomsDesc {
  std::unique_ptr<RoomDirectory> directory;
  std::unique_ptr<RoomBackend> backend;
  // The sample source, swapped in by setSample (development).
  std::unique_ptr<RoomDirectory> sampleDirectory;
  std::unique_ptr<RoomBackend> sampleBackend;
  // Whether the screens may offer the sample switch (the developer tools are on).
  bool sampleOffered = false;
  std::size_t codeLength = 4;
  // The player's online profile (OnlineProfile.hpp), as the settings keep it.
  OnlineProfile profile;
};

// What the player last asked to get into a room, which «Retry» asks again.
struct RoomAttempt {
  enum class Kind { None, Host, Listing, Code } kind = Kind::None;
  bool listed = false;
  RoomListing listing;
  std::string code;
};

// What OnlineRooms keeps: the list and room sources, the text typed into the search, code and
// name fields, the mode the host picked, the quick match's answer and the last notice.
struct OnlineRoomsState {
  explicit OnlineRoomsState(OnlineRoomsDesc given)
      : desc{std::move(given)}, sampleOffered{desc.sampleOffered}, profile{desc.profile} {}

  OnlineRoomsDesc desc;
  bool sampleOffered = false;
  bool sample = false;
  bool open = false;
  OnlineField field = OnlineField::None;
  std::string filter;
  std::string code;
  std::string mode = "campaign";
  // The quick match's answer: "" (not asked), "none" (no room to join: offer to create one).
  std::string quick;
  // The last thing to tell the player that is not the room's own error (online.notice.<code>).
  std::string notice;
  OnlineProfile profile;
  bool profileChanged = false;
  // The name being typed on the profile screen.
  std::string nameDraft;
  RoomAttempt attempt;
};

// The longest room filter, and the letters a filter and a room code keep.
inline constexpr std::size_t FilterLength = 24;
[[nodiscard]] bool codeCharacter(char value);
[[nodiscard]] bool filterCharacter(char value);

// The steps the online commands, the keyboard and the settings share (OnlineRooms*.cpp).
[[nodiscard]] RoomDirectory& directoryOf(const OnlineRoomsState& s);
[[nodiscard]] RoomBackend& backendOf(const OnlineRoomsState& s);
[[nodiscard]] bool modeAvailable(const OnlineRoomsState& s, std::string_view mode);
void setSample(OnlineRoomsState& s, bool on, double nowSeconds);
void commitName(OnlineRoomsState& s);
void retry(OnlineRoomsState& s, double nowSeconds);
void joinTyped(OnlineRoomsState& s, double nowSeconds);
void quickMatch(OnlineRoomsState& s, double nowSeconds);
void keepCode(OnlineRoomsState& s, std::string_view text);
// An online_* command or a room step of the co-op lobby (coop_host, coop_join with a code,
// coop_ready, coop_start); false for any other (OnlineRoomCommands.cpp).
bool handleRoomCommand(OnlineRoomsState& s, contract::CommandId id, const std::string& text,
                       bool flag, double nowSeconds);
[[nodiscard]] screens::ScreenSettings roomSettings(const OnlineRoomsState& s);

} // namespace dwe::app
