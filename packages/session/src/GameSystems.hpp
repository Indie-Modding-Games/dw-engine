#pragma once

#include <CardTable.hpp>
#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <EvolutionTables.hpp>
#include <FishingTable.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <MoveTable.hpp>
#include <SessionSystem.hpp>

#include <memory>
#include <optional>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::ruleset {
class Ruleset;
} // namespace dwe::ruleset

namespace dwe::session {

class BattleAdapter;
class BattleRegistry;
class CalendarAdapter;
class CityAdapter;
class CollectionRecord;
class MedalsAdapter;
class FieldItemsAdapter;
class CardShop;
class MeritShop;
class CardsAdapter;
class EvolutionAdapter;
class FishingAdapter;
class InventoryAdapter;
class PoopAdapter;
class PlayerToolsAdapter;
class PoopCareAdapter;
class ShopCounter;
class ItemKeeper;
class DiscardMenu;
class Jukebox;
class ItemTrader;
class MapHeadLineCache;
class BirdTransport;
class ModScripts;
class StoryAdapter;
class StoryFigures;
class StoryGameOrders;
class StoryScenes;
class TournamentAdapter;
class CurlingAdapter;
class MapVisits;
class Notebook;
class StoryPackState;
class PartnerRewind;
class WeatherSeed;
class WeatherCare;
class WorldWeather;
class ShopJobAdapter;
class CardDecks;
class CardDuelAdapter;
class CardMarket;

// The tables the game systems read. Loaded once, they are shared by many sessions (dwe-sim's runs);
// a table left empty is read by its adapter from the packs.
struct SystemTables {
  std::optional<game::evolution::EvolutionTables> evolution;
  std::optional<assets::ItemTable> items;
  std::optional<assets::ItemEffectTable> itemEffects;
  std::optional<assets::DigimonTable> digimon;
  std::optional<assets::MoveTable> moves;
  // data/cards, when a pack has it.
  std::optional<assets::CardTable> cards;
  // data/fishing, when a pack has it.
  std::optional<assets::FishingTable> fishing;
};

// Reads every table of the game systems from the packs, as the ruleset names them.
core::Result<SystemTables> loadSystemTables(const assets::VirtualFileSystem& files,
                                            const ruleset::Ruleset& rules);

// The partner's side: what it evolves, carries, fights and leaves behind, and the arena's games.
struct RaisingSystems {
  EvolutionAdapter* evolution = nullptr;
  InventoryAdapter* inventory = nullptr;
  BattleAdapter* battle = nullptr;
  FieldItemsAdapter* fieldItems = nullptr;
  CardsAdapter* cards = nullptr;
  FishingAdapter* fishing = nullptr;
  // The arena's tournaments the story starts (CALL_ROUTINE 6).
  TournamentAdapter* tournament = nullptr;
  // The stones game the story starts (call_partner_routine 1).
  CurlingAdapter* curling = nullptr;
  // The partner's poop piles on the ground.
  PoopAdapter* poop = nullptr;
  // The poop cleanup and the carer score (an engine improvement, the option poop_cleanup).
  PoopCareAdapter* poopCare = nullptr;
  // The player page's tools: the rods and the tools the engine adds (the poop kit).
  PlayerToolsAdapter* tools = nullptr;
  // The partners registered at the save machine.
  BattleRegistry* registry = nullptr;
  // The save machine's Devolve and rite of return (an engine improvement a ruleset turns on).
  PartnerRewind* partnerRewind = nullptr;
};

// The story and what the world keeps across days.
struct WorldSystems {
  StoryAdapter* story = nullptr;
  // The mods' entry scripts and the game events they handle.
  ModScripts* mods = nullptr;
  StoryGameOrders* storyOrders = nullptr;
  StoryScenes* scenes = nullptr;
  CalendarAdapter* calendar = nullptr;
  // The city's prosperity and the medals the field gives.
  CityAdapter* city = nullptr;
  // The packs' registers and recruits by id.
  StoryPackState* packState = nullptr;
  MedalsAdapter* medals = nullptr;
  // What the packs add to the collections that the player holds (their medals and cups won).
  CollectionRecord* collections = nullptr;
  // Where the maps' moved figures stand.
  StoryFigures* figures = nullptr;
  // The maps the player has stood on, for the island map.
  MapVisits* mapVisits = nullptr;
  Notebook* notebook = nullptr;
  // The playthrough's weather seed (an engine improvement).
  WeatherSeed* weather = nullptr;
  // The weather the rules read (the weather_effects option).
  WorldWeather* climate = nullptr;
  // What the weather does to the partner (the weather_effects option).
  WeatherCare* weatherCare = nullptr;
};

// The services the story opens.
struct ServiceSystems {
  // The shop (CALL_ROUTINE 8).
  ShopCounter* shop = nullptr;
  // The item keeper (CALL_ROUTINE 11).
  ItemKeeper* itemKeeper = nullptr;
  // The menu that picks an item from the bag (CALL_ROUTINE 0).
  DiscardMenu* discardMenu = nullptr;
  // The jukebox (CALL_ROUTINE 9).
  Jukebox* jukebox = nullptr;
  // The item trader (CALL_ROUTINE 2).
  ItemTrader* itemTrader = nullptr;
  // The bird transport (CALL_ROUTINE 10).
  BirdTransport* birdTransport = nullptr;
  // The card shop (CALL_ROUTINE 14).
  CardShop* cardShop = nullptr;
  // The merit exchange (CALL_ROUTINE 1).
  MeritShop* meritShop = nullptr;
  // The canyon shop's improved job (an engine improvement, the option shop_job.mode).
  ShopJobAdapter* shopJob = nullptr;
  // The card dispenser's duels (engine routine 265), locked without the card pack.
  CardDuelAdapter* cardDuel = nullptr;
  CardDecks* cardDecks = nullptr;
  // The shops of card packs (engine routine 267), closed without the card pack.
  CardMarket* cardMarket = nullptr;
};

// The game's systems as adapters for SessionDesc::systems, in the order they tick (evolution,
// inventory, battle, the story's game orders, story scenes, story, mod scripts, gym, shop, item
// keeper, discard menu, jukebox, item trader, bird transport, calendar, field items, cards, card
// shop, merit exchange, fishing, tournament, curling, poop piles, city, medals, battle registry,
// map visits, weather seed, shop job, card duels, card packs, poop
// care), and the adapters by type for the
// commands of the game and its menus. The session owns the adapters once given them: the typed
// pointers are valid while it lives.
struct GameSystems {
  // MAPHEAD's line tables the shops, services, tournaments and story share; the game reads them as
  // it loads (#221).
  std::shared_ptr<MapHeadLineCache> mapHeadLines;
  std::vector<std::unique_ptr<SessionSystem>> systems;
  RaisingSystems raising;
  WorldSystems world;
  ServiceSystems services;
};

// The adapters of every game system on the packs, which must outlive them, wired to each other: the
// evolution reads the learned moves from the battle adapter.
GameSystems createGameSystems(const assets::VirtualFileSystem& files, SystemTables tables = {});

} // namespace dwe::session
