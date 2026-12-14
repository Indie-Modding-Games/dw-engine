#include "CollectionViews.hpp"

#include <Ui.hpp>

#include <string>

#include "CupListPublisher.hpp"
#include "MedalGridPublisher.hpp"
#include "MedalGridSettings.hpp"

namespace dwe::app {

namespace {

// The filter the screen asks for (collections.cup_filter), by name; All for any other.
game::collections::CupFilter reportedFilter(const ui::Ui& ui) {
  const ui::UiValue value = ui.reported(collection_settings::CupFilterReport);
  const std::string* name = std::get_if<std::string>(&value);
  auto filter = game::collections::CupFilter::All;
  for (std::size_t step = 0; name != nullptr && step < game::collections::CupFilterCount; ++step) {
    if (game::collections::filterName(filter) == *name) {
      return filter;
    }
    filter = game::collections::nextFilter(filter);
  }
  return game::collections::CupFilter::All;
}

} // namespace

void CollectionViews::update() {
  const bool visible = desc_.ui->isVisible(CollectionsDocument);
  if (!visible) {
    shown_ = false;
    return;
  }
  if (!shown_) {
    shown_ = true;
    publishMedals();
    filter_ = reportedFilter(*desc_.ui);
    publishCups();
    return;
  }
  publishMedalsHeld(*desc_.ui, desc_.medals);
  if (const auto filter = reportedFilter(*desc_.ui); filter != filter_) {
    filter_ = filter;
    publishCups();
  }
}

void CollectionViews::publishMedals() const {
  publishMedalGrid(*desc_.ui, desc_.medals, desc_.session);
}

void CollectionViews::publishCups() {
  publishCupList(
      *desc_.ui,
      {.session = desc_.session, .tournament = desc_.tournament, .species = desc_.species},
      filter_);
}

} // namespace dwe::app
