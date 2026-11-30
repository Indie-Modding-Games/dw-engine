#include <dwe/input/action_map.hpp>

#include <algorithm>
#include <iterator>

namespace dwe::input {

void ActionMap::bind(std::string_view action, Binding binding) {
  auto entry = std::ranges::find(entries_, action, &Entry::action);
  if (entry == entries_.end()) {
    entries_.push_back(Entry{.action = std::string{action}, .bindings = {}});
    entry = std::prev(entries_.end());
  }
  entry->bindings.push_back(binding);
}

void ActionMap::clear(std::string_view action) {
  std::erase_if(entries_, [action](const Entry& entry) { return entry.action == action; });
}

const std::vector<Binding>& ActionMap::bindings(std::string_view action) const {
  static const std::vector<Binding> none;
  auto entry = std::ranges::find(entries_, action, &Entry::action);
  return entry == entries_.end() ? none : entry->bindings;
}

} // namespace dwe::input
