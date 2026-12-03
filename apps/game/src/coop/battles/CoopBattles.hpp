#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/status_visuals.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/map_lead.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/screens/command_menu.hpp>
#include <dwe/screens/partner_bars.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/ui/ui.hpp>

#include <glm/vec2.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleCues.hpp"
#include "coop/battle_view/CoopBattleEffects.hpp"
#include "coop/battle_view/CoopBattleView.hpp"
#include "coop/bridge/CoopBattleLink.hpp"
#include "coop/hud/CoopHud.hpp"
#include "field_scene.hpp"

namespace dwe::app {

class CoopGameplayBridge;
class PlaySession;

// The guest's battle document (packages/content/packs/game/ui/coop_battle): the host's battle as
// this player sees it, with the orders of the starter and the help of the other player.
inline constexpr std::string_view CoopBattleDocument = "coop_battle";
// Its commands: an order for the partner (a game::battle::Command's number), a cheer, an item of
// the bag thrown (its id) and the end box closed.
inline constexpr std::string_view CoopBattleOrderCommand = "coop_battle_order";
inline constexpr std::string_view CoopBattleCheerCommand = "coop_battle_cheer";
inline constexpr std::string_view CoopBattleItemCommand = "coop_battle_item";
// The partner this player's next items fly to (a fighter's number; the same again picks none,
// so they fly to this player's own partner, or the fighting one).
inline constexpr std::string_view CoopBattleTargetCommand = "coop_battle_target";
inline constexpr std::string_view CoopBattleCloseCommand = "coop_battle_close";
inline constexpr std::string_view CoopFellCommand = "coop_fell";
// Its settings (packages/content/packs/ui/contract.yaml lists them all); each publish counts the
// revision up.
inline constexpr std::string_view CoopBattleRevisionSetting = "coop_battle.revision";

// The battle's outcome as the protocol and the story say it.
[[nodiscard]] game::coop::BattleOutcome coopOutcomeOf(game::battle::Outcome outcome);
// What a visitor's battle left its partner, to send back to its game, and that again as the
// result the guest's own game takes (no bits nor drops: those stay in the host's world).
[[nodiscard]] game::coop::BattleSpoils spoilsOf(const game::battle::BattleResult& result);
[[nodiscard]] game::battle::BattleResult resultOf(const game::coop::BattleSpoils& spoils,
                                                  game::coop::BattleOutcome outcome,
                                                  std::string partnerSpecies);

// Where a guest stands when the host's battle begins.
struct BattleWatch {
  bool ownBattle = false;
  bool sameMap = false;
  bool mapChanging = false;
  bool soloBattle = false;
  bool asleep = false;
};
// Whether that guest shows the battle: its own always; another one only on its map, out of its
// own solo battle and awake (#448).
[[nodiscard]] constexpr bool watchesBattle(const BattleWatch& at) {
  return at.ownBattle || (at.sameMap && !at.mapChanging && !at.soloBattle && !at.asleep);
}

// The co-op battles of a played game (apps/docs/architecture/multiplayer.md, §6 decision 3;
// coop-combat.md): the shared world runs one battle at a time on the host's game. The partner of
// the player who started it fights, and every other player's beside it (up to three) when that
// player stands on the map, free (a guest's offer; the host's own in a guest's battle). Each player
// commands their own partner, throws items from their own bag and cheers; a player without a
// partner in it helps. The enemies scale by the partners that fight and the players who help
// (coop-difficulty.md; the host's coop_difficulty).
//
// On the host it answers every guest's asks (BattleReferee), tells the guests of every battle that
// begins, sends each its own frames and its end, and applies each guest's actions. On a guest the
// story's battles go to the host (PlaySession::handBattlesToHost) while the host stands on the same
// map; elsewhere, or when the host cannot run one, they are the guest's own solo battles. The
// guest's field holds while a host battle on its map runs, its fighters drawn where the host's
// frames put them, and the guest's own script gets the outcome when it ends.
class CoopBattles {
public:
  enum class Role : std::uint8_t { None, Host, Guest };
  using LabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;

  // The other side of a link the battles go through: each guest's on the host (or on a map lead,
  // relayed), the host's (or the lead's) on a guest.
  using Peer = CoopBattlePeer;

  explicit CoopBattles(ui::Ui& ui) : ui_{&ui} {}

  // Once per tick after the game's tick. `peers` is empty while there is no link (the battle's
  // bookkeeping still runs on the host, so a battle the guests left ends cleanly). `self` is this
  // game's own player id; `here` lists the players on this game's map by the session's presence
  // query (coopPlayerHere). `labelOf` names a player of the session on the guest's document.
  void tick(PlaySession& play, std::span<const Peer> peers, Role role, game::coop::PlayerId self,
            std::span<const game::coop::PlayerId> here, const LabelOf& labelOf);
  // The host in free roam (#450): the wild enemies the guests fight on their own on the maps it is
  // not on; null when the group roams together.
  void setEngagements(game::coop::NpcEngagements* engagements) { engagements_ = engagements; }
  // A guest in free roam on a map the host is not on, shared with another guest: its battles are
  // asked of the host, which answers NotHere (its own) or Busy (another fights that enemy).
  void setRoamShared(bool shared) { roamShared_ = shared; }
  // The enemies of a battle this game ran on its map, once: a guest's asked battle the host let
  // run here, or one it ran as its map's lead.
  [[nodiscard]] std::optional<std::vector<std::int16_t>> takeEnemiesRunHere() {
    return std::exchange(ranHere_, std::nullopt);
  }
  // The session's co-op difficulty, for a guest that runs its map's battles (#450); the host's own
  // setting when none.
  void setSessionLevel(std::optional<game::battle::CoopLevel> level) { sessionLevel_ = level; }
  // In the host's role: a battle runs or an ask waits. In the guest's: its ask waits, or it shows
  // the battle on its map.
  [[nodiscard]] bool runsBattle() const {
    return referee_.running().has_value() || !referee_.waiting().empty();
  }
  [[nodiscard]] bool followsBattle() const {
    return mirror_.pendingAsk().has_value() || (mirror_.running().has_value() && watching_);
  }
  // The guest's battle document's commands; false for any other.
  bool handle(const ui::UiCommand& command);
  // The guest's buttons outside the document: `extra` calls the finisher for the starter and
  // cheers for the helper, as the battle's square button does.
  void press(const input::InputState& input);
  // The host: guest `guest`'s link went. Its partner fights on alone and nothing is sent back.
  void guestLeft(game::coop::PlayerId guest);
  // The guest: the host went. The battle shown and the ask waiting go.
  void hostLeft(PlaySession* play);
  // No game is played any more: everything goes.
  void reset();
  [[nodiscard]] std::vector<game::coop::PlayerId> fighting() const { return mirror_.fighting(); }
  // Friendly duels (coop_duels.hpp; coop-combat.md, "Friendly duels"). The host: starts duel
  // `duel`'s battle with both partners where they stand (false when it cannot), gives it up for a
  // player that left, and tells once how it ended (no winner: a draw; failed: it never ran).
  bool startDuel(PlaySession& play, const game::coop::DuelState& duel);
  void concedeDuel(PlaySession& play, game::coop::PlayerId player);
  struct DuelEnded {
    std::uint32_t duel = 0;
    std::optional<game::coop::PlayerId> winner;
    bool failed = false;
  };
  [[nodiscard]] std::optional<DuelEnded> takeDuelEnded() {
    return std::exchange(duelEnded_, std::nullopt);
  }
  // A guest: the players of the host's duel whose partners this player does not draw (it plays
  // on beside the duel), none while it fights it or none runs.
  [[nodiscard]] std::vector<game::coop::PlayerId> hiddenPartners() const;
  // The notice for this player since the last call: its battle waits for a partner's rebirth.
  [[nodiscard]] std::optional<std::string_view> takeNotice() {
    return std::exchange(notice_, std::nullopt);
  }

private:
  void hostTick(PlaySession& play);
  void answer(PlaySession& play, game::coop::PlayerId from, const game::coop::BattleAsk& ask);
  void apply(PlaySession& play, game::coop::PlayerId from, const game::coop::BattleAction& action);
  void endBattle(PlaySession& play);
  void endDuel(PlaySession& play, game::coop::PlayerId starter, game::coop::PlayerId rival);
  [[nodiscard]] static bool duelAllows(const BattleScreen& screen, game::coop::PlayerId from,
                                       game::coop::BattleActionKind kind);
  void offerAllies(PlaySession& play);
  [[nodiscard]] bool partnersDying(const PlaySession& play) const;
  [[nodiscard]] std::vector<BattleScreen::CoopAlly> freeAllies(const PlaySession& play,
                                                               game::coop::PlayerId starter) const;
  [[nodiscard]] game::battle::CoopScaling
  scalingOf(const PlaySession& play, game::coop::PlayerId starter,
            std::span<const BattleScreen::CoopAlly> allies) const;
  [[nodiscard]] game::coop::BattleBegin beginOf(PlaySession& play, game::coop::PlayerId starter,
                                                std::uint32_t ask);
  [[nodiscard]] game::coop::BattleFrame frameOf(const PlaySession& play, game::coop::PlayerId to);
  void guestTick(PlaySession& play, CoopBattleLink& bridge);
  void sendOffer(PlaySession& play, CoopBattleLink& bridge);
  void followPurse(PlaySession& play);
  void startShowing(PlaySession& play, const game::coop::BattleBegin& begin);
  void applySpoils(PlaySession& play, const game::coop::BattleEnd& end);
  void showFrame(PlaySession& play);
  void stopShowing(PlaySession& play, const game::coop::BattleEnd& end);
  // The enemies the host's battle took off its map, while this player stands on that map.
  void takeOffBeaten(PlaySession& play, const game::coop::BattleEnd& end);
  void lookAtBattle(PlaySession& play, const game::coop::BattleFrame& frame, std::uint32_t frames);
  void followThrows(PlaySession& play, const game::coop::BattleFrame& frame, std::uint32_t frames);
  void showStatuses(const game::coop::BattleFrame& frame);
  void stepThrowClips(PlaySession& play);
  void stopThrows(PlaySession& play);
  void lookBack(PlaySession& play);
  void pickTarget(const ui::UiValue& value);
  void publish(const PlaySession& play);
  [[nodiscard]] screens::BattleView hudViewOf(const PlaySession& play) const;
  void publishHud(const PlaySession& play);
  void publishHudBars(const PlaySession& play);
  void stepHud();
  void hideHud();
  bool handleHud(const ui::UiCommand& command);
  void openHudBag();
  void hideDocument();
  void walkAway(PlaySession& play);
  void send(CoopBattleLink* bridge, game::coop::Message message);
  void sendTo(game::coop::PlayerId to, game::coop::Message message);
  void sendAll(const game::coop::Message& message);

  ui::Ui* ui_;
  PlaySession* play_ = nullptr;
  LabelOf labelOf_;
  // This tick's peers (tick's `peers`).
  std::vector<Peer> peers_;
  game::coop::BattleReferee referee_;
  std::uint32_t frames_ = 0;
  std::uint64_t ticks_ = 0;
  // The players on this game's map this tick (tick's `here`).
  std::vector<game::coop::PlayerId> here_;
  game::coop::NpcEngagements* engagements_ = nullptr;
  bool roamShared_ = false;
  std::vector<std::int16_t> askedEnemies_;
  std::optional<std::vector<std::int16_t>> ranHere_;
  // The enemies of the battle this game runs for the others.
  std::vector<std::int16_t> runningEnemies_;
  std::optional<game::battle::CoopLevel> sessionLevel_;
  game::coop::BattleMirror mirror_;
  // The player whose game runs the battles a guest follows: the host, or its map's lead.
  game::coop::PlayerId runner_ = game::coop::HostPlayerId;
  // The guest's ask waiting for its answer, and whether the battle shown is the one it asked for.
  std::optional<std::uint32_t> asked_;
  std::optional<std::string_view> notice_;
  bool ownBattle_ = false;
  // Whether this player's partner fights in the host's battle beside the host's.
  bool allyBattle_ = false;
  // Whether this player watches the host's battle (it runs on this player's map), and whether
  // that one is a fixed fight (its enemies stay where it left them).
  bool watching_ = false;
  bool shownFixedFight_ = false;
  bool shownFolder_ = false;
  // The map of the host's battle, watched or not, and its enemies' NPC slots there.
  std::string battleMap_;
  std::vector<std::size_t> battleNpcs_;
  std::optional<std::uint32_t> shownFrame_;
  // The fighters as the last frame with them showed them (the end's frames have none).
  std::vector<game::coop::BattleFighterState> fighters_;
  CoopThrowPick target_;
  CoopBattleSounds sounds_;
  CoopThrowFollower throws_;
  CoopThrowPurse purse_;
  std::vector<game::coop::PlayerId> throwing_;
  // The host's: what its battle's frames started; the guest's: the effects it plays of them.
  CoopCueRecorder cues_;
  CoopBattleEffects effects_;
  std::optional<game::battle::StatusVisuals> glows_;
  std::vector<FieldScene::StatusBody> glowBodies_;
  CoopStatusFollower statuses_;
  std::vector<std::string> shownSpecies_;
  // The guest's actions from its document, sent on the next tick.
  std::vector<game::coop::BattleAction> actions_;
  bool documentShown_ = false;
  struct FoeHp {
    std::int32_t hp = 0;
    std::optional<std::uint64_t> hitAt;
  };
  bool hudShown_ = false;
  bool hudBag_ = false;
  screens::CommandMenuMotion hudMenu_;
  screens::PartnerBarsMotion hudBars_;
  std::optional<game::battle::Fighter> hudPartner_;
  std::vector<FoeHp> hudFoes_;
  // The background pixel this guest's camera shows while it follows the host's fight.
  std::optional<glm::vec2> fightCamera_;
  // The host's running duel and how its last one ended; a guest shows a duel's battle.
  std::optional<std::uint32_t> duel_;
  std::optional<DuelEnded> duelEnded_;
  bool duelShown_ = false;
};

} // namespace dwe::app
