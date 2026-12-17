#include <CoopDuel.hpp>
#include <CoopProtocol.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

using namespace dwe::game::coop;

namespace {

constexpr PlayerId Host = HostPlayerId;
constexpr PlayerId Ann = GuestPlayerId;
constexpr PlayerId Bo = 2;
constexpr PlayerId Cy = 3;

template <typename T>
void duelRoundTrip(const T& value) {
  const auto decoded = decode(encode(Message{value}));
  REQUIRE(decoded);
  REQUIRE(decoded->has_value());
  CHECK(std::get<T>(**decoded) == value);
}

struct DuelSession {
  std::vector<DuelPlace> places{{.player = Host, .map = "forest"},
                                {.player = Ann, .map = "forest"},
                                {.player = Bo, .map = "forest"},
                                {.player = Cy, .map = "forest"}};
  std::string arena = "forest";
  DuelBroker broker;
  std::array<DuelParty, 4> parties{DuelParty{Host}, DuelParty{Ann}, DuelParty{Bo}, DuelParty{Cy}};
  std::uint64_t now = 0;

  DuelPlace& place(PlayerId player) {
    return *std::ranges::find(places, player, &DuelPlace::player);
  }
  void deliver(const std::vector<DuelMail>& mail) {
    for (const DuelMail& each : mail) {
      parties.at(each.to).receive(each.message);
    }
  }
  void send(PlayerId from, const std::optional<Message>& message) {
    REQUIRE(message);
    deliver(broker.receive(from, *message, places, arena, now));
  }
  void tick(std::uint64_t ticks = 1) {
    now += ticks;
    deliver(broker.tick(places, arena, now));
  }
  // `from` challenges `with`, who says yes.
  DuelState fight(PlayerId from, PlayerId with) {
    send(from, parties.at(from).ask(with));
    send(with, parties.at(with).answer(true));
    const auto start = broker.takeStart();
    REQUIRE(start);
    return *start;
  }
};

DuelClosed closedOf(DuelParty& party) {
  const auto closed = party.takeClosed();
  REQUIRE(closed);
  return *closed;
}

} // namespace

TEST_CASE("duel messages round trip and a duel's battle begin carries the rival") {
  duelRoundTrip(DuelAsk{.with = Bo});
  duelRoundTrip(DuelAnswer{.duel = 3, .accept = true});
  duelRoundTrip(DuelAnswer{.duel = 4, .accept = false});
  duelRoundTrip(DuelAnswer{.duel = 4, .accept = false, .reason = DuelOutcome::Asleep});
  duelRoundTrip(DuelCancel{.duel = 5});
  duelRoundTrip(DuelState{
      .duel = 6, .players = {Ann, Bo}, .phase = DuelPhase::Asked, .secondsLeft = DuelAskSeconds});
  duelRoundTrip(DuelState{.duel = 6, .players = {Bo, Host}, .phase = DuelPhase::Fighting});
  duelRoundTrip(DuelClosed{.duel = 7, .outcome = DuelOutcome::Won, .by = Cy, .players = {Cy, Ann}});
  duelRoundTrip(
      DuelClosed{.duel = 8, .outcome = DuelOutcome::Reborn, .by = Ann, .players = {Host, Ann}});
  duelRoundTrip(BattleBegin{.battle = 11,
                            .starter = Ann,
                            .ask = 2,
                            .mapId = "forest",
                            .enemyNpcs = {allyFigureSlot(Bo)},
                            .species = {"agumon", "gabumon"},
                            .fixedFight = true,
                            .allies = {},
                            .duelRival = Bo});
  duelRoundTrip(BattleBegin{.battle = 12,
                            .starter = Host,
                            .ask = 0,
                            .mapId = "forest",
                            .enemyNpcs = {allyFigureSlot(Cy)},
                            .species = {"agumon", "gabumon"},
                            .fixedFight = true,
                            .allies = {},
                            .duelRival = Cy});
}

TEST_CASE("duel messages reject what a duel cannot be") {
  const auto rejects = [](const Message& message) { CHECK_FALSE(decode(encode(message))); };
  rejects(DuelAsk{.with = 9});
  rejects(DuelAnswer{.duel = 0, .accept = true});
  rejects(DuelAnswer{.duel = 1, .accept = false, .reason = DuelOutcome::Won});
  rejects(DuelCancel{.duel = 0});
  rejects(DuelState{.duel = 1, .players = {Ann, Ann}});
  rejects(DuelState{.duel = 1, .players = {Ann, Bo}, .secondsLeft = DuelAskSeconds + 1});
  rejects(DuelClosed{.duel = 0, .players = {Ann, Bo}});
  // A duel's rival is a player other than the starter and its figure is that player's partner.
  BattleBegin begin{.battle = 1,
                    .starter = Ann,
                    .ask = 1,
                    .mapId = "m",
                    .enemyNpcs = {allyFigureSlot(Bo)},
                    .species = {"a", "b"},
                    .fixedFight = true,
                    .allies = {},
                    .duelRival = Ann};
  rejects(begin);
  begin.duelRival = Bo;
  begin.enemyNpcs = {allyFigureSlot(Cy)};
  rejects(begin);
  begin.enemyNpcs = {allyFigureSlot(Bo)};
  begin.duelRival.reset();
  rejects(begin);
}

TEST_CASE("a challenge reaches both players, and its yes starts the duel once") {
  DuelSession session;
  session.send(Ann, session.parties[Ann].ask(Bo));
  CHECK(session.parties[Ann].asking());
  REQUIRE(session.parties[Bo].invited());
  CHECK(session.parties[Bo].other() == Ann);
  CHECK(session.parties[Bo].state()->secondsLeft == DuelAskSeconds);
  CHECK_FALSE(session.parties[Host].state());
  CHECK_FALSE(session.broker.takeStart());

  session.send(Bo, session.parties[Bo].answer(true));
  CHECK_FALSE(session.parties[Bo].answer(true));
  CHECK(session.parties[Ann].fighting());
  CHECK(session.parties[Bo].fighting());
  const auto start = session.broker.takeStart();
  REQUIRE(start);
  CHECK(start->players == std::array<PlayerId, 2>{Ann, Bo});
  CHECK_FALSE(session.broker.takeStart());
  CHECK(session.broker.fighting() == start);
}

TEST_CASE("a no, the challenger's cancel and fifteen seconds of silence each close a challenge") {
  DuelSession refused;
  refused.send(Ann, refused.parties[Ann].ask(Host));
  refused.send(Host, refused.parties[Host].answer(false));
  CHECK(closedOf(refused.parties[Ann]).outcome == DuelOutcome::Refused);
  CHECK(closedOf(refused.parties[Host]).by == Host);
  CHECK(refused.broker.open() == 0);

  DuelSession cancelled;
  cancelled.send(Bo, cancelled.parties[Bo].ask(Cy));
  CHECK_FALSE(cancelled.parties[Cy].cancel());
  cancelled.send(Bo, cancelled.parties[Bo].cancel());
  CHECK(closedOf(cancelled.parties[Cy]).outcome == DuelOutcome::Cancelled);
  CHECK_FALSE(cancelled.parties[Cy].invited());

  DuelSession silent;
  silent.send(Ann, silent.parties[Ann].ask(Bo));
  silent.tick(DuelAskTicks - 1);
  CHECK(silent.parties[Bo].invited());
  silent.tick();
  const DuelClosed expired = closedOf(silent.parties[Ann]);
  CHECK(expired.outcome == DuelOutcome::Expired);
  CHECK(expired.by == Bo);
  CHECK_FALSE(silent.parties[Bo].invited());
  // An answer after the fact does nothing.
  CHECK_FALSE(silent.parties[Bo].answer(true));
  CHECK_FALSE(silent.broker.takeStart());
}

TEST_CASE("who can duel: both on the host's map, free, with a partner awake and alive") {
  const auto reasonFor = [](auto change) {
    DuelSession session;
    change(session);
    session.send(Ann, session.parties[Ann].ask(Bo));
    const auto closed = session.parties[Ann].takeClosed();
    CHECK_FALSE(session.parties[Bo].invited());
    return closed ? std::optional{std::pair{closed->outcome, closed->by}} : std::nullopt;
  };
  using Reason = std::optional<std::pair<DuelOutcome, PlayerId>>;
  CHECK(reasonFor([](DuelSession& s) { s.place(Bo).map = "beach"; }) ==
        Reason{{DuelOutcome::Apart, Bo}});
  CHECK(reasonFor([](DuelSession& s) {
          s.place(Ann).map = "beach";
          s.place(Bo).map = "beach";
        }) == Reason{{DuelOutcome::Apart, Ann}});
  CHECK(reasonFor([](DuelSession& s) { s.place(Bo).block = DuelBlock::Battling; }) ==
        Reason{{DuelOutcome::Battling, Bo}});
  CHECK(reasonFor([](DuelSession& s) { s.place(Ann).block = DuelBlock::Busy; }) ==
        Reason{{DuelOutcome::Busy, Ann}});
  CHECK(reasonFor([](DuelSession& s) { s.place(Bo).block = DuelBlock::Asleep; }) ==
        Reason{{DuelOutcome::Asleep, Bo}});
  CHECK(reasonFor([](DuelSession& s) { s.place(Bo).block = DuelBlock::Reborn; }) ==
        Reason{{DuelOutcome::Reborn, Bo}});
  CHECK(reasonFor([](DuelSession& s) {
          std::erase_if(s.places, [](auto& p) { return p.player == Bo; });
        })->first == DuelOutcome::Left);
  // Between maps the host runs no battle anywhere.
  CHECK(reasonFor([](DuelSession& s) { s.arena.clear(); })->first == DuelOutcome::Apart);
}

TEST_CASE("a challenged player's game declines for it, saying why") {
  DuelSession session;
  session.send(Ann, session.parties[Ann].ask(Cy));
  session.send(Cy, session.parties[Cy].answer(false, DuelOutcome::Reborn));
  const DuelClosed closed = closedOf(session.parties[Ann]);
  CHECK(closed.outcome == DuelOutcome::Reborn);
  CHECK(closed.by == Cy);
}

TEST_CASE("a yes is judged again, and a player is in one duel at a time") {
  DuelSession session;
  session.send(Ann, session.parties[Ann].ask(Bo));
  session.place(Bo).block = DuelBlock::Busy;
  session.send(Bo, session.parties[Bo].answer(true));
  CHECK(closedOf(session.parties[Bo]).outcome == DuelOutcome::Busy);
  CHECK_FALSE(session.broker.takeStart());

  session.place(Bo).block = DuelBlock::None;
  session.send(Ann, session.parties[Ann].ask(Bo));
  REQUIRE(session.parties[Bo].invited());
  // Cy cannot challenge either of them while they have a challenge open.
  session.send(Cy, session.parties[Cy].ask(Ann));
  const DuelClosed taken = closedOf(session.parties[Cy]);
  CHECK(taken.outcome == DuelOutcome::Busy);
  CHECK(taken.by == Ann);
  // Ann cannot open a second one.
  CHECK_FALSE(session.parties[Ann].ask(Cy));
  CHECK(session.broker.receive(Ann, DuelAsk{.with = Cy}, session.places, session.arena, 0).empty());
  // Nobody challenges itself.
  CHECK_FALSE(session.parties[Cy].ask(Cy));
}

TEST_CASE("one duel fights at a time on the map") {
  DuelSession session;
  const DuelState first = session.fight(Ann, Bo);
  session.place(Ann).block = DuelBlock::Battling;
  session.place(Bo).block = DuelBlock::Battling;
  session.send(Cy, session.parties[Cy].ask(Host));
  session.send(Host, session.parties[Host].answer(true));
  CHECK(closedOf(session.parties[Cy]).outcome == DuelOutcome::Battling);
  CHECK_FALSE(session.broker.takeStart());
  CHECK(session.broker.fighting() == first);
}

TEST_CASE("a fighting duel ends with a winner or a draw, told to both players") {
  DuelSession won;
  const DuelState duel = won.fight(Host, Ann);
  won.deliver(won.broker.finished(duel.duel, Ann));
  const DuelClosed result = closedOf(won.parties[Host]);
  CHECK(result.outcome == DuelOutcome::Won);
  CHECK(result.by == Ann);
  CHECK(closedOf(won.parties[Ann]) == result);
  CHECK_FALSE(won.parties[Ann].fighting());
  CHECK(won.broker.open() == 0);
  CHECK(won.broker.finished(duel.duel, Ann).empty());

  DuelSession drawn;
  const DuelState even = drawn.fight(Bo, Cy);
  drawn.deliver(drawn.broker.finished(even.duel, std::nullopt));
  CHECK(closedOf(drawn.parties[Cy]).outcome == DuelOutcome::Draw);
  CHECK_FALSE(drawn.parties[Host].takeClosed());

  DuelSession broken;
  const DuelState failed = broken.fight(Ann, Bo);
  broken.deliver(broken.broker.failed(failed.duel));
  CHECK(closedOf(broken.parties[Bo]).outcome == DuelOutcome::Failed);
}

TEST_CASE("guest against guest: the host referees and its own party stays out of it") {
  DuelSession session;
  const DuelState duel = session.fight(Bo, Cy);
  CHECK(duel.players == std::array<PlayerId, 2>{Bo, Cy});
  CHECK_FALSE(session.parties[Host].state());
  CHECK_FALSE(session.parties[Ann].state());
  // A third player's answer or cancel of that duel is ignored.
  CHECK(session.broker
            .receive(Ann, DuelAnswer{.duel = duel.duel, .accept = false}, session.places,
                     session.arena, 0)
            .empty());
  CHECK(
      session.broker.receive(Host, DuelCancel{.duel = duel.duel}, session.places, session.arena, 0)
          .empty());
  CHECK(session.broker.fighting() == duel);
}

TEST_CASE("leaving the session or the map mid-duel loses it, and a challenge just closes") {
  DuelSession gone;
  const DuelState duel = gone.fight(Ann, Bo);
  gone.deliver(gone.broker.leave(Bo));
  const DuelClosed left = closedOf(gone.parties[Ann]);
  CHECK(left.outcome == DuelOutcome::Left);
  CHECK(left.by == Bo);
  CHECK(gone.broker.takeForfeit() == Bo);
  CHECK_FALSE(gone.broker.takeForfeit());
  CHECK_FALSE(gone.parties[Bo].takeClosed());
  CHECK(gone.broker.finished(duel.duel, Ann).empty());

  DuelSession walked;
  walked.fight(Host, Cy);
  walked.place(Cy).map = "beach";
  walked.tick();
  CHECK(closedOf(walked.parties[Host]).outcome == DuelOutcome::Left);
  CHECK(walked.broker.takeForfeit() == Cy);

  DuelSession asked;
  asked.send(Ann, asked.parties[Ann].ask(Bo));
  asked.place(Ann).map = "beach";
  asked.tick();
  CHECK(closedOf(asked.parties[Bo]).outcome == DuelOutcome::Apart);
  CHECK_FALSE(asked.broker.takeForfeit());

  DuelSession quit;
  quit.send(Ann, quit.parties[Ann].ask(Bo));
  quit.deliver(quit.broker.leave(Ann));
  CHECK(closedOf(quit.parties[Bo]).outcome == DuelOutcome::Left);
  CHECK_FALSE(quit.broker.takeForfeit());
}

TEST_CASE("four players: two duels can be asked at once, each closes alone") {
  DuelSession session;
  session.send(Host, session.parties[Host].ask(Ann));
  session.send(Bo, session.parties[Bo].ask(Cy));
  CHECK(session.broker.open() == 2);
  session.send(Cy, session.parties[Cy].answer(false));
  CHECK(closedOf(session.parties[Bo]).outcome == DuelOutcome::Refused);
  CHECK(session.parties[Ann].invited());
  session.send(Ann, session.parties[Ann].answer(true));
  REQUIRE(session.broker.takeStart());
  CHECK(session.parties[Host].fighting());
}

TEST_CASE("a player's party forgets its duel when the host goes") {
  DuelParty party{Ann};
  party.receive(DuelState{.duel = 1, .players = {Bo, Ann}});
  REQUIRE(party.invited());
  party.hostLeft();
  CHECK_FALSE(party.state());
  CHECK_FALSE(party.invited());
  // News of other players' duels is not its own.
  party.receive(DuelState{.duel = 2, .players = {Bo, Cy}});
  CHECK_FALSE(party.state());
  party.receive(DuelClosed{.duel = 2, .outcome = DuelOutcome::Won, .by = Bo, .players = {Bo, Cy}});
  CHECK_FALSE(party.takeClosed());
}
