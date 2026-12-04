#include <EventBus.hpp>
#include <FeatureLifecycle.hpp>
#include <TickScheduler.hpp>
#include <dwe/core/error.hpp>

#include <doctest/doctest.h>

#include <string>
#include <utility>
#include <vector>

namespace dwe::modules {
namespace {

struct Ping {};

class Recorder final : public FeatureLifecycle {
public:
  Recorder(std::vector<std::string>& log, std::string name, bool fails = false)
      : log_(&log), name_(std::move(name)), fails_(fails) {}

  core::Result<void> onNewGame() override {
    log_->push_back(name_ + " new game");
    return fails_ ? core::fail(name_ + " failed") : core::Result<void>{};
  }
  void onTick(TickPhase phase) override {
    log_->push_back(name_ + " phase " + std::to_string(static_cast<int>(phase)));
  }
  void onShutdown() override { log_->push_back(name_ + " shutdown"); }
  void onEvent(const Ping& /*event*/) { log_->push_back(name_ + " ping"); }

private:
  std::vector<std::string>* log_;
  std::string name_;
  bool fails_;
};

TEST_CASE("a tick runs each phase over the features in the order they were added") {
  std::vector<std::string> log;
  EventBus bus;
  TickScheduler scheduler{bus};
  Recorder field{log, "field"};
  Recorder battle{log, "battle"};
  bus.subscribe<Ping>(battle);
  scheduler.add(field);
  scheduler.add(battle);
  bus.publish(Ping{});
  scheduler.tick();
  scheduler.present();
  CHECK(log == std::vector<std::string>{"field phase 0", "battle phase 0", "battle ping",
                                        "field phase 1", "battle phase 1", "field phase 2",
                                        "battle phase 2", "field phase 3", "battle phase 3",
                                        "field phase 4", "battle phase 4"});
}

// Publishes a Ping in one phase of each tick, as a screen that ends in the Simulation phase tells
// the story.
class Publisher final : public FeatureLifecycle {
public:
  Publisher(EventBus& bus, std::vector<std::string>& log, TickPhase when)
      : bus_(&bus), log_(&log), when_(when) {}

  void onTick(TickPhase phase) override {
    log_->push_back("publisher phase " + std::to_string(static_cast<int>(phase)));
    if (phase == when_) {
      bus_->publish(Ping{});
    }
  }

private:
  EventBus* bus_;
  std::vector<std::string>* log_;
  TickPhase when_;
};

TEST_CASE("an event published in a phase is handled before the next phase of the same tick") {
  for (const TickPhase when : {TickPhase::Input, TickPhase::Network, TickPhase::Simulation,
                               TickPhase::Events, TickPhase::Present}) {
    std::vector<std::string> log;
    EventBus bus;
    TickScheduler scheduler{bus};
    Publisher publisher{bus, log, when};
    Recorder story{log, "story"};
    bus.subscribe<Ping>(story);
    scheduler.add(publisher);
    scheduler.add(story);
    scheduler.tick();
    scheduler.present();
    const std::string phase = std::to_string(static_cast<int>(when));
    std::vector<std::string> expected;
    for (int each = 0; each <= static_cast<int>(TickPhase::Present); ++each) {
      expected.push_back("publisher phase " + std::to_string(each));
      expected.push_back("story phase " + std::to_string(each));
      if (std::to_string(each) == phase) {
        expected.emplace_back("story ping");
      }
    }
    CHECK(log == expected);
  }
}

TEST_CASE("a new game stops at the first feature that fails, and shutdown runs backwards") {
  std::vector<std::string> log;
  EventBus bus;
  TickScheduler scheduler{bus};
  Recorder save{log, "save"};
  Recorder story{log, "story", true};
  Recorder partner{log, "partner"};
  scheduler.add(save);
  scheduler.add(story);
  scheduler.add(partner);
  const auto started = scheduler.newGame();
  REQUIRE_FALSE(started.has_value());
  CHECK(started.error().message == "story failed");
  scheduler.shutdown();
  CHECK(log == std::vector<std::string>{"save new game", "story new game", "partner shutdown",
                                        "story shutdown", "save shutdown"});
}

} // namespace
} // namespace dwe::modules
