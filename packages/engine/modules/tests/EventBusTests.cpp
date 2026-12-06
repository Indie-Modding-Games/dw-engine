#include <EventBus.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

namespace dwe::modules {
namespace {

struct BattleEnded {
  int winner = 0;
};

struct MapEntered {
  std::string map;
};

struct Log {
  std::vector<std::string> lines;
};

struct Listener {
  Log* log = nullptr;
  std::string name;

  void onEvent(const BattleEnded& event) {
    log->lines.push_back(name + " battle " + std::to_string(event.winner));
  }
  void onEvent(const MapEntered& event) { log->lines.push_back(name + " map " + event.map); }
};

TEST_CASE("the bus holds the events until the drain and then delivers them in a fixed order") {
  Log log;
  Listener story{.log = &log, .name = "story"};
  Listener save{.log = &log, .name = "save"};
  EventBus bus;
  bus.subscribe<BattleEnded>(story);
  bus.subscribe<MapEntered>(story);
  bus.subscribe<BattleEnded>(save);
  bus.publish(MapEntered{.map = "start"});
  bus.publish(BattleEnded{.winner = 1});
  bus.publish(BattleEnded{.winner = 2});
  CHECK(log.lines.empty());
  CHECK(bus.pending() == 3);
  bus.drain();
  CHECK(log.lines == std::vector<std::string>{"story battle 1", "save battle 1", "story battle 2",
                                              "save battle 2", "story map start"});
  CHECK(bus.pending() == 0);
}

struct Echo {
  EventBus* bus = nullptr;
  int received = 0;

  void onEvent(const BattleEnded& event) {
    ++received;
    if (event.winner > 0) {
      bus->publish(BattleEnded{.winner = event.winner - 1});
    }
  }
};

TEST_CASE("an event published while the bus drains is delivered in the same drain") {
  EventBus bus;
  Echo echo{.bus = &bus};
  bus.subscribe<BattleEnded>(echo);
  bus.publish(BattleEnded{.winner = 3});
  bus.drain();
  CHECK(echo.received == 4);
  CHECK(bus.pending() == 0);
}

struct Loop {
  EventBus* bus = nullptr;
  std::size_t received = 0;

  void onEvent(const BattleEnded& event) {
    ++received;
    bus->publish(event);
  }
};

TEST_CASE("a subscriber that keeps publishing what it receives does not hang the drain") {
  EventBus bus;
  Loop loop{.bus = &bus};
  bus.subscribe<BattleEnded>(loop);
  bus.publish(BattleEnded{});
  bus.drain();
  CHECK(loop.received == EventBus::MaxEventsPerDrain);
  CHECK(bus.pending() == 0);
}

TEST_CASE("a handler taken off the bus gets no more events, the others still do") {
  EventBus bus;
  Log log;
  Listener field{.log = &log, .name = "field"};
  Listener story{.log = &log, .name = "story"};
  bus.subscribe<MapEntered>(field);
  bus.subscribe<MapEntered>(story);
  bus.subscribe<BattleEnded>(story);
  bus.unsubscribe(story);
  bus.publish(MapEntered{.map = "file_city"});
  bus.publish(BattleEnded{.winner = 2});
  bus.drain();
  CHECK(log.lines == std::vector<std::string>{"field map file_city"});
  CHECK(bus.pending() == 0);
}

TEST_CASE("an event nobody subscribed to is dropped") {
  EventBus bus;
  bus.publish(MapEntered{.map = "nowhere"});
  CHECK(bus.pending() == 0);
}

} // namespace
} // namespace dwe::modules
