#include "screen/BirdTransportPresenter.hpp"

#include <BirdTransport.hpp>
#include <DigimonTable.hpp>
#include <GameSession.hpp>
#include <LocalizationCatalog.hpp>
#include <MapTable.hpp>
#include <NameKeys.hpp>
#include <Ui.hpp>

#include <cstddef>
#include <string>
#include <vector>

#include "talk/BirdTransportService.hpp"

namespace dwe::features::bird_transport {
namespace {

constexpr std::string_view Revision = "bird.revision";
constexpr std::string_view RowList = "bird.row";
// The player's slot of the name table (script_value.c: getSpeakerName, speaker 0xFD).

} // namespace

void BirdTransportPresenter::show() {
  deps_.ui.show(BirdTransportDocument, true);
}

void BirdTransportPresenter::hide() {
  deps_.ui.hide(BirdTransportDocument);
}

void BirdTransportPresenter::publish() const {
  screens::publish(deps_.ui, settings(), Revision);
}

screens::ScreenSettings BirdTransportPresenter::settings() const {
  const BirdTransportService& service = deps_.service;
  const session::BirdTransport& transport = service.transport();
  const bool choice = service.talk().phase == BirdTransportPhase::Choice;
  screens::ScreenSettings out{
      {.name = "bird.phase", .value = std::string{phaseName(service.talk().phase)}},
      {.name = "bird.speaker", .value = speaker()},
      {.name = "bird.player", .value = choice ? playerName() : std::string{}},
      {.name = "bird.line_key", .value = transport.lineKey(line())},
      {.name = "bird.bits_key", .value = transport.bitsKey()},
      {.name = "bird.money", .value = static_cast<double>(transport.money())},
      {.name = "bird.choice", .value = static_cast<double>(service.talk().choice)},
      {.name = "bird.cursor", .value = static_cast<double>(service.talk().cursor.row)},
  };
  addRows(out);
  return out;
}

void BirdTransportPresenter::addRows(screens::ScreenSettings& out) const {
  const session::BirdTransport& transport = deps_.service.transport();
  const assets::MapTable* maps = deps_.service.talk().opening.maps;
  const std::vector<session::BirdRow>& rows = transport.trip().rows();
  out.push_back({.name = "bird.total", .value = static_cast<double>(rows.size())});
  for (std::size_t i = 0; i < rows.size(); ++i) {
    const session::BirdDestination& place = transport.rules().destinations[rows[i].destination];
    // calculateBirdramonMenuStrings: MAP_ENTRIES[map].loadingName, then the price.
    const assets::MapEntry* entry = maps == nullptr       ? nullptr
                                    : place.mapId.empty() ? maps->findByOriginalIndex(place.map)
                                                          : maps->find(place.mapId);
    out.push_back({.name = screens::listEntryName(RowList, i, "name"),
                   .value = entry != nullptr ? screens::mapNameKeyOf(*maps, entry->id) : ""});
    out.push_back({.name = screens::listEntryName(RowList, i, "cost"),
                   .value = static_cast<double>(place.cost)});
    out.push_back(
        {.name = screens::listEntryName(RowList, i, "affordable"), .value = rows[i].pickable()});
  }
}

std::string BirdTransportPresenter::speaker() const {
  // showMapheadSelection(..., 0xfd, ...): the yes-or-no is the player's.
  const std::string& carrier = deps_.service.talk().opening.carrierSpecies;
  if (deps_.service.talk().phase == BirdTransportPhase::Choice || carrier.empty()) {
    return {};
  }
  return screens::NameKeys{&deps_.species, nullptr, nullptr}.species(carrier);
}

std::string BirdTransportPresenter::playerName() const {
  if (const std::string& name = deps_.session.progress().names().tamer; !name.empty()) {
    return name;
  }
  return localization::tr(screens::NameKeys{&deps_.species, nullptr, nullptr}.playerDefault());
}

std::int32_t BirdTransportPresenter::line() const {
  const session::BirdTransportLines& lines = deps_.service.transport().rules().lines;
  switch (deps_.service.talk().phase) {
  case BirdTransportPhase::Confirm:
    return lines.confirm;
  case BirdTransportPhase::Choice:
    return lines.choices;
  case BirdTransportPhase::Farewell:
    return lines.farewell;
  case BirdTransportPhase::Closed:
  case BirdTransportPhase::Greeting:
  case BirdTransportPhase::List:
    break;
  }
  return lines.greeting;
}

} // namespace dwe::features::bird_transport
