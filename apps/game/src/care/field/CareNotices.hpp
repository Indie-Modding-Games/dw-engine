#pragma once

#include <DigimonTable.hpp>
#include <ItemTable.hpp>
#include <PoopCareAdapter.hpp>

#include <cstdint>
#include <string>
#include <string_view>

#include "care/field/CareToasts.hpp"

namespace dwe::app {

// What the care's notices leave on the HUD besides the toasts: the points popup and the revisions.
struct CareCounts {
  std::int32_t revision = 0;
  std::int32_t popup = 0;
  std::int32_t popupRevision = 0;
};

// Turns the care's notices into the HUD's toasts and counts, with the species and items named.
class CareNotices {
public:
  void setNames(const assets::DigimonTable* species, const assets::ItemTable* items) {
    species_ = species;
    items_ = items;
  }
  // Takes the care's notices and publishes the first toast.
  void take(session::PoopCareAdapter& care, CareToasts& toasts);
  [[nodiscard]] std::string speciesKey(std::int32_t species) const;
  [[nodiscard]] std::string speciesKey(std::string_view id) const;
  [[nodiscard]] std::string itemKey(std::string_view id) const;
  [[nodiscard]] const assets::DigimonTable* species() const { return species_; }
  [[nodiscard]] const CareCounts& counts() const { return counts_; }

private:
  void queueGiven(session::PoopCareAdapter& care, const session::CareNotice& notice,
                  const std::string& name, CareToasts& toasts) const;

  const assets::DigimonTable* species_ = nullptr;
  const assets::ItemTable* items_ = nullptr;
  CareCounts counts_;
};

} // namespace dwe::app
