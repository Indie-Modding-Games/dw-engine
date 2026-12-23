#pragma once

#include <algorithm>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

// Every way of turning bits into more bits: buy an item, trade it as often as the trader takes it,
// and sell what comes out.
namespace dwe::session::testing {

struct EconomyTrade {
  std::string give;
  std::string get;
};

struct EconomyLoop {
  std::string path;
  double cost = 0;
  double gain = 0;

  [[nodiscard]] double profit() const { return gain - cost; }
};

struct EconomyShops {
  // What an item costs where it is cheapest.
  std::map<std::string, std::int32_t> bought;
  std::vector<EconomyTrade> trades;
  // What the item shops pay for it.
  std::function<std::int32_t(const std::string&)> sold;
};

inline void followTrades(const EconomyShops& shops, std::vector<std::string> path, double cost,
                         std::vector<EconomyLoop>& loops) {
  const std::string item = path.back();
  std::string shown = path.front();
  for (const std::string& step : path | std::views::drop(1)) {
    shown += std::format(" > {}", step);
  }
  loops.push_back({.path = shown, .cost = cost, .gain = static_cast<double>(shops.sold(item))});
  for (const EconomyTrade& trade : shops.trades) {
    if (trade.give == item && !std::ranges::contains(path, trade.get)) {
      std::vector<std::string> longer = path;
      longer.push_back(trade.get);
      followTrades(shops, std::move(longer), cost, loops);
    }
  }
}

inline std::vector<EconomyLoop> itemLoops(const EconomyShops& shops) {
  std::vector<EconomyLoop> loops;
  for (const auto& [item, cost] : shops.bought) {
    followTrades(shops, {item}, static_cast<double>(cost), loops);
  }
  return loops;
}

inline std::vector<EconomyLoop> profitable(const std::vector<EconomyLoop>& loops) {
  std::vector<EconomyLoop> found;
  std::ranges::copy_if(loops, std::back_inserter(found),
                       [](const EconomyLoop& loop) { return loop.profit() > 0; });
  return found;
}

inline std::string shownLoops(const std::vector<EconomyLoop>& loops) {
  std::string text;
  for (const EconomyLoop& loop : loops) {
    text += std::format("\n  {}: costs {}, gives {}", loop.path, loop.cost, loop.gain);
  }
  return text;
}

} // namespace dwe::session::testing
