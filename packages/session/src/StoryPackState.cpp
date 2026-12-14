#include <StoryPackState.hpp>
#include <YamlReader.hpp>

#include <format>
#include <string>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view WideKey = "wide";
constexpr std::string_view RecruitedKey = "recruited";

struct SavedPackState {
  std::vector<std::int32_t> wide;
  std::vector<std::string> recruited;
};

core::Result<std::size_t> registerAt(std::int64_t index) {
  if (index < 0 || index >= static_cast<std::int64_t>(WideRegisterCount)) {
    return core::fail(
        std::format("wide register {} is outside 0-{}", index, WideRegisterCount - 1));
  }
  return static_cast<std::size_t>(index);
}

} // namespace

class StoryPackState::Serializer final : public game::save::SectionSerializer {
public:
  explicit Serializer(StoryPackState& state) : state_(&state) {}

  [[nodiscard]] core::Result<YamlNode> write() const override {
    YamlNode wide = YamlNode::sequence();
    for (std::size_t index = 0; index < SavedWideRegisters; ++index) {
      wide.append(YamlNode::scalar(std::to_string(state_->wide_[index])));
    }
    YamlNode recruited = YamlNode::sequence();
    for (const std::string& species : state_->recruits_) {
      recruited.append(YamlNode::scalar(species, YamlNode::ScalarStyle::Quoted));
    }
    YamlNode root = YamlNode::mapping();
    root.set(std::string{WideKey}, std::move(wide));
    root.set(std::string{RecruitedKey}, std::move(recruited));
    return root;
  }

  core::Result<void> read(const YamlNode& node) override {
    YamlReader reader;
    SavedPackState saved;
    if (reader.expectKeys(node, SaveName, {WideKey, RecruitedKey})) {
      for (const YamlNode& value : reader.sequence(reader.field(node, WideKey), WideKey)) {
        saved.wide.push_back(reader.integer<std::int32_t>(value));
      }
      for (const YamlNode& species :
           reader.sequence(reader.field(node, RecruitedKey), RecruitedKey)) {
        saved.recruited.push_back(reader.text(species));
      }
    }
    auto read = reader.finish(std::move(saved), std::string{SaveName});
    if (!read) {
      return std::unexpected{read.error()};
    }
    state_->clear();
    for (std::size_t index = 0; index < read->wide.size() && index < SavedWideRegisters; ++index) {
      state_->wide_[index] = read->wide[index];
    }
    for (std::string& species : read->recruited) {
      state_->recruits_.insert(std::move(species));
    }
    return {};
  }

  core::Result<void> readMissing() override {
    state_->clear();
    return {};
  }

private:
  StoryPackState* state_;
};

StoryPackState::StoryPackState() : serializer_(std::make_unique<Serializer>(*this)) {}

StoryPackState::~StoryPackState() = default;

core::Result<void> StoryPackState::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{SaveName}, *serializer_, game::save::MigrationChain{});
}

core::Result<void> StoryPackState::startNewGame(GameSession& /*session*/) {
  clear();
  return {};
}

core::Result<std::int64_t> StoryPackState::wide(std::int64_t index) const {
  return registerAt(index).transform(
      [this](std::size_t at) { return static_cast<std::int64_t>(wide_[at]); });
}

core::Result<void> StoryPackState::setWide(std::int64_t index, std::int64_t value) {
  auto at = registerAt(index);
  if (!at) {
    return std::unexpected{at.error()};
  }
  if (!std::in_range<std::int32_t>(value)) {
    return core::fail(std::format("wide register value {} does not fit in 32 bits", value));
  }
  wide_[*at] = static_cast<std::int32_t>(value);
  return {};
}

bool StoryPackState::recruited(std::string_view species) const {
  return recruits_.contains(species);
}

void StoryPackState::setRecruited(std::string_view species, bool recruited) {
  if (recruited) {
    recruits_.emplace(species);
  } else if (const auto found = recruits_.find(species); found != recruits_.end()) {
    recruits_.erase(found);
  }
}

void StoryPackState::clear() {
  wide_.fill(0);
  recruits_.clear();
}

} // namespace dwe::session
