#pragma once

#include <dwe/screens/screen_settings.hpp>

#include <string>
#include <string_view>
#include <utility>

#include "online/rooms/OnlineProfile.hpp"
#include "online/rooms/OnlineRoomsState.hpp"
#include "online/rooms/RoomBackend.hpp"
#include "online/rooms/RoomDirectory.hpp"

namespace dwe::app {

// The online screens' state: the list, the text typed into the search and code fields, the mode
// the host picked, the quick match's answer and the last notice. Commands come from the UI API's
// online actions (online_*); settings() is what it publishes (online.*).
class OnlineRooms {
public:
  using Desc = OnlineRoomsDesc;

  explicit OnlineRooms(Desc desc) : state_{std::move(desc)} {}

  // Handles an online_* command; false for any other.
  bool handle(contract::CommandId id, const std::string& text, bool flag, double nowSeconds) {
    return handleRoomCommand(state_, id, text, flag, nowSeconds);
  }
  // The same by the command's name, as the co-op rooms' port passes it.
  bool handle(std::string_view name, const std::string& text, bool flag, double nowSeconds) {
    const auto id = contract::commandIdOf(name);
    return id && handle(*id, text, flag, nowSeconds);
  }
  void tick(double nowSeconds);
  // The keyboard's letters, while a field takes them; Enter submits the code field.
  void type(std::string_view text, bool enter, double nowSeconds);
  // The profile's name takes letters from the profile screen, which the rooms screens need not be
  // open for; the search and the code only while they are.
  [[nodiscard]] bool takesText() const {
    return state_.field == OnlineField::Name || (state_.open && state_.field != OnlineField::None);
  }
  [[nodiscard]] bool open() const { return state_.open; }
  [[nodiscard]] bool inRoom() const { return backendOf(state_).room().has_value(); }
  [[nodiscard]] bool sample() const { return state_.sample; }
  void setSampleOffered(bool offered) { state_.sampleOffered = offered; }
  void setSample(bool on, double nowSeconds) { dwe::app::setSample(state_, on, nowSeconds); }

  [[nodiscard]] screens::ScreenSettings settings() const { return roomSettings(state_); }

  [[nodiscard]] const OnlineProfile& profile() const { return state_.profile; }
  // Whether the profile changed since the last call (the game then writes the settings).
  bool takeProfileChanged() { return std::exchange(state_.profileChanged, false); }
  // An online versus ended: the profile's record counts it.
  void recordVersus(bool won);
  // Opens the rooms screens on the room of `code` and joins it, as typing its code does: a guest
  // that dropped out of a game under way goes back to its seat (#356).
  void rejoin(std::string_view code, double nowSeconds);

private:
  OnlineRoomsState state_;
};

} // namespace dwe::app
