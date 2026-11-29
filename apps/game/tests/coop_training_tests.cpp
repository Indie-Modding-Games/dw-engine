// Training in a shared world (#365, docs/architecture/coop-training.md): a host and three guests,
// headless, each guest on a loopback link of its own and with a game session of its own. Everyone
// trains at once; the world's clock is the host's, runs only with real time, and every guest's
// follows it; each player sees who trains.
#include <dwe/game/save/storage.hpp>
#include <dwe/game/weather/climate.hpp>
#include <dwe/net/loopback.hpp>
#include <dwe/session/game_session.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "coop_gameplay_bridge.hpp"
#include "coop_training.hpp"
#include "session_fixture.hpp"

using namespace dwe::app;
namespace coop = dwe::game::coop;
using dwe::net::Millis;
using dwe::session::ClockShare;
using dwe::session::GameSession;

namespace {

constexpr double TickSeconds = 1.0 / 60.0;
constexpr Millis TickMillis{16};
constexpr std::int64_t FramesPerMinute = 20;

coop::Identity identity() {
  return {.protocol = coop::ProtocolVersion, .gameVersion = "test", .contentHash = "content"};
}

dwe::game::partner::TrainingRequest hpCourse() {
  return {.place = "trn", .course = "hp"};
}

struct Guest {
  coop::PlayerId id;
  dwe::net::LoopbackNetwork network;
  coop::CoopLink hostLink;
  coop::CoopLink guestLink;
  NetworkFieldController onHost;
  NetworkFieldController unused;
  CoopGameplayBridge hostSide;
  CoopGameplayBridge guestSide;
  std::unique_ptr<GameSession> session;
  CoopTraining training;
  std::string course;

  Guest(coop::PlayerId player, const dwe::session::testing::TestPacks& packs,
        dwe::game::save::SaveStorage& storage)
      : id{player}, network{{}, 11U + player},
        hostLink{coop::CoopLink::host(network.link(0), identity(), "Host", {}, player)},
        guestLink{coop::CoopLink::guest(network.link(1), identity(), "Guest")},
        hostSide{hostLink, onHost}, guestSide{guestLink, unused},
        session{dwe::session::testing::newGame(packs, &storage)} {
    session->shareClock(ClockShare::Guest);
  }
};

struct Room {
  dwe::session::testing::TestPacks packs;
  dwe::game::save::MemorySaveStorage storage;
  std::unique_ptr<GameSession> host = dwe::session::testing::newGame(packs, &storage);
  CoopTraining training;
  std::string course;
  std::vector<std::unique_ptr<Guest>> guests;
  Millis now{0};

  explicit Room(std::size_t players) {
    host->shareClock(ClockShare::Host);
    for (coop::PlayerId id = 1; id < players; ++id) {
      guests.push_back(std::make_unique<Guest>(id, packs, storage));
    }
    connect();
  }

  void connect() {
    for (int step = 0; step < 100; ++step) {
      poll();
    }
    for (auto& guest : guests) {
      REQUIRE(guest->hostLink.phase() == coop::LinkPhase::Ready);
      REQUIRE(guest->guestLink.localPlayer() == guest->id);
    }
  }

  Guest& join(coop::PlayerId id) {
    std::erase_if(guests, [&](const auto& guest) { return guest->id == id; });
    guests.push_back(std::make_unique<Guest>(id, packs, storage));
    connect();
    return *guests.back();
  }

  void poll() {
    now += TickMillis;
    for (auto& guest : guests) {
      guest->network.advance(TickMillis);
      guest->hostSide.poll(now);
      guest->guestSide.poll(now);
    }
  }

  void tick() {
    host->tick(TickSeconds);
    std::vector<CoopTrainingPeer> peers;
    for (auto& guest : guests) {
      peers.push_back({.id = guest->id, .bridge = &guest->hostSide});
    }
    training.hostTick(*host, course, peers, TickSeconds, false);
    for (auto& guest : guests) {
      guest->session->tick(TickSeconds);
      guest->training.guestTick(*guest->session, guest->course, guest->id, guest->guestSide,
                                TickSeconds, false);
    }
    poll();
  }

  // A player's game asks for a course through its gate, as GymScreen does, until the host answers.
  GymGate::Answer ask(CoopTraining& gate, std::string_view machine) {
    gate.want(machine);
    for (int step = 0; step < 600; ++step) {
      tick();
      if (const GymGate::Answer answer = gate.answer(); answer != GymGate::Answer::Wait) {
        if (answer == GymGate::Answer::Go) {
          gate.phase(coop::TrainingPhase::Running);
        }
        return answer;
      }
    }
    return GymGate::Answer::Wait;
  }

  void run(double seconds) {
    for (double passed = 0.0; passed < seconds; passed += TickSeconds) {
      tick();
    }
  }
};

} // namespace

TEST_CASE("coop training: four players train at once, the world's clock runs only with real time "
          "and every guest's follows it") {
  Room room{4};
  const std::int64_t start = room.host->clock().elapsedFrames();
  // Everyone on a course: the host and the three guests, the whole time.
  room.course = "trn_hp";
  for (auto& guest : room.guests) {
    guest->course = "trn_mp";
  }
  for (int second = 0; second < 20; ++second) {
    // Each player's session ends and pays its hour; the next starts at once.
    REQUIRE(room.host->train(hpCourse()).has_value());
    for (auto& guest : room.guests) {
      REQUIRE(guest->session->train(hpCourse()).has_value());
    }
    room.run(1.0);
  }
  // Twenty real seconds are twenty game minutes, however many sessions ran.
  const std::int64_t ran = room.host->clock().elapsedFrames() - start;
  CHECK(ran >= (20 * FramesPerMinute) - 3);
  CHECK(ran <= (20 * FramesPerMinute) + 3);
  for (auto& guest : room.guests) {
    CAPTURE(guest->id);
    CHECK(std::abs(guest->session->clock().elapsedFrames() - room.host->clock().elapsedFrames()) <=
          FramesPerMinute);
    // Each partner paid its twenty hours, as twenty solo sessions would.
    CHECK(guest->session->partner().state().evolution.hours ==
          room.host->partner().state().evolution.hours);
  }
}

TEST_CASE("coop training: every player sees who trains, and a player that leaves stops training") {
  Room room{3};
  room.run(0.5);
  for (coop::PlayerId id = 0; id < 3; ++id) {
    CHECK_FALSE(room.training.training(id));
  }
  room.guests.at(0)->course = "trn_speed";
  REQUIRE(room.ask(room.guests.at(0)->training, "trn_speed") == GymGate::Answer::Go);
  room.run(0.5);
  CHECK(room.training.training(1));
  CHECK(room.guests.at(1)->training.training(1));
  CHECK_FALSE(room.guests.at(1)->training.training(0));
  room.course = "trn_hp";
  REQUIRE(room.ask(room.training, "trn_hp") == GymGate::Answer::Go);
  room.run(0.5);
  CHECK(room.guests.at(0)->training.training(0));
  CHECK(room.guests.at(1)->training.training(0));
  // The trainee's own game says once that the world's time goes on.
  CHECK(room.training.takeClockNotice());
  CHECK_FALSE(room.training.takeClockNotice());
  CHECK(room.guests.at(0)->training.takeClockNotice());
  CHECK_FALSE(room.guests.at(1)->training.takeClockNotice());
  // The course ends; then a guest leaves while on a course.
  room.course.clear();
  room.training.phase(coop::TrainingPhase::Idle);
  room.run(0.5);
  CHECK_FALSE(room.guests.at(1)->training.training(0));
  room.training.playerLeft(1);
  room.guests.erase(room.guests.begin());
  room.run(0.5);
  CHECK_FALSE(room.training.training(1));
  CHECK_FALSE(room.guests.at(0)->training.training(1));
}

TEST_CASE("coop training: the host's jump reaches the guests at once, and a guest that goes on "
          "past the world waits for it") {
  Room room{2};
  room.run(1.0);
  Guest& guest = *room.guests.at(0);
  // The host slept to the next morning.
  static_cast<void>(room.host->clock().jumpTo(7, 0));
  room.run(0.5);
  CHECK(guest.session->clock().time().day == room.host->clock().time().day);
  CHECK(guest.session->clock().time().hour == 7);
  // The host's clock stands (a talk on the host): the guest's waits with it.
  room.host->clock().setRunning(false);
  room.run(0.2);
  const std::int64_t stood = guest.session->clock().elapsedFrames();
  room.run(3.0);
  CHECK(guest.session->clock().elapsedFrames() == stood);
}

TEST_CASE("coop weather (#455): every guest rolls the host's weather, told with its clock: at once "
          "to a guest that joins late or comes back, and again at once when the host's changes") {
  using dwe::game::weather::WeatherRoll;
  Room room{2};
  const WeatherRoll seasons{.seed = 0x1234'5678'9ABCULL, .seasonal = true};
  room.training.shareWeather(seasons);
  CHECK_FALSE(room.guests.front()->training.hostWeather().has_value());
  room.run(0.2);
  CHECK(room.guests.front()->training.hostWeather() == seasons);

  Guest& late = room.join(2);
  CHECK_FALSE(late.training.hostWeather().has_value());
  room.run(0.2);
  CHECK(late.training.hostWeather() == seasons);

  // The host turns its seasons off: every guest hears it before the clock's next second.
  const WeatherRoll plain{.seed = seasons.seed, .seasonal = false};
  room.training.shareWeather(plain);
  room.run(0.2);
  for (const auto& guest : room.guests) {
    CHECK(guest->training.hostWeather() == plain);
  }

  // Player 1 drops and comes back with a fresh game: it hears the host's weather again at once.
  room.training.playerLeft(1);
  Guest& back = room.join(1);
  room.run(0.2);
  CHECK(back.training.hostWeather() == plain);
}

TEST_CASE("coop weather (#455): a game alone hears no host weather and keeps its own roll") {
  CoopTraining alone;
  alone.shareWeather({.seed = 7, .seasonal = true});
  CHECK_FALSE(alone.hostWeather().has_value());
  TEST_CASE("coop training: two courses at one machine get its own spot and a side spot; the tags "
            "read the host's table (#460)") {
    Room room{3};
    room.run(0.2);
    REQUIRE(room.ask(room.guests.at(0)->training, "trn_hp") == GymGate::Answer::Go);
    REQUIRE(room.ask(room.guests.at(1)->training, "trn_hp") == GymGate::Answer::Go);
    CHECK(room.guests.at(0)->training.spot() == 0);
    CHECK(room.guests.at(1)->training.spot() == 1);
    room.run(0.3);
    for (const CoopTraining* view :
         {&room.training, &room.guests.at(0)->training, &room.guests.at(1)->training}) {
      CHECK(view->training(1));
      CHECK(view->training(2));
      CHECK_FALSE(view->training(0));
      CHECK(view->table().seats.at(2).spot == 1);
    }
    // The first lets go: its spot is free for the host's own course.
    room.guests.at(0)->training.phase(coop::TrainingPhase::Idle);
    room.run(0.3);
    REQUIRE(room.ask(room.training, "trn_hp") == GymGate::Answer::Go);
    CHECK(room.training.spot() == 0);
  }

  TEST_CASE("coop training: a partner three hours ahead of the world is refused with the minutes "
            "left (#460)") {
    Room room{2};
    room.run(0.2);
    Guest& guest = *room.guests.at(0);
    for (int session = 0; session < 3; ++session) {
      guest.session->holdForCourse(true);
      REQUIRE(guest.session->train(hpCourse()).has_value());
      guest.session->holdForCourse(false);
    }
    room.run(0.2);
    REQUIRE(guest.session->partnerLeadMinutes() > 120);
    CHECK(room.ask(guest.training, "trn_hp") == GymGate::Answer::Refused);
    const auto notice = guest.training.takeNotice();
    REQUIRE(notice);
    CHECK(notice->text == CoopTrainingExhaustedText);
    CHECK(notice->label.key == CoopLeadMinutesText);
    CHECK(notice->label.number > 0);
    CHECK_FALSE(guest.training.training(1));
  }

  TEST_CASE("coop training: alone in a co-op room a skipped session moves the world as alone; the "
            "lead shows once (#460)") {
    Room room{1};
    room.run(0.2);
    REQUIRE(room.ask(room.training, "trn_hp") == GymGate::Answer::Go);
    const std::int64_t start = room.host->clock().elapsedFrames();
    room.host->holdForCourse(true);
    room.run(2.0);
    REQUIRE(room.host->train(hpCourse()).has_value());
    room.training.phase(coop::TrainingPhase::Awarding);
    room.run(0.2);
    room.host->holdForCourse(false);
    room.training.phase(coop::TrainingPhase::Idle);
    room.run(0.2);
    // The world ran the course's seconds, then jumped by the partner's lead: about an hour in all.
    const std::int64_t ran = room.host->clock().elapsedFrames() - start;
    CHECK(ran >= 59 * FramesPerMinute);
    CHECK(ran <= 62 * FramesPerMinute);
    CHECK(room.host->partnerLeadMinutes() <= 1);
  }

  TEST_CASE("coop training: the world does not jump while another player plays on; the trainer's "
            "HUD tells its lead once (#460)") {
    Room room{2};
    room.run(0.2);
    Guest& guest = *room.guests.at(0);
    REQUIRE(room.ask(guest.training, "trn_hp") == GymGate::Answer::Go);
    const std::int64_t start = room.host->clock().elapsedFrames();
    guest.session->holdForCourse(true);
    room.run(2.0);
    REQUIRE(guest.session->train(hpCourse()).has_value());
    guest.training.phase(coop::TrainingPhase::Awarding);
    room.run(0.5);
    CHECK(room.host->clock().elapsedFrames() - start < 4 * FramesPerMinute);
    CHECK(guest.session->partnerLeadMinutes() > 50);
    const auto notice = guest.training.takeNotice();
    REQUIRE(notice);
    CHECK(notice->text == CoopTrainingLeadText);
    CHECK(notice->label.key == CoopLeadHoursText);
    CHECK(notice->label.number == 1);
  }

  TEST_CASE("coop training: a course the guest never reports past its bound is released by the "
            "host's watchdog; the guest's game hears it and lets its course go (#460)") {
    Room room{2};
    room.run(0.2);
    Guest& guest = *room.guests.at(0);
    REQUIRE(room.ask(guest.training, "trn_hp") == GymGate::Answer::Go);
    room.run(1.0);
    CHECK(room.training.training(1));
    // The guest's course hangs: it never reports its award.
    room.run(coop::TrainingBounds{}.running + 1.0);
    CHECK_FALSE(room.training.training(1));
    CHECK(room.training.table().seats.at(1).ended == coop::TrainingEnd::Watchdog);
    CHECK(guest.training.takeAbort());
    guest.training.phase(coop::TrainingPhase::Idle);
    room.run(0.5);
    REQUIRE(room.ask(guest.training, "trn_hp") == GymGate::Answer::Go);
  }
