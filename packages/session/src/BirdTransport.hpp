#pragma once

#include <CoreError.hpp>
#include <MapHeadLineKeys.hpp>
#include <SectionRules.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::game::story {
class StoryState;
} // namespace dwe::game::story

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// The ruleset section of the bird transport (rules/<id>/bird_transport.yaml).
inline constexpr std::string_view BirdTransportSection = "bird_transport";

// What the carrier says, as line numbers of its MAPHEAD section (shop/script_menu.c:
// tickBirdraTransport, tickBirdraTransportMenu).
struct BirdTransportLines {
  std::int32_t greeting = 0;
  std::int32_t farewell = 0;
  std::int32_t confirm = 0;
  std::int32_t choices = 0;
  // The money box's line (tickShopBitsBox: line 6 of the keeper's section).
  std::int32_t bits = 0;
};

// A place the carrier flies to (BIRDRA_TRANSPORT_TARGETS): the original's map index and entry, the
// trigger that puts it on the list and its price in bits.
struct BirdDestination {
  std::int32_t map = 0;
  std::int32_t entry = 0;
  std::int32_t trigger = 0;
  std::int32_t cost = 0;
  // An added map (`<pack>:<name>`, a dwe addition) instead of the original's index; its trip runs
  // `section`, which warps there by id (apps/docs/modding/new-maps.md#bird-transport).
  std::string mapId;
  std::optional<std::int32_t> section;
};

// A sound of the original's: sound `sound` of slot `slot` (sound.c: playSound).
struct BirdSound {
  std::int64_t slot = 0;
  std::int64_t sound = 0;
};

struct BirdTransportRules {
  // showMapHeadTextbox(..., 0x4d6): the MAPHEAD section of the carrier's lines.
  std::int32_t linesSection = 0;
  // createShopBitsBox -> getShopkeeperLine: the section of the money box's line. The carrier is no
  // shopkeeper of the keepers table, so it is the first keeper's (0x4c4).
  std::int32_t bitsSection = 0;
  BirdTransportLines lines;
  // tickBirdraTransport state 5: the destination's map and entry go to these variables, and the
  // script goes on at this MAPHEAD section ("Hold on tight!", then teleport from the map variable).
  std::int32_t mapVariable = 0;
  std::int32_t entryVariable = 0;
  std::int32_t travelSection = 0;
  // tickSelectionDialogue: while this trigger is set, cancel does not answer the yes-or-no.
  std::int32_t choiceLockTrigger = 0;
  // tickBirdraTransportMenu: a place the player cannot pay for.
  BirdSound refuseSound;
  std::vector<BirdDestination> destinations;
};

core::Result<BirdTransportRules> readBirdTransportRules(const ruleset::Section& section);

// A row of the menu (birdraFillTargetList, calculateBirdramonMenuStrings): the destination's place
// in the rules, whether the money pays for it (the 0x80 flag; red otherwise) and whether the port's
// story lock lets the player be taken there (not a rule of the original: a closed place is red and
// cannot be picked either, so the carrier never takes the money for a trip the lock stops).
struct BirdRow {
  std::size_t destination = 0;
  bool affordable = false;
  bool open = true;

  [[nodiscard]] bool pickable() const { return affordable && open; }
};

// Whether the story lock lets the player be flown to a map, by the original's map index.
using BirdPlaceOpen = std::function<bool(std::int32_t map)>;

// birdraFillTargetList: the destinations whose trigger is set, in the rules' order. Without
// `placeOpen` every place is open.
[[nodiscard]] std::vector<BirdRow> birdRows(const BirdTransportRules& rules,
                                            const game::story::StoryState& story,
                                            std::int32_t money,
                                            const BirdPlaceOpen& placeOpen = {});

struct BirdTransportDesc {
  // The mounted packs, for script/maphead; they must outlive the transport.
  const assets::VirtualFileSystem* files = nullptr;
  // MAPHEAD's line tables the game's systems share; without one, a read of their own.
  std::shared_ptr<MapHeadLineCache> lineCache = nullptr;
  // The money and the story's triggers and variables; they must outlive the transport.
  InventoryAdapter* inventory = nullptr;
  StoryAdapter* story = nullptr;
};

// One visit to the carrier: the rows taken when it opened, the one the player picked and the trip
// the yes pays for.
class BirdTrip {
public:
  BirdTrip(const BirdTransportDesc* desc, const std::optional<BirdTransportRules>* rules)
      : desc_(desc), rules_(rules) {}

  // tickBirdraTransport state 0: the list, nothing picked yet.
  void start(std::vector<BirdRow> rows);
  void close();
  [[nodiscard]] bool isOpen() const { return open_; }
  [[nodiscard]] const std::vector<BirdRow>& rows() const { return rows_; }
  // tickBirdraTransportMenu's confirm: a row the money pays for is picked and the carrier asks;
  // false for one it does not, or one the story lock keeps closed (the refusal sound).
  bool pick(std::size_t row);
  [[nodiscard]] std::optional<std::size_t> picked() const { return picked_; }
  // State 5, the yes: the map and entry variables, the money; the MAPHEAD section the script goes
  // on at.
  [[nodiscard]] std::int32_t travel();
  // Whether cancel answers no to the yes-or-no (the lock trigger is clear).
  [[nodiscard]] bool choiceCancellable() const;

private:
  const BirdTransportDesc* desc_ = nullptr;
  const std::optional<BirdTransportRules>* rules_ = nullptr;
  bool open_ = false;
  std::vector<BirdRow> rows_;
  std::optional<std::size_t> picked_;
};

// The bird transport the story opens (script_interp.c: CALL_ROUTINE 10 -> shop/script_menu.c:
// tickBirdraTransport): the carrier lists the places whose trigger is set with their price; the
// player picks one he can pay for and says yes, the money goes and the script goes on at the
// MAPHEAD section that flies him there. The rows are taken when the visit opens, as the original
// fills the list once.
class BirdTransport final : public SectionSystem<BirdTransportRules> {
public:
  explicit BirdTransport(BirdTransportDesc desc);

  core::Result<void> startNewGame(GameSession& session) override;

  // tickBirdraTransport state 0: the list. False (closed) without rules, money or story.
  // `placeOpen` (the story lock) marks the places the player may not be taken to.
  bool open(const BirdPlaceOpen& placeOpen = {});
  [[nodiscard]] bool available() const { return sectionRules().has_value(); }
  [[nodiscard]] const BirdTransportRules& rules() const;
  [[nodiscard]] std::int32_t money() const;
  // The visit open now (close, rows, pick, travel).
  template <class Self>
  [[nodiscard]] auto& trip(this Self& self) {
    return std::forward_like<Self&>(self.trip_);
  }

  // The text key of a line of the carrier (resolveMapHeadEntry); empty when MAPHEAD's listing
  // does not have it.
  [[nodiscard]] std::string lineKey(std::int32_t line) const;
  // The money box's line ("Bits {bits}").
  [[nodiscard]] std::string bitsKey() const;

private:
  BirdTransportDesc desc_;
  MapHeadLineKeys lines_{desc_.files, desc_.lineCache};
  BirdTrip trip_{&desc_, &sectionRules()};
};

} // namespace dwe::session
