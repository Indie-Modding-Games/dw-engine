#include <CareRules.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <GameSession.hpp>
#include <PoopAdapter.hpp>
#include <SaveSections.hpp>
#include <YamlReader.hpp>

#include <string>
#include <utility>

#include "poop_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using game::partner::EventKind;

constexpr std::string_view LookKey = "look";
constexpr std::string_view ModelKey = "model";
constexpr std::string_view ModelSizeKey = "model_size";
constexpr std::string_view WildKey = "wild";
constexpr std::string_view SquatClipKey = "squat_clip";
constexpr std::string_view AfterClipKey = "after_clip";
constexpr std::string_view EatKey = "eat";
constexpr std::string_view LargeFromKey = "large_from";
constexpr std::string_view SmallReachKey = "small_reach";
constexpr std::string_view LargeReachKey = "large_reach";
constexpr std::string_view EatClipKey = "eat_clip";

std::int32_t positive(YamlReader& reader, const YamlNode& root, std::string_view key) {
  const YamlNode& node = reader.field(root, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value <= 0) {
    reader.fail(node, core::formatMessage(poop_messages::NotPositive, key));
  }
  return value;
}

std::uint32_t clip(YamlReader& reader, const YamlNode& root, std::string_view key) {
  return reader.integer<std::uint32_t>(reader.field(root, key));
}

std::optional<WildPoopRules> wildRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(WildKey);
  if (node == nullptr || !reader.expectKeys(*node, WildKey, {SquatClipKey, AfterClipKey})) {
    return std::nullopt;
  }
  return WildPoopRules{.squatClip = clip(reader, *node, SquatClipKey),
                       .afterClip = clip(reader, *node, AfterClipKey)};
}

std::optional<EatPoopRules> eatRules(YamlReader& reader, const YamlNode& root) {
  const YamlNode* node = root.find(EatKey);
  if (node == nullptr ||
      !reader.expectKeys(*node, EatKey, {LargeFromKey, SmallReachKey, LargeReachKey, EatClipKey})) {
    return std::nullopt;
  }
  return EatPoopRules{.largeFrom = positive(reader, *node, LargeFromKey),
                      .smallReach = positive(reader, *node, SmallReachKey),
                      .largeReach = positive(reader, *node, LargeReachKey),
                      .eatClip = clip(reader, *node, EatClipKey)};
}

} // namespace

core::Result<PoopPileRules> readPoopPileRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, poop_messages::SectionText, {LookKey}, {WildKey, EatKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const YamlNode& look = reader.field(root, LookKey);
  if (!reader.expectKeys(look, LookKey, {ModelKey, ModelSizeKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  const YamlNode& modelNode = reader.field(look, ModelKey);
  const std::string text = reader.text(modelNode);
  auto model = assets::AssetId::parse(text);
  if (!model) {
    reader.fail(modelNode,
                core::formatMessage(poop_messages::BadModel, text, model.error().message));
    return std::unexpected{reader.error(section.file)};
  }
  PoopPileRules rules{
      .look = {.model = std::move(*model), .modelSize = positive(reader, look, ModelSizeKey)},
      .wild = wildRules(reader, root),
      .eat = eatRules(reader, root)};
  return reader.finish(std::move(rules), section.file);
}

ruleset::SectionChecks PoopAdapter::sectionChecks() const {
  return {
      {std::string{PoopPilesSection}, [](const ruleset::Section& section) -> core::Result<void> {
         auto rules = readPoopPileRules(section);
         if (!rules) {
           return std::unexpected{rules.error()};
         }
         return {};
       }}};
}

core::Result<void> PoopAdapter::readRules(const ruleset::Ruleset& rules) {
  rules_.reset();
  if (const ruleset::Section* section = rules.section(PoopPilesSection); section != nullptr) {
    auto read = readPoopPileRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
  }
  // The limits of the piles are the care rules' (createPoopPile); the piles placed stay.
  const ruleset::Section* care = rules.section(game::partner::CareSection);
  core::Result<game::partner::CareRules> careRules =
      core::fail(std::string{game::partner::CareSection});
  if (care != nullptr) {
    careRules = game::partner::readCareRules(*care);
  }
  if (!careRules) {
    core::logWarning("{}", core::formatMessage(poop_messages::NoPiles, careRules.error().message));
    store_.forget();
    return {};
  }
  store_.limit(careRules->toilet);
  return {};
}

core::Result<void> PoopAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{poop_messages::SaveName}, store_, game::save::MigrationChain{});
}

core::Result<void> PoopAdapter::startNewGame(GameSession& /*session*/) {
  store_.clear();
  return {};
}

void PoopAdapter::routePartnerEvent(GameSession& /*session*/,
                                    const game::partner::PartnerEvent& event) {
  if (event.kind == EventKind::PoopedOnGround) {
    store_.queue(event.value);
  }
}

} // namespace dwe::session
