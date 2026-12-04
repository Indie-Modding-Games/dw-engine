#pragma once

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace dwe::modules {

// Typed domain events between features (D4): BattleEnded, MapEntered... Commands and queries go
// through ports instead. publish only queues the event; drain, in the Events phase, delivers each
// queue in the order its event type was first subscribed, each event to its subscribers in the
// order they subscribed. The queues are kept between drains, so publishing allocates nothing once
// a queue has grown to its usual size. An event published while draining is delivered in the
// same drain.
class EventBus {
public:
  // A drain stops after this many events and drops the rest: a subscriber that keeps publishing
  // what it receives would never end the tick.
  static constexpr std::size_t MaxEventsPerDrain = 65536;

  // The handler lives as long as the bus and has onEvent(const Event&). The composition root
  // subscribes when it builds the features, never while the bus drains.
  template <class Event, class Handler>
  void subscribe(Handler& handler) {
    queueOf<Event>().subscribers.push_back(
        {.handler = &handler, .deliver = [](void* to, const Event& event) {
           static_cast<Handler*>(to)->onEvent(event);
         }});
  }

  // Takes the handler off every event type it subscribed to: a feature that ends before the bus
  // (a game's) calls it as it goes, never while the bus drains.
  template <class Handler>
  void unsubscribe(Handler& handler) {
    for (Slot& slot : slots_) {
      slot.queue->forget(&handler);
    }
  }

  // An event nobody subscribed to is dropped.
  template <class Event>
  void publish(Event event) {
    if (Queue<Event>* queue = findQueue<Event>()) {
      queue->pending.push_back(std::move(event));
    }
  }

  void drain();
  [[nodiscard]] std::size_t pending() const;

private:
  class AnyQueue {
  public:
    AnyQueue() = default;
    virtual ~AnyQueue() = default;
    AnyQueue(const AnyQueue&) = delete;
    AnyQueue& operator=(const AnyQueue&) = delete;
    AnyQueue(AnyQueue&&) = delete;
    AnyQueue& operator=(AnyQueue&&) = delete;

    // Delivers what was pending when it started, up to `budget` events (the rest stays pending);
    // how many it delivered.
    virtual std::size_t deliver(std::size_t budget) = 0;
    [[nodiscard]] virtual std::size_t size() const = 0;
    virtual void clear() = 0;
    virtual void forget(const void* handler) = 0;
  };

  template <class Event>
  struct Subscriber {
    void* handler = nullptr;
    void (*deliver)(void* handler, const Event& event) = nullptr;
  };

  template <class Event>
  class Queue final : public AnyQueue {
  public:
    std::size_t deliver(std::size_t budget) override {
      std::swap(pending, delivering);
      const std::size_t count = std::min(budget, delivering.size());
      for (std::size_t at = 0; at < count; ++at) {
        for (const Subscriber<Event>& subscriber : subscribers) {
          subscriber.deliver(subscriber.handler, delivering[at]);
        }
      }
      pending.insert(pending.begin(),
                     std::make_move_iterator(
                         std::next(delivering.begin(), static_cast<std::ptrdiff_t>(count))),
                     std::make_move_iterator(delivering.end()));
      delivering.clear();
      return count;
    }
    [[nodiscard]] std::size_t size() const override { return pending.size(); }
    void clear() override { pending.clear(); }
    void forget(const void* handler) override {
      std::erase_if(subscribers, [handler](const Subscriber<Event>& subscriber) {
        return subscriber.handler == handler;
      });
    }

    std::vector<Subscriber<Event>> subscribers;
    std::vector<Event> pending;
    std::vector<Event> delivering;
  };

  void dropPending();

  struct Slot {
    const void* type = nullptr;
    std::unique_ptr<AnyQueue> queue;
  };

  template <class Event>
  static constexpr char TypeKey{};

  template <class Event>
  Queue<Event>* findQueue() {
    for (Slot& slot : slots_) {
      if (slot.type == &TypeKey<Event>) {
        return static_cast<Queue<Event>*>(slot.queue.get());
      }
    }
    return nullptr;
  }

  template <class Event>
  Queue<Event>& queueOf() {
    if (Queue<Event>* queue = findQueue<Event>()) {
      return *queue;
    }
    slots_.push_back({.type = &TypeKey<Event>, .queue = std::make_unique<Queue<Event>>()});
    return static_cast<Queue<Event>&>(*slots_.back().queue);
  }

  std::vector<Slot> slots_;
};

} // namespace dwe::modules
