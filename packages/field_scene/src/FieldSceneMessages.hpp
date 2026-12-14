#pragma once

#include <string_view>

// The log messages of the field's scene, as std::format templates for core::formatMessage.
namespace dwe::app::messages {

inline constexpr std::string_view NoGameClock = "field scene: no game clock";
inline constexpr std::string_view NoNpcActor = "field scene: NPC slot {} has no actor";
inline constexpr std::string_view NoPlayerClip = "field scene: the player has no clip {}";
// The clip id, the model.
inline constexpr std::string_view PartnerClipMissing =
    "field: the partner's model {1} has no clip {0}; it plays its idle";
inline constexpr std::string_view FighterClipMissing =
    "field: the fighter's model {1} has no battle clip {0}; it keeps the clip it plays";
inline constexpr std::string_view PartnerDrawnAs =
    "game: {} has no model of its own; the partner is drawn as {}";
// A problem of a warp of the map entered (assets::warpIssueMessage): the field disables the warp,
// or for a problem that leaves it working (assets::disablesWarp) only names it.
inline constexpr std::string_view WarpDisabled = "game: {}; the warp is disabled";
inline constexpr std::string_view WarpProblem = "game: {}";
// The asset of a door model, DOOR\DOORnn.TMD (dwx asset_names.hpp).
inline constexpr std::string_view DoorModelId = "model/door/door{:02}";
inline constexpr std::string_view DoorModelMissing =
    "[port:field-objects] loadDoors (map_object.c:355 loadStaticTMD): {}: {}; the object is not "
    "drawn";
inline constexpr std::string_view PropModelMissing =
    "[port:field-objects] the model {} of the field's props: {}; they are not drawn";
inline constexpr std::string_view SpriteCharactersMissing =
    "field: no {}: the sprite characters stay sprites";
inline constexpr std::string_view SpriteCharactersUnreadable =
    "field: {}: {}; the sprite characters stay sprites";
inline constexpr std::string_view SpriteCharacterModelMissing =
    "field: the {} of map {} stays a sprite: {}";
inline constexpr std::string_view SpriteCharacterClipMissing =
    "field: the {} of map {} has no animation {}; it stands with its idle";

} // namespace dwe::app::messages
