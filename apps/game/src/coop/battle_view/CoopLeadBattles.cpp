#include "coop/battle_view/CoopLeadBattles.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/coop/battle.hpp>

#include <algorithm>
#include <type_traits>
#include <variant>

namespace dwe::app {

namespace coop = game::coop;

namespace {

template <typename T, typename Variant>
struct IsAlternative;
template <typename T, typename... Types>
struct IsAlternative<T, std::variant<Types...>>
    : std::bool_constant<(std::is_same_v<T, Types> || ...)> {};

std::optional<coop::LeadBattleMessage> battleOf(coop::Message message) {
  return std::visit(
      [](auto&& body) -> std::optional<coop::LeadBattleMessage> {
        using T = std::decay_t<decltype(body)>;
        if constexpr (IsAlternative<T, coop::LeadBattleMessage>::value) {
          return coop::LeadBattleMessage{std::forward<decltype(body)>(body)};
        } else {
          return std::nullopt;
        }
      },
      std::move(message));
}

coop::Message messageOf(coop::LeadBattleMessage battle) {
  return std::visit([](auto&& body) { return coop::Message{std::forward<decltype(body)>(body)}; },
                    std::move(battle));
}

// A frame's newest cues and sparks that fit the envelope (fitCoopCues for a bare frame).
void fitFrame(coop::LeadBattle& wrapped) {
  auto& frame = std::get<coop::BattleFrame>(wrapped.message);
  while ((!frame.sparks.empty() || !frame.cues.empty()) &&
         coop::encode(coop::Message{wrapped}).size() + 1 > net::MaxDatagram) {
    if (!frame.sparks.empty()) {
      frame.sparks.erase(frame.sparks.begin());
    } else {
      frame.cues.erase(frame.cues.begin());
    }
  }
}

} // namespace

class CoopLeadBattles::Link final : public CoopBattleLink {
public:
  Link(CoopLeadBattles& owner, coop::PlayerId peer) : owner_{&owner}, peer_{peer} {}

  [[nodiscard]] std::optional<coop::Message> receiveBattle() override {
    if (queue_.empty()) {
      return std::nullopt;
    }
    coop::Message message = std::move(queue_.front());
    queue_.pop_front();
    return message;
  }

  [[nodiscard]] core::Result<void> sendBattle(coop::Message message) override {
    auto battle = battleOf(std::move(message));
    if (!battle) {
      return core::fail("a map lead's battle carries only battle messages");
    }
    if (!owner_->send_) {
      return core::fail("no link to the host");
    }
    coop::LeadBattle wrapped{.peer = peer_, .message = std::move(*battle)};
    if (std::holds_alternative<coop::BattleFrame>(wrapped.message)) {
      fitFrame(wrapped);
    }
    return owner_->send_(coop::Message{std::move(wrapped)});
  }

  void push(coop::LeadBattleMessage battle) { queue_.push_back(messageOf(std::move(battle))); }
  void clear() { queue_.clear(); }

private:
  CoopLeadBattles* owner_;
  coop::PlayerId peer_;
  std::deque<coop::Message> queue_;
};

CoopLeadBattles::CoopLeadBattles() = default;
CoopLeadBattles::~CoopLeadBattles() = default;

CoopLeadBattles::Link& CoopLeadBattles::linkTo(coop::PlayerId peer) {
  std::unique_ptr<Link>& link = links_[peer];
  if (!link) {
    link = std::make_unique<Link>(*this, peer);
  }
  return *link;
}

CoopLeadBattles::Part CoopLeadBattles::update(const Moment& moment,
                                              std::vector<coop::LeadBattle> received,
                                              net::Millis now, const Send& send) {
  send_ = send;
  for (const coop::PlayerId id : guests_) {
    if (!std::ranges::contains(moment.guests, id)) {
      if (part_ == Part::Lead) {
        gone_.push_back(id);
      }
      links_.erase(id);
    }
  }
  guests_ = moment.guests;

  const bool apart = moment.roamsFree && !moment.map.empty() && !moment.hostHere && moment.shared;
  Part wanted = Part::None;
  coop::PlayerId runner = runner_.id;
  if (apart && moment.lead == moment.self) {
    wanted = Part::Lead;
  } else if (apart && moment.lead && std::ranges::contains(guests_, *moment.lead)) {
    wanted = Part::Follower;
    runner = *moment.lead;
  }
  if (part_ == Part::Follower &&
      std::ranges::contains(received, runner_.id, &coop::LeadBattle::peer)) {
    runner_.heard = now;
  }
  if (moment.busy) {
    const net::Millis quiet = runner_.heard ? now - *runner_.heard : net::Millis{0};
    const bool lost = part_ == Part::Follower && moment.waiting &&
                      (!std::ranges::contains(guests_, runner_.id) ||
                       (moment.lead != runner_.id && quiet > LeadQuiet) || quiet > RunnerQuiet);
    if (lost) {
      core::logInfo("coop: player {} stopped answering for its battle: it is dropped", runner_.id);
      runner_.lost = true;
      runner_.heard = now;
    } else {
      wanted = part_;
      runner = runner_.id;
    }
  }
  if (wanted != part_ || (wanted == Part::Follower && runner != runner_.id)) {
    if (wanted == Part::Lead) {
      core::logInfo("coop: this game runs the battles of {} as its lead", moment.map);
    } else if (wanted == Part::Follower) {
      core::logInfo("coop: player {} runs the battles of {}", runner, moment.map);
    }
    part_ = wanted;
    runner_.id = runner;
    runner_.heard = now;
    for (auto& [id, link] : links_) {
      link->clear();
    }
  }

  for (coop::LeadBattle& message : received) {
    if (part_ == Part::Lead && std::ranges::contains(guests_, message.peer)) {
      linkTo(message.peer).push(std::move(message.message));
    } else if (part_ == Part::Follower && message.peer == runner_.id) {
      runner_.heard = now;
      coop::swapBattlePlayers(message.message, coop::HostPlayerId, runner_.id);
      linkTo(runner_.id).push(std::move(message.message));
    } else if (const auto* ask = std::get_if<coop::BattleAsk>(&message.message); ask && send_) {
      core::logInfo("coop: player {}'s battle {} is refused: this game runs no battles there",
                    message.peer, ask->ask);
      static_cast<void>(send_(coop::Message{coop::LeadBattle{
          .peer = message.peer,
          .message =
              coop::BattleRefused{.ask = ask->ask, .reason = coop::BattleRefusal::NotHere}}}));
    }
  }
  return part_;
}

std::vector<CoopBattlePeer> CoopLeadBattles::peers() {
  std::vector<CoopBattlePeer> peers;
  if (part_ == Part::Lead) {
    for (const coop::PlayerId id : guests_) {
      peers.push_back({.id = id, .bridge = &linkTo(id)});
    }
  } else if (part_ == Part::Follower) {
    peers.push_back({.id = runner_.id, .bridge = &linkTo(runner_.id)});
  }
  return peers;
}

void CoopLeadBattles::reset() {
  part_ = Part::None;
  runner_.heard.reset();
  runner_.lost = false;
  guests_.clear();
  gone_.clear();
  links_.clear();
}

} // namespace dwe::app
