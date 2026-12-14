#include "net/CoopNames.hpp"

namespace dwe::app {

std::string coopPlayerName(const CoopNameSources& sources) {
  if (sources.profileNamed) {
    return sources.profile;
  }
  if (!sources.chosen.empty()) {
    return sources.chosen;
  }
  return sources.recent.empty() ? sources.profile : sources.recent;
}

std::string newestTamer(std::span<const game::save::SlotInfo> slots) {
  const game::save::SlotInfo* newest = nullptr;
  for (const game::save::SlotInfo& info : slots) {
    if (info.state == game::save::SlotInfo::State::Saved && info.header &&
        !info.header->summary.tamer.empty() &&
        (newest == nullptr || info.header->updated > newest->header->updated)) {
      newest = &info;
    }
  }
  return newest != nullptr ? newest->header->summary.tamer : std::string{};
}

} // namespace dwe::app
