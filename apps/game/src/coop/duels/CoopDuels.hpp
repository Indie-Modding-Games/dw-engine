#pragma once

#include <dwe/game/coop/duel.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/ui/ui.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "coop/hud/CoopHud.hpp"
#include "coop/trades/CoopTrades.hpp"

namespace dwe::app {

class HostBattles;
class PlaySession;

// The duel document (packages/content/packs/game/ui/coop_duel): the small menu opened by the action
// key next to another player («Retar a duelo»), a challenge waiting for its answer, the challenge
// to answer with its countdown, and the host's banner while two guests duel.
inline constexpr std::string_view CoopDuelDocument = "coop_duel";
// Its commands: the menu's challenge, the answer to a challenge (true accepts), and calling the
// menu or this player's challenge off.
inline constexpr std::string_view CoopDuelChallengeCommand = "coop_duel_challenge";
inline constexpr std::string_view CoopDuelAnswerCommand = "coop_duel_answer";
inline constexpr std::string_view CoopDuelCancelCommand = "coop_duel_cancel";
inline constexpr std::string_view CoopDuelRevisionSetting = "coop_duel.revision";

// The friendly duels of a played co-op game (#458; apps/docs/architecture/coop-combat.md, "Friendly
// duels"). On the host it runs the broker (game::coop::DuelBroker) for the whole session, starts
// each accepted duel's battle through HostBattles and tells the broker how it ended; on a guest
// only the guest's side. A player's own game judges whether that player can duel now: the
// challenger before asking, the challenged one before answering (it declines with the reason).
class CoopDuels {
public:
  enum class Role : std::uint8_t { None, Host, Guest };
  using LabelOf = std::function<CoopPeerLabel(game::coop::PlayerId)>;
  struct Notice {
    std::string key;
    game::coop::PlayerId player = game::coop::HostPlayerId;
  };

  CoopDuels(ui::Ui& ui, HostBattles& battles) : ui_{&ui}, battles_{&battles} {}

  // Once per tick after the battles' tick. `links` as for the trades. On the host `world` lists
  // every player of the session (where it stands, what keeps it from a duel).
  void tick(PlaySession& play, std::span<const CoopTradeLink> links, Role role,
            game::coop::PlayerId self, std::span<const game::coop::DuelPlace> world,
            const LabelOf& labelOf);
  // The document's commands; false for any other.
  bool handle(const ui::UiCommand& command);
  // The action key in the field: next to another player the next tick opens the menu.
  void press(const input::InputState& input, const PlaySession& play);
  // The host: a player left the session (its duel closes; a fighting one is its loss).
  void playerLeft(PlaySession* play, game::coop::PlayerId player);
  // The guest: the host went.
  void hostLeft();
  void reset();
  [[nodiscard]] std::optional<Notice> takeNotice() { return std::exchange(notice_, std::nullopt); }
  [[nodiscard]] const std::optional<game::coop::DuelParty>& party() const { return party_; }

  // What keeps this player's own game from a duel now.
  [[nodiscard]] static game::coop::DuelBlock localBlock(const PlaySession& play);

private:
  void hostTick(PlaySession& play);
  void toBroker(game::coop::PlayerId from, const game::coop::Message& message);
  void deliver(std::vector<game::coop::DuelMail> mails);
  void fromParty(std::optional<game::coop::Message> message);
  void flush(std::span<const CoopTradeLink> links);
  void noticeOf(const game::coop::DuelClosed& closed, bool watching);
  void openMenu(const PlaySession& play);
  void publish(const PlaySession& play, const LabelOf& labelOf);
  void showDocument(bool captures);
  void hideDocument();
  [[nodiscard]] std::optional<game::coop::PlayerId> nearest(const PlaySession& play) const;

  ui::Ui* ui_;
  HostBattles* battles_;
  PlaySession* play_ = nullptr;
  Role role_ = Role::None;
  game::coop::DuelBroker broker_;
  std::vector<game::coop::DuelPlace> world_;
  std::string arena_;
  std::uint64_t ticks_ = 0;
  std::optional<game::coop::DuelParty> party_;
  std::vector<game::coop::Message> ownOut_;
  std::vector<game::coop::DuelMail> outbox_;
  std::optional<Notice> notice_;
  // The other player of the menu, of the last challenge on screen, and when this player's
  // challenge to answer reached it.
  std::optional<game::coop::PlayerId> menuWith_;
  std::optional<game::coop::PlayerId> lastOther_;
  std::optional<std::pair<std::uint32_t, std::uint64_t>> invitedAt_;
  // The duel between two guests the host's game runs and only watches, and its players.
  std::optional<std::uint32_t> spectated_;
  std::array<game::coop::PlayerId, 2> spectatedPlayers_{};
  std::optional<bool> documentCaptures_;
  // Whether this player's duel fought on the last tick: one that went then is its win.
  bool wasFighting_ = false;
  bool pressed_ = false;
};

} // namespace dwe::app
