#pragma once

#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::session {

// Species id (and the original's number) -> bank folder, from the used_by of each bank_meta of
// sound/vball/* and sound/vlall/*, read the first time a slot asks.
class SpeciesSoundBanks {
public:
  explicit SpeciesSoundBanks(const assets::VirtualFileSystem* files);

  // The vlall (partnerBank) or vball folder of a species; a species no vlall entry names takes the
  // fallback one.
  std::optional<std::string> folder(std::string_view species, bool partnerBank);
  std::optional<std::string> folderOfType(std::int32_t type);

private:
  void read();

  const assets::VirtualFileSystem* files_;
  bool read_ = false;
  std::map<std::string, std::string, std::less<>> vballOf_;
  std::map<std::int32_t, std::string> vballOfType_;
  std::map<std::string, std::string, std::less<>> vlallOf_;
  std::optional<std::string> vlallFallback_;
};

} // namespace dwe::session
