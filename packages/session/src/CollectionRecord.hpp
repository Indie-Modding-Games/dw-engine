#pragma once

#include <SessionSystem.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>

namespace dwe::session {

// What the player holds of what packs add to the collections: the medals and the cups won, by id,
// in the save section `collections`. The base medals and cups stay story triggers; a save from
// before this section holds none of a pack's. The tiers each medal reached are kept by its id; a
// save from before them has reached none.
class CollectionRecord final : public SessionSystem {
public:
  static constexpr std::string_view SaveName = "collections";

  CollectionRecord();
  ~CollectionRecord() override;
  CollectionRecord(const CollectionRecord&) = delete;
  CollectionRecord& operator=(const CollectionRecord&) = delete;
  CollectionRecord(CollectionRecord&&) = delete;
  CollectionRecord& operator=(CollectionRecord&&) = delete;

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  void giveMedal(std::string_view medal);
  [[nodiscard]] bool holdsMedal(std::string_view medal) const;
  [[nodiscard]] std::size_t medalCount() const { return held_.medals.size(); }
  // How many of the medal's tiers were reached (0 for none).
  [[nodiscard]] std::int32_t tierOf(std::string_view medal) const;
  void reachTier(std::string_view medal, std::int32_t tiers);
  void markCupWon(std::string_view cup);
  [[nodiscard]] bool cupWon(std::string_view cup) const;

private:
  class Serializer;

  struct Held {
    std::set<std::string, std::less<>> medals;
    std::set<std::string, std::less<>> cupsWon;
    std::map<std::string, std::int32_t, std::less<>> tiers;
  };

  Held held_;
  std::unique_ptr<Serializer> serializer_;
};

} // namespace dwe::session
