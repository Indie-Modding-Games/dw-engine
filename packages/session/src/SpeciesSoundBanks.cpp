#include <AssetId.hpp>
#include <ContentId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <PackYaml.hpp>
#include <SessionMessages.hpp>
#include <SpeciesSoundBanks.hpp>

#include <algorithm>
#include <charconv>
#include <format>
#include <system_error>
#include <vector>

namespace dwe::session {

namespace {

// vlall holds the partners' voices (slot 3), vball every species' own sounds.
constexpr std::string_view VlallFolder = "sound/vlall/";
constexpr std::string_view VballFolder = "sound/vball/";
constexpr std::string_view BankMetaName = "/bank_meta";
// An installed species' own bank is in its asset folder (species::SpeciesSoundBankFile).
constexpr std::string_view SpeciesFolder = "digimon/";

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

// An installed species' id names its author: `author:name`.
bool isInstalled(std::string_view species) {
  const auto id = assets::ContentId::parse(species);
  return id && id->isNamespaced();
}

// The species the first of a bank's used_by types names.
std::optional<std::string> firstSpecies(const core::YamlNode* types) {
  if (types == nullptr || !types->isSequence() || types->items().empty()) {
    return std::nullopt;
  }
  const core::YamlNode* species = scalarField(types->items().front(), "id");
  return species != nullptr ? std::optional{species->text()} : std::nullopt;
}

} // namespace

SpeciesSoundBanks::SpeciesSoundBanks(const assets::VirtualFileSystem* files) : files_(files) {}

void SpeciesSoundBanks::read() {
  read_ = true;
  std::optional<std::string> fallbackSpecies;
  for (const assets::AssetId& id : files_->ids()) {
    const std::string_view text = id.str();
    const bool voices = text.starts_with(VlallFolder);
    if ((!voices && !text.starts_with(VballFolder)) || !text.ends_with(BankMetaName)) {
      continue;
    }
    const std::string folder{text.substr(0, text.size() - BankMetaName.size())};
    auto tree = readPackYaml(*files_, id);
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
      fallbackSpecies = firstSpecies(users->find("types"));
    }
  }
  if (const auto body = fallbackSpecies ? vballOf_.find(*fallbackSpecies) : vballOf_.end();
      body != vballOf_.end()) {
    genericBody_ = body->second;
  }
}

const SpeciesSoundBanks::InstalledSounds& SpeciesSoundBanks::installed(std::string_view species) {
  if (const auto found = installed_.find(species); found != installed_.end()) {
    return found->second;
  }
  InstalledSounds sounds;
  const std::string folder = std::format("{}{}", SpeciesFolder, assets::contentAssetPath(species));
  const auto meta = assets::AssetId::parse(folder + std::string{BankMetaName});
  if (meta && files_->resolve(*meta) != nullptr) {
    sounds.own = folder;
    if (auto tree = readPackYaml(*files_, *meta)) {
      if (const core::YamlNode* like = scalarField(*tree, "like"); like != nullptr) {
        sounds.like = like->text();
      }
    } else {
      core::logWarning(
          "{}", core::formatMessage(messages::SoundBankFailed, folder, tree.error().message));
    }
  }
  return installed_.emplace(std::string{species}, std::move(sounds)).first->second;
}

std::optional<std::string> SpeciesSoundBanks::baseFolder(std::string_view species,
                                                         bool partnerBank) const {
  const auto& folders = partnerBank ? vlallOf_ : vballOf_;
  const auto found = folders.find(species);
  return found != folders.end() ? std::optional{found->second} : std::nullopt;
}

BankChain SpeciesSoundBanks::folders(std::string_view species, bool partnerBank) {
  if (species.empty()) {
    return {};
  }
  if (!read_) {
    read();
  }
  // sound.c: loadPartnerSounds: a type outside 1 to 65 takes vlall entry 15.
  const std::optional<std::string>& generic = partnerBank ? vlallFallback_ : genericBody_;
  if (!isInstalled(species)) {
    const auto own = baseFolder(species, partnerBank);
    return own ? BankChain{*own} : partnerBank && generic ? BankChain{*generic} : BankChain{};
  }
  const InstalledSounds& sounds = installed(species);
  BankChain chain;
  const auto add = [&chain](const std::optional<std::string>& folder) {
    if (folder && !std::ranges::contains(chain, *folder)) {
      chain.push_back(*folder);
    }
  };
  add(sounds.own);
  add(sounds.like ? baseFolder(*sounds.like, partnerBank) : std::nullopt);
  add(generic);
  return chain;
}

BankChain SpeciesSoundBanks::foldersOfType(std::int32_t type) {
  if (!read_) {
    read();
  }
  const auto found = vballOfType_.find(type);
  return found != vballOfType_.end() ? BankChain{found->second} : BankChain{};
}

std::string bankChainText(const BankChain& chain) {
  if (chain.empty()) {
    return "none";
  }
  std::string text = chain.front();
  for (std::size_t i = 1; i < chain.size(); ++i) {
    text += std::format(" > {}", chain[i]);
  }
  return text;
}

} // namespace dwe::session
