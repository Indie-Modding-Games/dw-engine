#pragma once

#include <FeatureScreen.hpp>
#include <ScreenStack.hpp>

#include <algorithm>
#include <vector>

namespace dwe::app {

// Who takes a command several screens share: the screen on top of the ScreenStack when it is a
// Target, then the added targets in their Order (an enum: its first value is asked first). A new
// screen plugs in by deriving from Target; the command's controller does not change.
template <class Target, class Order>
class ScreenTargets {
public:
  explicit ScreenTargets(const modules::ScreenStack& screens) : screens_{&screens} {}

  void add(Target& target, Order order) {
    remove(target);
    const auto at = std::ranges::upper_bound(targets_, order, {}, &Entry::order);
    targets_.insert(at, Entry{.order = order, .target = &target});
  }
  void remove(const Target& target) {
    std::erase_if(targets_, [&target](const Entry& entry) { return entry.target == &target; });
  }

  // Asks each in turn until one takes the command (take returns true); false when none did.
  template <class Take>
  bool ask(const Take& take) const {
    Target* top = dynamic_cast<Target*>(screens_->top());
    if (top != nullptr && take(*top)) {
      return true;
    }
    return std::ranges::any_of(targets_, [top, &take](const Entry& entry) {
      return entry.target != top && take(*entry.target);
    });
  }

private:
  struct Entry {
    Order order;
    Target* target;
  };

  const modules::ScreenStack* screens_;
  std::vector<Entry> targets_;
};

} // namespace dwe::app
