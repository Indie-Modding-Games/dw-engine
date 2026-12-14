#include "stream/StreamEffects.hpp"

#include <CoreNumberText.hpp>
#include <CoreYaml.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <ranges>
#include <utility>

#include "dev_tools.hpp"

namespace dwe::app::stream {
namespace {

constexpr std::array<std::string_view, 6> EffectCommands{"partner_set", "sleep",       "toilet",
                                                         "give_item",   "clock_speed", "scold"};
constexpr std::size_t MaxViewer = 24;
constexpr std::size_t MaxDonationsKept = 5;

std::string viewerName(std::string_view text) {
  std::string name;
  for (const char character : text) {
    if (static_cast<unsigned char>(character) >= 0x20 && character != '|' && character != 0x7F) {
      name += character;
    }
  }
  if (name.size() > MaxViewer) {
    std::size_t cut = MaxViewer;
    while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0U) == 0x80U) {
      --cut;
    }
    name.resize(cut);
  }
  return name;
}

std::vector<std::string_view> words(std::string_view line) {
  std::vector<std::string_view> out;
  for (auto part : line | std::views::split(' ')) {
    if (const std::string_view word{part.begin(), part.end()}; !word.empty()) {
      out.push_back(word);
    }
  }
  return out;
}

core::Result<std::vector<std::string>> lineList(const core::YamlNode* node, bool required) {
  std::vector<std::string> lines;
  if (node == nullptr) {
    if (required) {
      return core::fail("stream effect without lines");
    }
    return lines;
  }
  if (!node->isSequence()) {
    return core::failAt(*node, "the lines are a list");
  }
  for (const core::YamlNode& item : node->items()) {
    if (!item.isScalar() || !streamLineAllowed(item.text())) {
      return core::failAt(item, "a stream effect runs only care and partner commands");
    }
    lines.push_back(item.text());
  }
  return lines;
}

core::Result<int> whole(const core::YamlNode& effect, std::string_view key, int fallback) {
  const core::YamlNode* node = effect.find(key);
  if (node == nullptr) {
    return fallback;
  }
  const auto number = core::scalarNumber<int>(*node);
  if (!number || *number < 0) {
    return core::failAt(*node, "a whole number of zero or more");
  }
  return *number;
}

core::Result<StreamEffect> effectOf(const core::YamlNode& node) {
  const core::YamlNode* id = node.isMapping() ? node.find("id") : nullptr;
  if (id == nullptr || !id->isScalar() || id->text().empty()) {
    return core::failAt(node, "a stream effect needs an id");
  }
  StreamEffect effect{.id = id->text(),
                      .name = id->text(),
                      .lines = {},
                      .undo = {},
                      .seconds = 0,
                      .cooldown = StreamDefaultCooldown,
                      .donation = 0};
  if (const core::YamlNode* name = node.find("name"); name != nullptr && name->isScalar()) {
    effect.name = name->text();
  }
  auto lines = lineList(node.find("lines"), true);
  auto undo = lineList(node.find("undo"), false);
  auto seconds = whole(node, "seconds", 0);
  auto cooldown = whole(node, "cooldown", effect.cooldown);
  auto donation = whole(node, "donation", 0);
  if (!lines || !undo || !seconds || !cooldown || !donation) {
    return std::unexpected{!lines      ? lines.error()
                           : !undo     ? undo.error()
                           : !seconds  ? seconds.error()
                           : !cooldown ? cooldown.error()
                                       : donation.error()};
  }
  effect.lines = std::move(*lines);
  effect.undo = std::move(*undo);
  effect.seconds = *seconds;
  effect.cooldown = *cooldown;
  effect.donation = *donation;
  return effect;
}

} // namespace

const StreamEffect* StreamCatalog::find(std::string_view id) const {
  const auto found = std::ranges::find(effects, id, &StreamEffect::id);
  return found == effects.end() ? nullptr : &*found;
}

core::Result<StreamCatalog> parseStreamCatalog(std::string_view yaml) {
  auto root = core::parseYaml(yaml);
  if (root && !root->isMapping()) {
    return core::failAt(*root, "the stream effects are a mapping");
  }
  if (!root) {
    return std::unexpected{root.error()};
  }
  StreamCatalog catalog;
  auto voteSeconds = whole(*root, "vote_seconds", catalog.voteSeconds);
  auto choices = whole(*root, "choices", static_cast<int>(catalog.choices));
  if (!voteSeconds || !choices) {
    return std::unexpected{!voteSeconds ? voteSeconds.error() : choices.error()};
  }
  catalog.voteSeconds = std::max(*voteSeconds, 5);
  catalog.choices = static_cast<std::size_t>(std::clamp(*choices, 2, 5));
  const core::YamlNode* effects = root->find("effects");
  if (effects == nullptr || !effects->isSequence()) {
    return core::failAt(*root, "the stream effects need an effects list");
  }
  for (const core::YamlNode& node : effects->items()) {
    auto effect = effectOf(node);
    if (!effect) {
      return std::unexpected{effect.error()};
    }
    if (catalog.find(effect->id) != nullptr) {
      return core::failAt(node, "two stream effects share an id");
    }
    catalog.effects.push_back(std::move(*effect));
  }
  return catalog;
}

bool streamLineAllowed(std::string_view line) {
  return plainCommandLine(line, EffectCommands);
}

std::optional<StreamEvent> parseStreamLine(std::string_view line) {
  while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
    line.remove_suffix(1);
  }
  const std::vector<std::string_view> parts = words(line);
  if (parts.size() < 3) {
    return std::nullopt;
  }
  const std::string viewer = viewerName(parts[1]);
  if (viewer.empty()) {
    return std::nullopt;
  }
  if (parts[0] == "vote" && parts.size() == 3) {
    return StreamVote{.viewer = viewer, .choice = std::string{parts[2]}};
  }
  if (parts[0] == "trigger" && parts.size() == 3) {
    return StreamTrigger{.viewer = viewer, .effect = std::string{parts[2]}};
  }
  if (parts[0] == "donate" && parts.size() <= 4) {
    double amount = 0.0;
    const std::string_view text = parts[2];
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), amount);
    if (error != std::errc{} || end != text.data() + text.size() || !std::isfinite(amount) ||
        amount < 0.0) {
      return std::nullopt;
    }
    return StreamDonation{.viewer = viewer,
                          .amount = amount,
                          .effect = parts.size() == 4 ? std::string{parts[3]} : std::string{}};
  }
  return std::nullopt;
}

StreamRound::StreamRound(StreamCatalog catalog)
    : catalog_{std::move(catalog)}, cooldowns_(catalog_.effects.size(), 0.0) {
  startVote();
}

bool StreamRound::cooling(std::string_view id) const {
  const auto found = std::ranges::find(catalog_.effects, id, &StreamEffect::id);
  return found == catalog_.effects.end() ||
         cooldowns_.at(static_cast<std::size_t>(found - catalog_.effects.begin())) > 0.0;
}

void StreamRound::cool(std::string_view id) {
  const auto found = std::ranges::find(catalog_.effects, id, &StreamEffect::id);
  if (found != catalog_.effects.end()) {
    cooldowns_.at(static_cast<std::size_t>(found - catalog_.effects.begin())) = found->cooldown;
  }
}

void StreamRound::startVote() {
  ballot_.choices.clear();
  ballot_.voters.clear();
  ballot_.left = catalog_.voteSeconds;
  const std::size_t count = catalog_.effects.size();
  for (std::size_t step = 0; step < count && ballot_.choices.size() < catalog_.choices; ++step) {
    const StreamEffect& effect = catalog_.effects.at((next_ + step) % count);
    if (!cooling(effect.id)) {
      ballot_.choices.push_back(effect.id);
    }
  }
  next_ = count == 0 ? 0 : (next_ + 1) % count;
  ballot_.tallies.assign(ballot_.choices.size(), 0);
}

void StreamRound::vote(const StreamVote& vote) {
  if (std::ranges::contains(ballot_.voters, vote.viewer)) {
    return;
  }
  std::size_t index = ballot_.choices.size();
  int number = 0;
  const auto [end, error] =
      std::from_chars(vote.choice.data(), vote.choice.data() + vote.choice.size(), number);
  if (error == std::errc{} && end == vote.choice.data() + vote.choice.size() && number >= 1) {
    index = static_cast<std::size_t>(number - 1);
  } else {
    index = static_cast<std::size_t>(std::ranges::find(ballot_.choices, vote.choice) -
                                     ballot_.choices.begin());
  }
  if (index < ballot_.choices.size()) {
    ++ballot_.tallies.at(index);
    ballot_.voters.push_back(vote.viewer);
  }
}

std::optional<StreamFired> StreamRound::donate(const StreamDonation& donation) {
  donations_.insert(donations_.begin(), donation);
  if (donations_.size() > MaxDonationsKept) {
    donations_.pop_back();
  }
  const StreamEffect* effect = catalog_.find(donation.effect);
  if (effect == nullptr || effect->donation == 0 || donation.amount < effect->donation ||
      cooling(effect->id)) {
    return std::nullopt;
  }
  cool(effect->id);
  return StreamFired{.effect = effect->id, .viewer = donation.viewer, .reason = "donation"};
}

std::optional<StreamFired> StreamRound::trigger(const StreamTrigger& trigger) {
  if (cooling(trigger.effect)) {
    return std::nullopt;
  }
  cool(trigger.effect);
  return StreamFired{.effect = trigger.effect, .viewer = trigger.viewer, .reason = "trigger"};
}

std::vector<StreamFired> StreamRound::update(double seconds, std::span<const StreamEvent> events) {
  std::vector<StreamFired> fired;
  for (const StreamEvent& event : events) {
    if (const auto* vote = std::get_if<StreamVote>(&event)) {
      this->vote(*vote);
    } else if (const auto* donation = std::get_if<StreamDonation>(&event)) {
      if (auto done = donate(*donation)) {
        fired.push_back(std::move(*done));
      }
    } else if (auto done = trigger(std::get<StreamTrigger>(event))) {
      fired.push_back(std::move(*done));
    }
  }
  for (double& cooldown : cooldowns_) {
    cooldown = std::max(0.0, cooldown - seconds);
  }
  ballot_.left -= seconds;
  if (ballot_.left > 0.0) {
    return fired;
  }
  const auto best = std::ranges::max_element(ballot_.tallies);
  if (best != ballot_.tallies.end() && *best > 0) {
    const std::string& winner =
        ballot_.choices.at(static_cast<std::size_t>(best - ballot_.tallies.begin()));
    if (!cooling(winner)) {
      cool(winner);
      fired.push_back(StreamFired{.effect = winner, .viewer = {}, .reason = "vote"});
    }
  }
  startVote();
  return fired;
}

} // namespace dwe::app::stream
