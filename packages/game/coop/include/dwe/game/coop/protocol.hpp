#pragma once

#include <dwe/core/error.hpp>
#include <dwe/net/datagram.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace dwe::game::coop {

using PlayerId = std::uint8_t;
inline constexpr PlayerId HostPlayerId = 0;
// The first guest's id. Guests take the lowest free id up to MaxPlayers - 1 (the host gives it in
// its welcome); nothing in the protocol is fixed to two players.
inline constexpr PlayerId GuestPlayerId = 1;
inline constexpr std::size_t MaxPlayers = 4;
// 3: co-op battles (#363). 4: the owner's player states, the host's corrections and the roster
// (#353, #354, #355). 5: the shared world's interactions: story facts, live map edits, the
// ground items and the claims on items two players could take (#357). 6: both partners fight
// together: the guest's battle offer, the allies of a battle begin, their figures and the
// spoils' departure (#351, #361). 7: rooms of up to four players' lobby and the sync diagnostics
// (#352, #359). 8: item trades between players (#360). 9: every guest's partner fights: battles
// started by any guest, every free guest an ally, each fighter's revive countdown in the frames
// and an item's target partner (#351, #361, #362). 10: a game in progress takes players: the
// host's seat key in its welcome and a returning guest's in its hello, the lobby's game under way
// and whether it takes new players, and the refusal of a room closed to them (#352, #356). 11: the
// world's clock, the host's, told to every guest, and who of the players trains (#365). 12: the
// items thrown in a battle in its frames (the guest's screen draws them) and the host's co-op
// difficulty in the lobby (#351, #361, #352). 13: the folder battle mode. 14: world ask
// revisions, scripted clips, held partners, partner forms and map NPCs in the snapshots, NPC
// events per player. 15: the host's poop piles and the guests' battle HUD. 16: a fighter that ran
// off a battle in its frames. 17: the host's weather in its world clock (#455); robust training
// sessions, the host's table of them (#460); the battle's cues and sparks in its frames, which the
// guests' views run the techniques' effects and the hit sparks from; friendly duels between players
// (#458); a pile scooped up with the poop cleanup, asked of the host like an eat (#461); each
// player's Folder starting stance in its battle profile (#406); the room's free roam in the lobby,
// each player's map and fight in the roster, the players of a host-less map and a map's live edits
// for a player that comes to it (#450). 18: the lead of a host-less map in the roster, its NPCs
// relayed to the others there, the NPCs a battle there took off and its ground, claimed through
// the host (#450). 21: a teleport count in the entity and player states, so a viewer draws a jump
// as one even after a long loss (#439).
inline constexpr std::uint32_t ProtocolVersion = 21;
// The teleport counts wrap at this (they ride in the motion byte's free bits).
inline constexpr std::uint8_t TeleportWrap = 32;

[[nodiscard]] constexpr bool validPlayer(PlayerId id) {
  return id < MaxPlayers;
}
[[nodiscard]] constexpr bool validGuest(PlayerId id) {
  return id != HostPlayerId && validPlayer(id);
}

// A worst-case 255-byte map id plus 48 entities fits in one 1200-byte unreliable datagram,
// including ChannelPeerLink's one-byte lane tag. JoinState travels reliably and can carry more.
inline constexpr std::size_t MaxSnapshotEntities = 48;
// A map NPC's id in the snapshots is this plus its slot; the players' and partners' stay under it.
inline constexpr std::uint16_t NpcNetworkBase = 0x100;
inline constexpr std::size_t MaxJoinEntities = 128;
inline constexpr std::int32_t MaxWorldCoordinate = 1'000'000;
inline constexpr std::int32_t MaxViewCoordinate = 1'000'000;
inline constexpr std::size_t MaxProfileChunkBytes = 1000;
inline constexpr std::uint16_t MaxProfileChunks = 128;
inline constexpr std::size_t MaxProfileBytes = MaxProfileChunkBytes * MaxProfileChunks;

struct Identity {
  std::uint32_t protocol = ProtocolVersion;
  std::string gameVersion;
  std::string contentHash;

  friend bool operator==(const Identity&, const Identity&) = default;
};

struct Hello {
  Identity identity;
  std::string playerName;
  // A guest coming back to a room it dropped from: the seat key the host's welcome gave it there
  // (0 for a new player). The host gives it its seat and player id back.
  std::uint64_t rejoinKey = 0;

  friend bool operator==(const Hello&, const Hello&) = default;
};

enum class RejectReason : std::uint8_t {
  None,
  ProtocolMismatch,
  VersionMismatch,
  ContentMismatch,
  RoomFull,
  Busy,
  // The game is under way and its host closed it to new players (a returning one still gets in).
  Closed,
};

struct Welcome {
  Identity identity;
  bool accepted = false;
  PlayerId assignedPlayer = GuestPlayerId;
  RejectReason reason = RejectReason::None;
  std::uint64_t sessionId = 0;
  // The host's name (its online profile), so the guest can show it. Only an accepted welcome
  // carries it, at its end: a rejected one stays as the first protocol had it, so an older guest
  // still reads why it was rejected. Empty from an older host.
  std::string hostName;
  // The guest's key to its seat: given back in its hello (Hello::rejoinKey), it returns to the same
  // seat and player id after a drop. Accepted welcomes only; 0 from an older host.
  std::uint64_t seatKey = 0;

  friend bool operator==(const Welcome&, const Welcome&) = default;
};

// The guest's lobby readiness; it never grants authority to select or start the shared world.
struct Ready {
  bool ready = false;

  friend bool operator==(const Ready&, const Ready&) = default;
};

// Input values use signed 15-bit stick coordinates. A click target is in integral world units.
struct FieldCommand {
  std::int16_t stickX = 0;
  std::int16_t stickY = 0;
  bool run = false;
  bool cancelTarget = false;
  bool confirm = false;
  std::optional<std::pair<std::int32_t, std::int32_t>> moveTarget;

  friend bool operator==(const FieldCommand&, const FieldCommand&) = default;
};

struct Commands {
  std::uint32_t sequence = 0;
  FieldCommand field;

  friend bool operator==(const Commands&, const Commands&) = default;
};

enum class Motion : std::uint8_t { Idle, Walk, Run };
enum class EntityRole : std::uint8_t { Player, Partner, Npc };

// A script's clip instead of the motion's: the original's animation id and a start count, so the
// same clip started again plays again on the other machines.
struct ActionClip {
  std::uint16_t clip = 0;
  std::uint8_t starts = 0;

  friend bool operator==(const ActionClip&, const ActionClip&) = default;
};

// Positions are signed integral world units and yaw covers one turn in 16 bits. Quantization is
// part of the protocol so the host and guests do not exchange native floats.
struct EntityState {
  std::uint16_t networkId = 0;
  PlayerId owner = HostPlayerId;
  EntityRole role = EntityRole::Npc;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;
  Motion motion = Motion::Idle;
  std::optional<ActionClip> action = std::nullopt;
  // Bumped (mod TeleportWrap) each time the sender put the entity somewhere without a move.
  std::uint8_t teleports = 0;

  friend bool operator==(const EntityState&, const EntityState&) = default;
};

// `npcsWhole`: every NPC of the map is listed (none, when it has none); false when some were left
// out to fit the datagram, so a guest takes no missing one for gone.
struct Snapshot {
  std::string mapId;
  std::uint32_t worldTick = 0;
  std::uint32_t acknowledgedCommand = 0;
  std::vector<EntityState> entities;
  bool npcsWhole = false;

  friend bool operator==(const Snapshot&, const Snapshot&) = default;
};

struct JoinState {
  std::uint32_t formatVersion = 1;
  std::string mapId;
  std::uint32_t worldTick = 0;
  std::uint32_t saveTransferId = 0;
  std::uint16_t saveChunkCount = 0;
  std::vector<EntityState> entities;

  friend bool operator==(const JoinState&, const JoinState&) = default;
};

struct ViewState {
  PlayerId player = GuestPlayerId;
  std::uint32_t sequence = 0;
  std::string mapId;
  std::int32_t left = 0;
  std::int32_t top = 0;
  std::int32_t right = 0;
  std::int32_t bottom = 0;

  friend bool operator==(const ViewState&, const ViewState&) = default;
};

// A reliable, bounded piece of the guest's full save profile. The app assembles the complete save
// and extracts only the visitor data approved by the session rules; this protocol layer does not
// depend on save, partner, session, or field modules.
enum class ProfilePayloadKind : std::uint8_t { GuestSave, HostSave };

struct ProfileChunk {
  std::uint32_t transferId = 0;
  std::uint16_t index = 0;
  std::uint16_t count = 0;
  ProfilePayloadKind kind = ProfilePayloadKind::GuestSave;
  net::Bytes bytes;

  friend bool operator==(const ProfileChunk&, const ProfileChunk&) = default;
};

// Co-op battles (apps/docs/architecture/multiplayer.md, §6 decision 3; coop-combat.md): one battle
// at a time runs in the shared world, on the host's simulation, and the partner of whoever started
// it fights, with the partners of the players there who are free to join (its allies). A player
// without a partner in it watches and helps with items from their own bag and cheers for the
// finisher.

// A battle's fighters and figures are few: the partner, up to three enemies and the other players'
// partners, and the NPCs the battle holds on the map (those that run off as it opens and walk away
// after it).
inline constexpr std::size_t MaxBattleEnemies = 3;
inline constexpr std::size_t MaxBattleFighters = MaxBattleEnemies + MaxPlayers;
inline constexpr std::size_t MaxBattleFigures = 24;
inline constexpr std::size_t MaxBattleMoves = 64;
inline constexpr std::size_t MaxBattleLeavers = 64;
// A map NPC slot, or this for the fighting partner, or allyFigureSlot for an ally.
inline constexpr std::int16_t PartnerFigureSlot = -1;
[[nodiscard]] constexpr std::int16_t allyFigureSlot(PlayerId owner) {
  return static_cast<std::int16_t>(-2 - static_cast<std::int16_t>(owner));
}
inline constexpr std::int16_t LowestFigureSlot = allyFigureSlot(MaxPlayers - 1);

// The visiting partner as the guest's game has it, for the host to build its fighter from its own
// tables (session::VisitingPartner): its species, the stats in the original's order (HP, MP,
// offense, defense, speed, brain), HP and MP now, charge mode, the move slots of its species' row
// equipped in the four places (-1 for none), the care values the battle reads, what it knows and
// the stance its player starts a Folder battle in (game::battle::Stance).
struct BattleFighterProfile {
  std::string species;
  std::array<std::int32_t, 6> stats{};
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::uint8_t chargeMode = 1;
  std::array<std::int8_t, 4> equipped{-1, -1, -1, -1};
  std::int32_t discipline = 0;
  std::int32_t tiredness = 0;
  bool sick = false;
  bool injured = false;
  std::vector<std::string> knownMoves;
  std::uint8_t startStance = 0;

  friend bool operator==(const BattleFighterProfile&, const BattleFighterProfile&) = default;
};

// The guest touched an enemy (its map's script started a battle): it asks the host to run it with
// its partner. `ask` is the guest's own count, which the answer names.
struct BattleAsk {
  std::uint32_t ask = 0;
  std::string mapId;
  // The map NPC slots the enemies are, in their order, joiners included.
  std::vector<std::int16_t> enemyNpcs;
  bool fixedFight = false;
  bool predefined = false;
  BattleFighterProfile fighter;

  friend bool operator==(const BattleAsk&, const BattleAsk&) = default;
};

// Whether the guest's partner is free to join a battle the host starts on its map, and as what
// fighter (sent when either changes): not while the guest is in a menu, a scene or a battle of its
// own (apps/docs/architecture/coop-combat.md §3). `partnerDying` blocks co-op battles on its map.
struct BattleOffer {
  bool available = false;
  BattleFighterProfile fighter;
  bool partnerDying = false;

  friend bool operator==(const BattleOffer&, const BattleOffer&) = default;
};

// A battle began on the host: who started it (that player's partner fights), the guest's ask it
// answers (0 when the host started it), the map, the NPC slot of each enemy, each fighter's
// species (the partner's first, then the enemies', then the allies'), the player of each ally and
// whether it plays the Folder battle system. `moves` holds each fighter's equipped move ids in the
// same order ("" for an empty place, all empty for an enemy); none from an older host.
using BattleMoveIds = std::array<std::string, 4>;
struct BattleBegin {
  std::uint32_t battle = 0;
  PlayerId starter = HostPlayerId;
  std::uint32_t ask = 0;
  std::string mapId;
  std::vector<std::int16_t> enemyNpcs;
  std::vector<std::string> species;
  bool fixedFight = false;
  std::vector<PlayerId> allies;
  bool folder = false;
  std::vector<BattleMoveIds> moves{};
  // A friendly duel (protocol version 17): the one enemy is this player's partner, which it
  // commands (its figure slot is allyFigureSlot of it); the starter's partner is its opponent.
  std::optional<PlayerId> duelRival{};

  friend bool operator==(const BattleBegin&, const BattleBegin&) = default;
};

// Why the host did not run the battle the guest asked for.
enum class BattleRefusal : std::uint8_t {
  // Another battle runs in the world (the guest watches that one instead), or the guest's wild
  // enemies are already gone from the host's map: no battle.
  Busy,
  // The guest is not on the host's map, or its enemies are not there: the guest's game runs it
  // solo.
  NotHere,
  // The host's game could not start it (a screen, a scene or a script holds it, or the start
  // failed): the guest's game runs it solo.
  Failed,
  // A partner on the host's map dies or waits to be reborn: no battle starts until it is back.
  PartnerDying,
};

struct BattleRefused {
  std::uint32_t ask = 0;
  BattleRefusal reason = BattleRefusal::Busy;

  friend bool operator==(const BattleRefused&, const BattleRefused&) = default;
};

// What the battle screen shows, as the original's battle steps it.
enum class BattlePhase : std::uint8_t { Intro, Fight, Victory, End, Closing };

// A fighter's bars: HP and MP, their maxima, whether it is down and, for a partner down, the
// whole seconds its revive countdown shows (0: none shown). `order`: in the Classic battle its
// command's number, in a Folder battle its active order's move place + 1 (0: none, the row names
// `stance`). `status` is the game::battle::StatusEffect its row shows; `hpBarShown` follows
// Battle::hpBarShown; `ranOff`: a co-op ally that left the battle (game::battle::Departure::Fled).
struct BattleFighterState {
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::int32_t maxHp = 0;
  std::int32_t maxMp = 0;
  bool down = false;
  std::uint8_t reviveSeconds = 0;
  std::uint8_t order = 0;
  std::uint8_t stance = 0;
  std::uint8_t status = 0;
  bool hpBarShown = true;
  bool ranOff = false;

  friend bool operator==(const BattleFighterState&, const BattleFighterState&) = default;
};

// A body the battle holds on the map (app::FighterFigure): the partner or an NPC slot, where it
// stands (integral world units) and faces, the clip it plays and how often it started, whether it
// stands frozen on its first frame, and its clip's pace in sixteenths.
struct BattleFigure {
  std::int16_t slot = PartnerFigureSlot;
  std::int32_t x = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;
  std::uint16_t clip = 0;
  std::uint32_t starts = 0;
  bool frozen = false;
  std::uint8_t pace = 16;

  friend bool operator==(const BattleFigure&, const BattleFigure&) = default;
};

enum class BattleThrowStage : std::uint8_t { Hand, Flight, Landed };

struct BattleThrow {
  std::uint16_t serial = 0;
  PlayerId thrower = HostPlayerId;
  std::string item;
  BattleThrowStage stage = BattleThrowStage::Hand;
  std::int32_t x = 0;
  std::int32_t z = 0;
  std::int32_t height = 0;
  std::uint8_t target = 0;

  friend bool operator==(const BattleThrow&, const BattleThrow&) = default;
};
inline constexpr std::size_t MaxBattleThrows = MaxPlayers;

// The Folder battle's orders and plate (apps/docs/architecture/folder-battle.md); an order's target
// is none when its move needs none.
inline constexpr std::size_t MaxBattleQueue = 2;
inline constexpr std::uint8_t LastOrderPhase = 5;
inline constexpr std::uint8_t LastOrderEnd = 4;
inline constexpr std::uint8_t LastOrderProblem = 8;
struct BattleOrderShown {
  std::uint8_t slot = 0;
  std::optional<std::uint8_t> target{};

  friend bool operator==(const BattleOrderShown&, const BattleOrderShown&) = default;
};

// An order that ended other than done (game::battle::OrderNotice): its move place, how and why it
// ended (OrderEnd, OrderProblem) and the move place of the order that replaced it.
struct BattleOrderNotice {
  std::uint8_t slot = 0;
  std::uint8_t end = 0;
  std::uint8_t problem = 0;
  std::optional<std::uint8_t> by{};

  friend bool operator==(const BattleOrderNotice&, const BattleOrderNotice&) = default;
};

// The Folder plate of a frame's partner (game::battle::FolderFighter as the HUD reads it);
// `brokenSeconds` is 0 when not broken.
struct BattleFolderPlate {
  std::optional<BattleOrderShown> active{};
  std::uint8_t phase = 0;
  std::uint8_t phasePercent = 0;
  bool committed = false;
  std::vector<BattleOrderShown> queue{};
  std::optional<std::uint8_t> target{};
  std::uint8_t stance = 0;
  std::uint16_t bar = 0;
  std::uint16_t barMax = 0;
  std::uint8_t brokenSeconds = 0;
  std::optional<BattleOrderNotice> notice{};

  friend bool operator==(const BattleFolderPlate&, const BattleFolderPlate&) = default;
};

// What a battle frame of the host started that the guests' views play themselves
// (apps/docs/architecture/coop-combat.md §7.2): an attack of `fighter` with move `move` (its number
// in the move table) at `other`; an attack of `fighter` that touched `other` (its effect learns the
// hit); `fighter` hit or blocking (it loses its own effect). `tick` is the battle frame it
// happened on.
enum class BattleCueKind : std::uint8_t { Attack, Landed, Struck };
struct BattleCue {
  std::uint32_t tick = 0;
  BattleCueKind kind = BattleCueKind::Attack;
  std::uint8_t fighter = 0;
  std::optional<std::uint8_t> other{};
  std::uint16_t move = 0;

  friend bool operator==(const BattleCue&, const BattleCue&) = default;
};

// A hit spark the battle made (game::battle::HitParticles::spawn): its kind of spark and colour,
// where it burst (the original's axes), on whom and its lifetime.
struct BattleSpark {
  std::uint32_t tick = 0;
  std::uint8_t spark = 0;
  std::uint8_t kind = 0;
  std::uint8_t fighter = 0;
  std::array<std::int32_t, 3> at{};
  std::int16_t lifetime = 0;

  friend bool operator==(const BattleSpark&, const BattleSpark&) = default;
};
// A frame lists those of the last CueFrames battle frames, so a lost frame loses none.
inline constexpr std::uint32_t CueFrames = 8;
inline constexpr std::size_t MaxBattleCues = 24;
inline constexpr std::size_t MaxBattleSparks = 8;

enum class BattleOutcome : std::uint8_t { Victory, Fled, Defeat };

// One battle frame as the host shows it (20 a second, unreliable: a lost one is followed by the
// next). `command` is the current command of the partner the guest commands (the fighting one when
// it has none in the battle) and `menu` the battle command numbers the strip offers it now, in the
// strip's order; `bagAvailable`, the finisher gauge's progress and goal (0 without a finisher) and
// the Folder plate (in a Folder battle) are that partner's too; `finisherCharging` is the battle's.
// `outcome`: how the battle ended, once it has. `tick` counts the battle's frames.
struct BattleFrame {
  std::uint32_t battle = 0;
  std::uint32_t frame = 0;
  BattlePhase phase = BattlePhase::Intro;
  std::uint8_t command = 0;
  std::vector<std::uint8_t> menu;
  bool bagAvailable = false;
  bool finisherCharging = false;
  std::vector<BattleFighterState> fighters;
  std::vector<BattleFigure> figures;
  std::vector<BattleThrow> throws;
  std::uint16_t finisherProgress = 0;
  std::uint16_t finisherGoal = 0;
  std::optional<BattleFolderPlate> folder{};
  std::optional<BattleOutcome> outcome{};
  std::uint32_t tick = 0;
  std::vector<BattleCue> cues{};
  std::vector<BattleSpark> sparks{};

  friend bool operator==(const BattleFrame&, const BattleFrame&) = default;
};

// What the guest does in a battle: with a partner in it, a command of the strip for that partner
// (`value`, the battle's command number); as its starter the end box's close; in any role an item
// of its own bag thrown (`item`, an item id; `value` the fighter it flies to plus one, 0 for the
// thrower's own partner or the fighting one) and a cheer (a press of the finisher's charge). In a
// Folder battle (apps/docs/architecture/folder-battle.md) its partner takes orders instead of
// commands: an order (`value`, battleOrderValue's slot and target) and a stance (`value`, the
// Stance).
enum class BattleActionKind : std::uint8_t { Command, ThrowItem, Cheer, CloseEnd, Order, Stance };

// An order's slot and target in one value: (target + 1) x OrderSlots + slot, target 0 for none.
inline constexpr std::int32_t OrderSlots = 4;
inline constexpr std::int32_t LastStance = 3;
inline constexpr std::uint8_t LastBattleStatus = 4;
[[nodiscard]] constexpr std::int32_t battleOrderValue(std::int32_t slot,
                                                      std::optional<std::int32_t> target) {
  return ((target ? *target + 1 : 0) * OrderSlots) + slot;
}

struct BattleAction {
  std::uint32_t battle = 0;
  BattleActionKind kind = BattleActionKind::Command;
  std::int32_t value = 0;
  std::string item;

  friend bool operator==(const BattleAction&, const BattleAction&) = default;
};

// What the battle left the visiting partner (game::battle::BattleResult's partner side), for the
// guest's game to apply to it: HP and MP at the end, the stat raises, the moves learned, the care
// and time it costs, the lives lost, what its brain opened and what the partner did.
struct BattleSpoils {
  std::int32_t hp = 0;
  std::int32_t mp = 0;
  std::array<std::int32_t, 6> statGains{};
  std::vector<std::string> learnedMoves;
  bool injured = false;
  std::array<std::int32_t, 4> care{}; // happiness, discipline, tiredness, battles
  std::int32_t food = 0;
  std::int32_t livesLost = 0;
  std::int32_t elapsedMinutes = 0;
  bool hourCrossed = false;
  std::int32_t lifetimeHoursLost = 0;
  // How the partner left a co-op battle the team's outcome is not its own
  // (game::battle::Departure: 0 none, 1 ran off, 2 knocked out).
  std::uint8_t departure = 0;
  std::vector<std::uint8_t> commandsLearned;
  std::int32_t mpDiscountLearned = 0;
  std::array<std::int32_t, 4> counters{}; // attacks, big hits, blocks, statuses taken
  bool anyoneHit = false;
  bool partnerHit = false;
  std::int64_t frames = 0;

  friend bool operator==(const BattleSpoils&, const BattleSpoils&) = default;
};

// The battle is over on the host (its end box closed and the beaten enemies gone): how it ended,
// the NPC slots that left the map after it, the bits it gave the host's bag and, when the guest's
// partner fought in it, what it left that partner.
struct BattleEnd {
  std::uint32_t battle = 0;
  BattleOutcome outcome = BattleOutcome::Victory;
  std::vector<std::int16_t> leftMap;
  std::int32_t bits = 0;
  std::optional<BattleSpoils> spoils;

  friend bool operator==(const BattleEnd&, const BattleEnd&) = default;
};

// A player's own transform, sent by the guest that owns it (unreliable, about 20 per second). The
// The guest's partner while its own game holds it (a gym course, a care scene, a script): where it
// stands and what it plays. The host draws it there instead of letting it follow the player.
struct HeldPartner {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;
  Motion motion = Motion::Idle;
  std::optional<ActionClip> action = std::nullopt;

  friend bool operator==(const HeldPartner&, const HeldPartner&) = default;
};

// host keeps the newest valid one per player (authority.hpp) and drops stale ones: `sequence` is
// the sender's tick count (60 per second), so it also times the movement, and `epoch` is the newest
// host correction the guest applied, so states sent before it are told apart.
struct PlayerState {
  PlayerId player = GuestPlayerId;
  std::uint32_t sequence = 0;
  std::uint16_t epoch = 0;
  std::string mapId;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;
  Motion motion = Motion::Idle;
  std::optional<ActionClip> action = std::nullopt;
  // As EntityState::teleports, for the player's body.
  std::uint8_t teleports = 0;
  std::optional<HeldPartner> partner = std::nullopt;
  // The player is in a scene of its own (its partner's death or rebirth, an evolution): the others
  // do not draw it, and the host takes no pose from it.
  bool away = false;
  // The player's partner fights a battle of its own game (free roam's markers, #450).
  bool fighting = false;

  friend bool operator==(const PlayerState&, const PlayerState&) = default;
};

// The host puts a guest's player somewhere (it joined, the group changed map, or the host refused
// its state): the guest goes there, on that map, and sends its states with that epoch from then on.
// `exit` is the exit the host's map was entered by, when the guest has to change map; none keeps
// the guest's own map change rules out of it (it enters at the place).
struct PlayerCorrection {
  PlayerId player = GuestPlayerId;
  std::uint16_t epoch = 0;
  std::string mapId;
  std::optional<std::int32_t> exit;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;
  std::uint16_t yaw = 0;

  friend bool operator==(const PlayerCorrection&, const PlayerCorrection&) = default;
};

// Who is in the session, from the host, on every change (reliable). A guest shows exactly these
// players and drops whatever it drew for one that is gone.
struct RosterEntry {
  PlayerId id = HostPlayerId;
  std::string name;
  // The species of the player's partner (empty when it has none).
  std::string partnerSpecies;
  // The map the player stands on, as the host last took it (empty before its first place).
  std::string mapId;
  // The player's partner fights (a battle of the host's or of its own game, #450).
  bool fighting = false;
  // The player's game runs its host-less map for the others there (#450, the map's lead).
  bool lead = false;

  friend bool operator==(const RosterEntry&, const RosterEntry&) = default;
};

struct Roster {
  std::uint32_t revision = 0;
  std::vector<RosterEntry> players;

  friend bool operator==(const Roster&, const Roster&) = default;
};

// Co-op free roam (#450): the other players on a map the host is not on, as their own games last
// reported them, for a guest on that map (unreliable, about 20 a second while it shares the map
// with another player; once empty when it no longer does).
struct MapPlayers {
  std::string mapId;
  std::vector<PlayerState> players;

  friend bool operator==(const MapPlayers&, const MapPlayers&) = default;
};

// A guest's partner as its own game has it now (it evolved, or a load gave it another form).
// The host takes it as the link's player's, never the one named here, and lists it in the roster.
struct PartnerForm {
  PlayerId player = GuestPlayerId;
  std::string species;

  friend bool operator==(const PartnerForm&, const PartnerForm&) = default;
};

// The shared world (#357, multiplayer.md "Shared world interactions"). Every game of the session
// runs its own copy of the host's world; what one player's interactions change in it that the
// others must see goes through the host: a guest's game asks (WorldAsk), the host takes what is
// shared and valid, applies it and tells every guest (WorldChange), numbered by its revision so a
// change is never applied twice. A guest that joins or changes map gets the whole state again
// (WorldSync, GroundItems). An item two players could take at once is claimed first (ItemClaim):
// the host gives it to one of them only.
enum class WorldEditKind : std::uint8_t {
  // A story trigger: `key` the trigger, `value` 1 set or 0 clear (chests, recruits, doors,
  // shops, story events: the original keeps them all as triggers).
  Trigger,
  // A story variable: `key` the variable, `value` its value.
  Variable,
  // A live edit of the map in front of the players (a door or mechanism a script moves): object
  // `key` takes flag `value` (set_obj_visibility).
  MapObject,
  // A live edit of the map: the cells from column `key`, row `value`, `width` by `height`, closed.
  MapBlock,
};

// One change of the shared world, as a new value (setting it twice is setting it once).
struct WorldEdit {
  WorldEditKind kind = WorldEditKind::Trigger;
  std::int32_t key = 0;
  std::int32_t value = 0;
  // MapBlock only.
  std::int16_t width = 0;
  std::int16_t height = 0;

  friend bool operator==(const WorldEdit&, const WorldEdit&) = default;
};

// A reliable message holds at most this many edits (each a few bytes, under the 1200-byte limit).
inline constexpr std::size_t MaxWorldEdits = 64;

// Co-op free roam (#450): the live map edits of a map since it was loaded, for a player that comes
// to it while others stand there (reliable; one message per MaxWorldEdits edits).
struct MapEdits {
  std::string mapId;
  std::vector<WorldEdit> edits;

  friend bool operator==(const MapEdits&, const MapEdits&) = default;
};

// Co-op free roam (#450): the NPCs of a host-less map as its lead's game runs them (the snapshot's
// NPC entities), from the lead to the host and from the host to the others there (unreliable,
// about 20 a second). `tick` counts the lead's sends.
struct LeadNpcs {
  std::string mapId;
  PlayerId lead = GuestPlayerId;
  std::uint32_t tick = 0;
  std::vector<EntityState> npcs;
  bool npcsWhole = false;

  friend bool operator==(const LeadNpcs&, const LeadNpcs&) = default;
};

inline constexpr std::size_t MaxGoneNpcs = 16;

// Co-op free roam (#450): the NPC slots a battle took off a host-less map until it loads again,
// from the game that fought to the host and from the host to the others there (reliable).
struct NpcsGone {
  std::string mapId;
  std::vector<std::int16_t> slots;

  friend bool operator==(const NpcsGone&, const NpcsGone&) = default;
};

// Co-op free roam (#450): another player took the item in `slot` (id `id` of the lead's
// GroundItems) off a host-less map's ground; for that map's lead (reliable).
struct GroundTaken {
  std::string mapId;
  std::int16_t slot = 0;
  std::uint32_t id = 0;

  friend bool operator==(const GroundTaken&, const GroundTaken&) = default;
};

// Co-op free roam (#450): a battle of a host-less map runs on its lead's game, and its messages go
// between the lead and the other guests through the host, each in this envelope. `peer` is the
// player it is for on its way to the host, and the one it came from on its way on (reliable, or
// unreliable for a frame).
using LeadBattleMessage = std::variant<BattleAsk, BattleBegin, BattleRefused, BattleFrame,
                                       BattleAction, BattleEnd, BattleOffer>;
struct LeadBattle {
  PlayerId peer = GuestPlayerId;
  LeadBattleMessage message;

  friend bool operator==(const LeadBattle&, const LeadBattle&) = default;
};

// Co-op free roam (#450): a guest asks to go where player `to` stands («Go to»); the host answers
// with a PlayerCorrection to that player's map and place, or not at all (reliable).
struct TravelAsk {
  PlayerId to = HostPlayerId;

  friend bool operator==(const TravelAsk&, const TravelAsk&) = default;
};

// A guest's game changed the shared world (its script set a trigger, a door moved): the host takes
// what is shared. `ask` is the guest's own count, `seen` the newest host revision its game had
// taken when it made the edits, `mapId` the map the guest was on.
struct WorldAsk {
  std::uint32_t ask = 0;
  std::uint32_t seen = 0;
  std::string mapId;
  std::vector<WorldEdit> edits;

  friend bool operator==(const WorldAsk&, const WorldAsk&) = default;
};

// The shared world changed on the host: its revision (one more than the last change), the player
// whose interaction it was and the ask it answers (0 for the host's own), the map the map edits
// belong to, and the new values.
struct WorldChange {
  std::uint32_t revision = 0;
  PlayerId origin = HostPlayerId;
  std::uint32_t ask = 0;
  std::string mapId;
  std::vector<WorldEdit> edits;

  friend bool operator==(const WorldChange&, const WorldChange&) = default;
};

// The whole of the shared story at the host's `revision`, in `parts` messages: triggers from
// `firstTrigger` and variables from `firstVariable` on, each part the next run of them.
inline constexpr std::size_t MaxSyncTriggers = 4096;
inline constexpr std::size_t MaxSyncVariables = 128;
struct WorldSync {
  std::uint32_t revision = 0;
  std::uint16_t part = 0;
  std::uint16_t parts = 1;
  std::int32_t firstTrigger = 0;
  std::vector<bool> triggers;
  std::int32_t firstVariable = 0;
  std::vector<std::int32_t> variables;

  friend bool operator==(const WorldSync&, const WorldSync&) = default;
};

// An item on the host's ground: its id (new each time an item comes to lie there), its slot, the
// item's id, its cell and its place in integral world units.
struct GroundEntry {
  std::uint32_t id = 0;
  std::uint8_t slot = 0;
  std::string item;
  std::int16_t column = 0;
  std::int16_t row = 0;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;

  friend bool operator==(const GroundEntry&, const GroundEntry&) = default;
};

inline constexpr std::size_t MaxGroundEntries = 16;
inline constexpr std::size_t MaxGroundItemId = 32;

// What lies on the ground of the host's map, sent when it changes and to a guest arriving there:
// on that map a guest's ground is the host's.
struct GroundItems {
  std::string mapId;
  std::uint32_t mapSerial = 0;
  std::vector<GroundEntry> items;

  friend bool operator==(const GroundItems&, const GroundItems&) = default;
};

// What a guest's player takes: a chest's item (`key` the chest's trigger) or an item on the ground
// (`key` its slot, `id` its id in GroundItems).
enum class ClaimKind : std::uint8_t { Chest, GroundItem };

// A guest's player confirmed taking an item another player could take too: its game gives it only
// once the host answers that it was still there (ClaimAnswer), so one item has one taker. `claim`
// is the guest's own count; `mapId` the map the guest stands on.
struct ItemClaim {
  std::uint32_t claim = 0;
  ClaimKind kind = ClaimKind::Chest;
  std::int32_t key = 0;
  std::uint32_t id = 0;
  std::string mapId;

  friend bool operator==(const ItemClaim&, const ItemClaim&) = default;
};

// The host's answer to a claim: granted, the item is the guest's and the world shows it taken
// (WorldChange, GroundItems); refused, someone took it first.
struct ClaimAnswer {
  std::uint32_t claim = 0;
  bool granted = false;

  friend bool operator==(const ClaimAnswer&, const ClaimAnswer&) = default;
};

// A poop pile on a map of the host's world: its tile and its size (partner_impl.c: WORLD_POOP).
struct PileEntry {
  std::int16_t x = 0;
  std::int16_t y = 0;
  std::int32_t size = 0;

  friend bool operator==(const PileEntry&, const PileEntry&) = default;
};

inline constexpr std::size_t MaxMapPiles = 64;
inline constexpr std::size_t MaxPileMapText = 64;

// One map's piles of the host's world, sent to every guest when they change. A `restart` list
// (on join and map change) clears the guest's piles on every map first; its map may be empty.
struct PoopPiles {
  std::string mapId;
  bool restart = false;
  std::vector<PileEntry> piles;

  friend bool operator==(const PoopPiles&, const PoopPiles&) = default;
};

enum class PileAction : std::uint8_t { Leave, Eat, Scoop };

// `ask` is the guest's own count; an eat or a scoop waits for the host's PileAnswer so a pile is
// never taken twice.
struct PileAsk {
  std::uint32_t ask = 0;
  PileAction action = PileAction::Leave;
  std::string mapId;
  std::int16_t x = 0;
  std::int16_t y = 0;
  std::int32_t size = 0;

  friend bool operator==(const PileAsk&, const PileAsk&) = default;
};

// The host's answer to an eat or a scoop: granted with the pile's size, or refused (it was gone).
struct PileAnswer {
  std::uint32_t ask = 0;
  bool granted = false;
  std::int32_t size = 0;

  friend bool operator==(const PileAnswer&, const PileAnswer&) = default;
};

// Item trades between two players of the session (#360; apps/docs/architecture/multiplayer.md,
// "Item trades"). A player asks another on its map, the other accepts or refuses, both put items of
// their own bag on the table and confirm; the host referees it (trade.hpp) and has each side swap
// the items at once. Each bag stays its owner's: the host never writes another player's bag, it
// only asks each side to check and then to apply the swap.
inline constexpr std::size_t MaxTradeItems = 8;
inline constexpr std::uint16_t MaxTradeCount = 999;

// Some of one item (its id in data/items) on the table.
struct TradeItem {
  std::string item;
  std::uint16_t count = 0;

  friend bool operator==(const TradeItem&, const TradeItem&) = default;
};

// A player asks `with` for a trade (to the host).
struct TradeAsk {
  PlayerId with = HostPlayerId;

  friend bool operator==(const TradeAsk&, const TradeAsk&) = default;
};

// The asked player's yes or no (to the host).
struct TradeAnswer {
  std::uint32_t trade = 0;
  bool accept = false;

  friend bool operator==(const TradeAnswer&, const TradeAnswer&) = default;
};

// A player's whole offer, replacing its last one (to the host).
struct TradeOffer {
  std::uint32_t trade = 0;
  std::vector<TradeItem> items;

  friend bool operator==(const TradeOffer&, const TradeOffer&) = default;
};

// A player confirms (or takes back its confirmation of) the table as the state `revision` showed
// it (to the host).
struct TradeConfirm {
  std::uint32_t trade = 0;
  std::uint32_t revision = 0;
  bool confirmed = false;

  friend bool operator==(const TradeConfirm&, const TradeConfirm&) = default;
};

// A player calls the trade off, or takes back its ask (to the host).
struct TradeCancel {
  std::uint32_t trade = 0;

  friend bool operator==(const TradeCancel&, const TradeCancel&) = default;
};

// Asked: waiting for the asked player's answer. Open: both put items on the table. Executing: both
// confirmed; the offers are frozen while each side swaps.
enum class TradePhase : std::uint8_t { Asked, Open, Executing };

// The table as the host holds it, to both players on every change. Index 0 is the asker's side,
// 1 the asked player's. Any change of an offer counts `revision` up and clears both confirmations.
struct TradeState {
  std::uint32_t trade = 0;
  std::array<PlayerId, 2> players{HostPlayerId, GuestPlayerId};
  TradePhase phase = TradePhase::Asked;
  std::uint32_t revision = 0;
  std::array<std::vector<TradeItem>, 2> offers;
  std::array<bool, 2> confirmed{false, false};

  friend bool operator==(const TradeState&, const TradeState&) = default;
};

// The host asks one side to check the swap on its bag: what it gives and what it gets.
struct TradePrepare {
  std::uint32_t trade = 0;
  std::vector<TradeItem> give;
  std::vector<TradeItem> get;

  friend bool operator==(const TradePrepare&, const TradePrepare&) = default;
};

// Both sides can swap: apply it (the swap the prepare named).
struct TradeCommit {
  std::uint32_t trade = 0;

  friend bool operator==(const TradeCommit&, const TradeCommit&) = default;
};

// The other side could not apply it or left before it did: undo the swap if it was applied.
struct TradeRevert {
  std::uint32_t trade = 0;

  friend bool operator==(const TradeRevert&, const TradeRevert&) = default;
};

// How a side's bag takes the swap: fine, it no longer holds what it gives, something it gives
// cannot be traded (the original's rule for throwing away), or it has no room for what it gets.
enum class TradeCheck : std::uint8_t { Ok, Missing, Untradeable, NoRoom };
enum class TradeStep : std::uint8_t { Prepared, Applied };

// A side's answer to a prepare or a commit (to the host).
struct TradeReply {
  std::uint32_t trade = 0;
  TradeStep step = TradeStep::Prepared;
  TradeCheck check = TradeCheck::Ok;

  friend bool operator==(const TradeReply&, const TradeReply&) = default;
};

enum class TradeOutcome : std::uint8_t {
  Done,
  Refused,
  Cancelled,
  // A player left the session, or the other dropped.
  Left,
  // The other player is in another trade or a battle.
  Busy,
  // The two players are not on the same map.
  Apart,
  Missing,
  Untradeable,
  NoRoom,
};

// The trade is over, and why; `by` is the player it is about (who refused, cancelled, left or
// failed the check). Both bags are as the outcome says: swapped when done, untouched otherwise.
struct TradeClosed {
  std::uint32_t trade = 0;
  TradeOutcome outcome = TradeOutcome::Done;
  PlayerId by = HostPlayerId;

  friend bool operator==(const TradeClosed&, const TradeClosed&) = default;
};

// Friendly duels between two players of the session (#458; apps/docs/architecture/coop-combat.md,
// "Friendly duels"): a player challenges another on its map, the other accepts or declines, and
// the host runs the duel as a battle between their two partners, with nothing at stake. The host
// referees it (duel.hpp).
inline constexpr std::uint16_t DuelAskSeconds = 15;
inline constexpr std::int32_t DuelSeconds = 90;

// A player challenges `with` (to the host).
struct DuelAsk {
  PlayerId with = HostPlayerId;

  friend bool operator==(const DuelAsk&, const DuelAsk&) = default;
};

// The challenger calls its challenge off (to the host).
struct DuelCancel {
  std::uint32_t duel = 0;

  friend bool operator==(const DuelCancel&, const DuelCancel&) = default;
};

// Asked: waiting for the answer. Fighting: the duel's battle runs on the host.
enum class DuelPhase : std::uint8_t { Asked, Fighting };

// The duel as the host holds it, to both players on every change: index 0 is the challenger.
struct DuelState {
  std::uint32_t duel = 0;
  std::array<PlayerId, 2> players{HostPlayerId, GuestPlayerId};
  DuelPhase phase = DuelPhase::Asked;
  std::uint16_t secondsLeft = 0;

  friend bool operator==(const DuelState&, const DuelState&) = default;
};

enum class DuelOutcome : std::uint8_t {
  // `by` won (a knockout, the other's Run, the clock, or the other left).
  Won,
  Draw,
  Refused,
  // The challenge got no answer in DuelAskSeconds.
  Expired,
  Cancelled,
  // `by` left the session or the duel's map.
  Left,
  // The host's game could not start the battle.
  Failed,
  // Why `by` cannot duel now: not on the same map as the other (the host's), in a battle, busy
  // (a menu, a dialog, a scene, a training course), its partner asleep, its partner dying or
  // being reborn.
  Apart,
  Battling,
  Busy,
  Asleep,
  Reborn,
};

// The challenged player's yes or no (to the host); a no its own game gave because the player
// cannot duel now says why (Battling, Busy, Asleep or Reborn), the player's own is Refused.
struct DuelAnswer {
  std::uint32_t duel = 0;
  bool accept = false;
  DuelOutcome reason = DuelOutcome::Refused;

  friend bool operator==(const DuelAnswer&, const DuelAnswer&) = default;
};

// The duel is over, and why; `by` is the player the outcome is about. `players` as in DuelState.
struct DuelClosed {
  std::uint32_t duel = 0;
  DuelOutcome outcome = DuelOutcome::Refused;
  PlayerId by = HostPlayerId;
  std::array<PlayerId, 2> players{HostPlayerId, GuestPlayerId};

  friend bool operator==(const DuelClosed&, const DuelClosed&) = default;
};

enum class LeaveReason : std::uint8_t { Quit, Disconnected, SessionEnded };
struct Leave {
  LeaveReason reason = LeaveReason::Quit;

  friend bool operator==(const Leave&, const Leave&) = default;
};

// The room before its game, as the host keeps it (#352): every seat taken, so that each guest
// shows all of them, not only the host and itself. Reliable, on every change.
enum class SeatState : std::uint8_t {
  // In the room, its link open, its save not picked yet.
  Connected,
  // It picked its save and waits for the host to start.
  Ready,
};

enum class CoopDifficulty : std::uint8_t { Off, Standard, Hard };

// Whether the group goes where the host goes (Together) or each player goes its own way on the
// same world (Free, apps/docs/architecture/coop-free-roam.md).
enum class CoopRoam : std::uint8_t { Together, Free };

struct LobbySeat {
  PlayerId id = HostPlayerId;
  std::string name;
  SeatState state = SeatState::Connected;

  friend bool operator==(const LobbySeat&, const LobbySeat&) = default;
};

struct Lobby {
  // How many players the room seats, host included (2 to MaxPlayers).
  std::uint8_t capacity = 2;
  // The host first, then the guests by id.
  std::vector<LobbySeat> seats;
  // The game is under way (#356): a guest that picks its save joins it at once. `open`: the host
  // takes new players while it plays (a returning one gets in either way).
  bool playing = false;
  bool open = true;
  CoopDifficulty difficulty = CoopDifficulty::Standard;
  CoopRoam roam = CoopRoam::Together;

  friend bool operator==(const Lobby&, const Lobby&) = default;
};

// The sync diagnostics (#359), developer tools only: the host asks every guest to report what it
// holds of the shared world (on) or to stop (off). Reliable.
struct SyncWatch {
  bool on = false;

  friend bool operator==(const SyncWatch&, const SyncWatch&) = default;
};

// One player as a guest holds it: where it draws it now (its own player, where it stands).
struct SyncHeld {
  PlayerId id = HostPlayerId;
  std::string mapId;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::int32_t z = 0;

  friend bool operator==(const SyncHeld&, const SyncHeld&) = default;
};

// A guest's report while the host watches (unreliable, a few per second): what it holds of every
// player, and what it saw of the host's snapshots (the newest world tick, how many it missed and
// how many came late or twice).
struct SyncReport {
  std::uint32_t sequence = 0;
  std::uint32_t snapshotTick = 0;
  std::uint32_t snapshotsLost = 0;
  std::uint32_t snapshotsLate = 0;
  std::vector<SyncHeld> players;

  friend bool operator==(const SyncReport&, const SyncReport&) = default;
};

// The world's clock, the host's (apps/docs/architecture/coop-training.md): its time in frames since
// year 0, whether it runs now and at what speed (the tuning panel's multiplier, in thousandths).
// The host tells every guest about once a second and at once when it stops, starts or jumps; a
// guest's clock follows it. With it the host's weather (#455): its playthrough's weather seed and
// whether the seasons weigh its rolls, so a guest's field rolls the host's weather on every map.
struct WorldClock {
  std::int64_t elapsedFrames = 0;
  bool running = false;
  std::uint32_t speedThousandths = 1000;
  std::uint64_t weatherSeed = 0;
  bool seasonalWeather = false;

  friend bool operator==(const WorldClock&, const WorldClock&) = default;
};

// A course id longer than this is damaged.
inline constexpr std::size_t MaxCourseText = 32;

// Who trains (#365): a player's course while it runs, empty once it ends. A guest tells the host
// about its own; the host tells every guest about everyone's, its own included.
struct TrainingStatus {
  PlayerId player = HostPlayerId;
  std::string course;

  friend bool operator==(const TrainingStatus&, const TrainingStatus&) = default;
};

// A map id longer than this is damaged.
inline constexpr std::size_t MaxEventMapText = 64;

// The NPC whose event a player's game plays (empty map once it ends), so the event starts once.
struct EventStatus {
  PlayerId player = HostPlayerId;
  std::string mapId;
  std::uint16_t npc = 0;

  friend bool operator==(const EventStatus&, const EventStatus&) = default;
};

// Robust training sessions (#460, protocol 17; coop-training.md "Robust sessions"). A player's game
// asks the host for a course, the host grants a spot of the machine or refuses, the game reports
// its phases and the host tells everyone the table. Every word names its session, so a repeated,
// late or out-of-order one changes nothing.
enum class TrainingPhase : std::uint8_t {
  Idle,
  Requested,
  Granted,
  Running,
  Awarding,
  Releasing,
  Aborted,
};
enum class TrainingRefusal : std::uint8_t { None, Exhausted, NoSpot, Busy };
enum class TrainingEnd : std::uint8_t {
  Released,
  Cancelled,
  Watchdog,
  LinkLost,
  MapChanged,
  Interrupted,
  Replaced,
};

struct TrainingAsk {
  PlayerId player = HostPlayerId;
  std::uint32_t session = 0;
  std::string course;
  std::int32_t leadMinutes = 0;

  friend bool operator==(const TrainingAsk&, const TrainingAsk&) = default;
};

struct TrainingAnswer {
  PlayerId player = HostPlayerId;
  std::uint32_t session = 0;
  TrainingRefusal refusal = TrainingRefusal::None;
  std::uint8_t spot = 0;
  std::int32_t waitMinutes = 0;

  friend bool operator==(const TrainingAnswer&, const TrainingAnswer&) = default;
};

struct TrainingReport {
  PlayerId player = HostPlayerId;
  std::uint32_t session = 0;
  TrainingPhase phase = TrainingPhase::Idle;
  std::int32_t leadMinutes = 0;
  bool asleep = false;

  friend bool operator==(const TrainingReport&, const TrainingReport&) = default;
};

struct TrainingSeat {
  TrainingPhase phase = TrainingPhase::Idle;
  std::uint32_t session = 0;
  std::string course;
  std::uint8_t spot = 0;
  std::int32_t leadMinutes = 0;
  bool asleep = false;
  TrainingEnd ended = TrainingEnd::Released;

  friend bool operator==(const TrainingSeat&, const TrainingSeat&) = default;
};

struct TrainingTable {
  std::uint32_t revision = 0;
  std::array<TrainingSeat, MaxPlayers> seats{};

  friend bool operator==(const TrainingTable&, const TrainingTable&) = default;
};

using Message = std::variant<
    Hello, Welcome, Ready, JoinState, Commands, Snapshot, ViewState, Leave, ProfileChunk, BattleAsk,
    BattleBegin, BattleRefused, BattleFrame, BattleAction, BattleEnd, PlayerState, PlayerCorrection,
    Roster, WorldAsk, WorldChange, WorldSync, GroundItems, ItemClaim, ClaimAnswer, BattleOffer,
    Lobby, SyncWatch, SyncReport, TradeAsk, TradeAnswer, TradeOffer, TradeConfirm, TradeCancel,
    TradeState, TradePrepare, TradeCommit, TradeRevert, TradeReply, TradeClosed, WorldClock,
    TrainingStatus, PartnerForm, EventStatus, PoopPiles, PileAsk, PileAnswer, TrainingAsk,
    TrainingAnswer, TrainingReport, TrainingTable, DuelAsk, DuelAnswer, DuelCancel, DuelState,
    DuelClosed, MapPlayers, MapEdits, LeadNpcs, NpcsGone, GroundTaken, LeadBattle, TravelAsk>;

inline constexpr std::uint8_t HelloKind = 0x60;
inline constexpr std::uint8_t WelcomeKind = 0x61;
inline constexpr std::uint8_t JoinStateKind = 0x62;
inline constexpr std::uint8_t CommandsKind = 0x63;
inline constexpr std::uint8_t BattleAskKind = 0x64;
inline constexpr std::uint8_t BattleBeginKind = 0x65;
inline constexpr std::uint8_t SnapshotKind = 0x66;
inline constexpr std::uint8_t BattleRefusedKind = 0x67;
inline constexpr std::uint8_t BattleFrameKind = 0x68;
inline constexpr std::uint8_t BattleActionMessageKind = 0x69;
inline constexpr std::uint8_t LeaveKind = 0x6A;
inline constexpr std::uint8_t BattleEndKind = 0x6B;
inline constexpr std::uint8_t ViewStateKind = 0x6C;
inline constexpr std::uint8_t ProfileChunkKind = 0x6D;
inline constexpr std::uint8_t ReadyKind = 0x6E;
// The co-op range goes on past 0x6F (versus uses 0x10-0x14 and lockstep 0x40/0x41).
inline constexpr std::uint8_t PlayerStateKind = 0x70;
inline constexpr std::uint8_t PlayerCorrectionKind = 0x71;
inline constexpr std::uint8_t RosterKind = 0x72;
inline constexpr std::uint8_t PartnerFormKind = 0x73;
inline constexpr std::uint8_t MapPlayersKind = 0x74;
inline constexpr std::uint8_t MapEditsKind = 0x76;
// Free roam's map leads (#450).
inline constexpr std::uint8_t LeadNpcsKind = 0xD0;
inline constexpr std::uint8_t NpcsGoneKind = 0xD1;
inline constexpr std::uint8_t GroundTakenKind = 0xD2;
inline constexpr std::uint8_t LeadBattleKind = 0xD3;
inline constexpr std::uint8_t TravelAskKind = 0xD4;
// Co-op combat owns 0x80-0x8F.
inline constexpr std::uint8_t BattleOfferKind = 0x80;
// Friendly duels (#458).
inline constexpr std::uint8_t DuelAskKind = 0x81;
inline constexpr std::uint8_t DuelAnswerKind = 0x82;
inline constexpr std::uint8_t DuelCancelKind = 0x83;
inline constexpr std::uint8_t DuelStateKind = 0x84;
inline constexpr std::uint8_t DuelClosedKind = 0x85;
// The shared world's interactions (#357) take 0x90-0x9F.
inline constexpr std::uint8_t WorldAskKind = 0x90;
inline constexpr std::uint8_t WorldChangeKind = 0x91;
inline constexpr std::uint8_t WorldSyncKind = 0x92;
inline constexpr std::uint8_t GroundItemsKind = 0x93;
inline constexpr std::uint8_t ItemClaimKind = 0x94;
inline constexpr std::uint8_t ClaimAnswerKind = 0x95;
inline constexpr std::uint8_t PoopPilesKind = 0x96;
inline constexpr std::uint8_t PileAskKind = 0x97;
inline constexpr std::uint8_t PileAnswerKind = 0x98;
// Players and diagnostics (#352, #359): 0xA0-0xAF.
inline constexpr std::uint8_t LobbyKind = 0xA0;
inline constexpr std::uint8_t SyncWatchKind = 0xA1;
inline constexpr std::uint8_t SyncReportKind = 0xA2;
// Item trades (#360): 0xB0-0xBF.
inline constexpr std::uint8_t TradeAskKind = 0xB0;
inline constexpr std::uint8_t TradeAnswerKind = 0xB1;
inline constexpr std::uint8_t TradeOfferKind = 0xB2;
inline constexpr std::uint8_t TradeConfirmKind = 0xB3;
inline constexpr std::uint8_t TradeCancelKind = 0xB4;
inline constexpr std::uint8_t TradeStateKind = 0xB5;
inline constexpr std::uint8_t TradePrepareKind = 0xB6;
inline constexpr std::uint8_t TradeCommitKind = 0xB7;
inline constexpr std::uint8_t TradeRevertKind = 0xB8;
inline constexpr std::uint8_t TradeReplyKind = 0xB9;
inline constexpr std::uint8_t TradeClosedKind = 0xBA;
// Training in a shared world (#365): 0xC0-0xCF.
inline constexpr std::uint8_t WorldClockKind = 0xC0;
inline constexpr std::uint8_t TrainingStatusKind = 0xC1;
inline constexpr std::uint8_t EventStatusKind = 0xC2;
// Robust training sessions (#460): 0xC8-0xCB.
inline constexpr std::uint8_t TrainingAskKind = 0xC8;
inline constexpr std::uint8_t TrainingAnswerKind = 0xC9;
inline constexpr std::uint8_t TrainingReportKind = 0xCA;
inline constexpr std::uint8_t TrainingTableKind = 0xCB;

[[nodiscard]] net::Bytes encode(const Message& message);
// Returns empty for a message owned by another protocol. Messages in this range are validated and
// rejected on truncation, trailing bytes, invalid enums, counts, or coordinate bounds.
[[nodiscard]] core::Result<std::optional<Message>> decode(std::span<const std::uint8_t> bytes);

} // namespace dwe::game::coop
