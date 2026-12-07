#pragma once

#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

// The bank folders a slot plays from, first to last: a sound plays from the first one that has it.
using BankChain = std::vector<std::string>;

// "a > b", or "none", for the logs.
std::string bankChainText(const BankChain& chain);

// Species id (and the original's number) -> bank folders, from the used_by of each bank_meta of
// sound/vball/* and sound/vlall/*, and from an installed species' own bank (its asset folder's
// bank_meta, species::speciesSoundBank), read the first time a slot asks.
class SpeciesSoundBanks {
public:
  explicit SpeciesSoundBanks(const assets::VirtualFileSystem* files);

  // The vlall (partnerBank) or vball banks of a species. A base species has its own entry, and a
  // species no vlall entry names takes the fallback one. An installed species has its own bank,
  // then the entry of the base species it is `like`, then the generic one: the fallback vlall
  // entry, or the vball entry of the species that vlall entry names.
  BankChain folders(std::string_view species, bool partnerBank);
  BankChain foldersOfType(std::int32_t type);

private:
  struct InstalledSounds {
    std::optional<std::string> own;
    std::optional<std::string> like;
  };

  void read();
  const InstalledSounds& installed(std::string_view species);
  std::optional<std::string> baseFolder(std::string_view species, bool partnerBank) const;

  const assets::VirtualFileSystem* files_;
  bool read_ = false;
  std::map<std::string, std::string, std::less<>> vballOf_;
  std::map<std::int32_t, std::string> vballOfType_;
  std::map<std::string, std::string, std::less<>> vlallOf_;
  std::optional<std::string> vlallFallback_;
  std::optional<std::string> genericBody_;
  std::map<std::string, InstalledSounds, std::less<>> installed_;
};

} // namespace dwe::session
