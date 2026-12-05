#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <SessionMessages.hpp>
#include <SpeciesSoundBanks.hpp>

#include <charconv>
#include <system_error>
#include <vector>

namespace dwe::session {

namespace {

// vlall holds the partners' voices (slot 3), vball every species' own sounds.
constexpr std::string_view VlallFolder = "sound/vlall/";
constexpr std::string_view VballFolder = "sound/vball/";
constexpr std::string_view BankMetaName = "/bank_meta";

const core::YamlNode* scalarField(const core::YamlNode& node, std::string_view key) {
  const core::YamlNode* field = node.isMapping() ? node.find(key) : nullptr;
  return field != nullptr && field->isScalar() ? field : nullptr;
}

std::optional<std::int32_t> wholeNumber(const std::string& digits) {
  std::int32_t value = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
  return error == std::errc{} && end == digits.data() + digits.size() ? std::optional{value}
                                                                      : std::nullopt;
}

// Who a bank names in `used_by.types`: species by id and, for a species' own sounds, by type
// number (byType null for the voices).
void addBankUsers(const core::YamlNode& types, const std::string& folder,
                  std::map<std::string, std::string, std::less<>>& byName,
                  std::map<std::int32_t, std::string>* byType) {
  for (const core::YamlNode& type : types.items()) {
    if (const core::YamlNode* species = scalarField(type, "id"); species != nullptr) {
      byName.emplace(species->text(), folder);
    }
    const core::YamlNode* number = byType != nullptr ? scalarField(type, "type") : nullptr;
    if (const auto value = number != nullptr ? wholeNumber(number->text()) : std::nullopt) {
      byType->emplace(*value, folder);
    }
  }
}

} // namespace

SpeciesSoundBanks::SpeciesSoundBanks(const assets::VirtualFileSystem* files) : files_(files) {}

void SpeciesSoundBanks::read() {
  read_ = true;
  for (const assets::AssetId& id : files_->ids()) {
    const std::string_view text = id.str();
    const bool voices = text.starts_with(VlallFolder);
    if ((!voices && !text.starts_with(VballFolder)) || !text.ends_with(BankMetaName)) {
      continue;
    }
    const std::string folder{text.substr(0, text.size() - BankMetaName.size())};
    auto tree = files_->read(id).and_then([](const std::vector<std::byte>& bytes) {
      return core::parseYaml(
          std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
    });
    if (!tree) {
      core::logWarning(
          "{}", core::formatMessage(messages::SoundBankFailed, folder, tree.error().message));
      continue;
    }
    const core::YamlNode* users = tree->find("used_by");
    if (users == nullptr || !users->isMapping()) {
      continue;
    }
    if (const core::YamlNode* types = users->find("types");
        types != nullptr && types->isSequence()) {
      addBankUsers(*types, folder, voices ? vlallOf_ : vballOf_, voices ? nullptr : &vballOfType_);
    }
    if (voices && users->find("fallback") != nullptr) {
      vlallFallback_ = folder;
    }
  }
}

std::optional<std::string> SpeciesSoundBanks::folder(std::string_view species, bool partnerBank) {
  if (species.empty()) {
    return std::nullopt;
  }
  if (!read_) {
    read();
  }
  const auto& folders = partnerBank ? vlallOf_ : vballOf_;
  if (const auto found = folders.find(species); found != folders.end()) {
    return found->second;
  }
  // sound.c: loadPartnerSounds: a type outside 1 to 65 takes vlall entry 15.
  return partnerBank ? vlallFallback_ : std::nullopt;
}

std::optional<std::string> SpeciesSoundBanks::folderOfType(std::int32_t type) {
  if (!read_) {
    read();
  }
  const auto found = vballOfType_.find(type);
  return found != vballOfType_.end() ? std::optional{found->second} : std::nullopt;
}

} // namespace dwe::session
