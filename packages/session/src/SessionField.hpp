#pragma once

#include <Field.hpp>
#include <PartnerEffects.hpp>
#include <SessionRecords.hpp>

#include <optional>
#include <string>
#include <utility>

namespace dwe::session {

struct SessionParts;

// The scene's field as the session sees it: its game time drives the clock, its map changes route
// (the area, the hooks, the autosave) and its holds tell when the player is free.
class SessionField {
public:
  explicit SessionField(SessionParts& parts);

  // The field must stay attached only while it lives.
  void attachField(const game::field::Field& field);
  void detachField();
  // Follows the attached field to a new map, each tick.
  void followMap();

  // Where the loaded save left the player, for entering its map; nothing for a new game.
  [[nodiscard]] const std::optional<FieldPlace>& savedPlace() const;
  // A loaded place on a map no mounted pack has is dropped, so the field starts at its start map
  // (SessionPackRecord.hpp); the game tells the player once.
  void dropUnmountedPlace();
  [[nodiscard]] bool takeMovedToFieldStart() { return std::exchange(movedToFieldStart_, false); }
  // Where the player is now: on the attached field's map, else where the loaded save left them.
  [[nodiscard]] std::optional<FieldPlace> currentPlace() const;
  // How the partner feels about the attached field's map, worked out when the map is entered, as
  // the original does on loading a map (map.c: loadMapSetup); neutral without a field.
  [[nodiscard]] game::partner::AreaResponse areaResponse() const { return area_; }
  // Whether the player walks the field freely (tamer.c: tamerGetState() == 0): no map change, no
  // script or care scene holding them, and the field ran game time last tick. Always true without
  // a field.
  [[nodiscard]] bool playerFree() const;
  // Whether a figure of the attached field's map slides.
  [[nodiscard]] bool figuresSliding() const;
  // Whether the player sits on one.
  [[nodiscard]] bool ridingFigure() const;
  // Whether a story script ran at the end of the last tick (IS_SCRIPT_PAUSED == 0): the story
  // tells it each tick. The partner's death and sickness wait for the player free and no script.
  void setScriptRunning(bool running) { scriptRunning_ = running; }
  // What the care rules and the systems see of the rest of the game now (the tamer busy in a map
  // change, how the partner feels about the map).
  [[nodiscard]] game::partner::CareContext careContext() const;

private:
  SessionParts* parts_;
  std::string lastMap_;
  game::partner::AreaResponse area_ = game::partner::AreaResponse::Neutral;
  bool scriptRunning_ = false;
  bool movedToFieldStart_ = false;
};

} // namespace dwe::session
