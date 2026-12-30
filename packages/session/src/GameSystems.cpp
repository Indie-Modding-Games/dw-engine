#include <AssetId.hpp>
#include <BattleAdapter.hpp>
#include <BattleRegistry.hpp>
#include <BirdTransport.hpp>
#include <CalendarAdapter.hpp>
#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CardShop.hpp>
#include <CardsAdapter.hpp>
#include <CityAdapter.hpp>
#include <CollectionRecord.hpp>
#include <CoreLog.hpp>
#include <CurlingAdapter.hpp>
#include <DailyPickups.hpp>
#include <DiscardMenu.hpp>
#include <EvolutionAdapter.hpp>
#include <FieldItemsAdapter.hpp>
#include <FishingAdapter.hpp>
#include <GameSystems.hpp>
#include <GymAdapter.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <ItemTrader.hpp>
#include <MapVisits.hpp>
#include <MedalsAdapter.hpp>
#include <MeritShop.hpp>
#include <ModScripts.hpp>
#include <Notebook.hpp>
#include <PartnerRewind.hpp>
#include <PlayerToolsAdapter.hpp>
#include <PoopAdapter.hpp>
#include <PoopCareAdapter.hpp>
#include <ResidentChallenges.hpp>
#include <Ruleset.hpp>
#include <RulesetPatches.hpp>
#include <SessionJukebox.hpp>
#include <SessionMapHeadLines.hpp>
#include <SessionMessages.hpp>
#include <ShopCounter.hpp>
#include <ShopJobAdapter.hpp>
#include <SpeciesExtra.hpp>
#include <StoryAdapter.hpp>
#include <StoryFigures.hpp>
#include <StoryGameOrders.hpp>
#include <StoryKeyItems.hpp>
#include <StoryPackState.hpp>
#include <StoryReservations.hpp>
#include <StoryScenes.hpp>
#include <TournamentAdapter.hpp>
#include <WeatherCare.hpp>
#include <WeatherFishing.hpp>
#include <WeatherSeed.hpp>
#include <WorldWeather.hpp>

#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {
namespace {

// A table of the ruleset's manifest, by its role.
template <typename Table>
core::Result<Table> loadRoleTable(const assets::VirtualFileSystem& files,
                                  const ruleset::Ruleset& rules, std::string_view role,
                                  core::Result<Table> (*load)(const assets::VirtualFileSystem&,
                                                              const ruleset::Ruleset&)) {
  if (rules.table(role) == nullptr) {
    return core::fail(messages::formatMessage(messages::NoMoveTable, role));
  }
  return load(files, rules);
}

} // namespace

core::Result<SystemTables> loadSystemTables(const assets::VirtualFileSystem& files,
                                            const ruleset::Ruleset& rules) {
  auto evolution = game::evolution::EvolutionTables::load(files, rules);
  if (!evolution) {
    return std::unexpected{evolution.error()};
  }
  auto items = ruleset::loadRulesetItemTable(files, rules);
  if (!items) {
    return std::unexpected{items.error()};
  }
  auto effects = ruleset::loadRulesetItemEffectTable(files, rules);
  if (!effects) {
    return std::unexpected{effects.error()};
  }
  if (rules.table(game::evolution::DigimonTableRole) == nullptr) {
    return core::fail(
        messages::formatMessage(messages::NoMoveTable, game::evolution::DigimonTableRole));
  }
  auto digimon = ruleset::loadPatchedDigimonTable(files, rules);
  if (!digimon) {
    return std::unexpected{digimon.error()};
  }
  auto moves = loadRoleTable<assets::MoveTable>(
      files, rules, game::evolution::MoveTableRole,
      [](const assets::VirtualFileSystem& vfs, const ruleset::Ruleset& ruleset) {
        return ruleset::loadRulesetMoveTable(vfs, ruleset);
      });
  if (!moves) {
    return std::unexpected{moves.error()};
  }
  auto cards = assets::loadCardTable(files);
  if (!cards) {
    return std::unexpected{cards.error()};
  }
  auto fishing = assets::loadFishingTable(files);
  if (!fishing) {
    return std::unexpected{fishing.error()};
  }
  return SystemTables{.evolution = std::move(*evolution),
                      .items = std::move(*items),
                      .itemEffects = std::move(*effects),
                      .digimon = std::move(*digimon),
                      .moves = std::move(*moves),
                      .cards = std::move(*cards),
                      .fishing = std::move(*fishing)};
}

namespace {

// A table the game did not pass (session_start.cpp), read from the packs as the inventory does.
template <typename Table>
void loadMissing(std::optional<Table>& table, const assets::VirtualFileSystem& files,
                 core::Result<std::optional<Table>> (*load)(const assets::VirtualFileSystem&)) {
  if (table) {
    return;
  }
  if (auto read = load(files); read) {
    table = std::move(*read);
  } else {
    core::logWarning("{}", read.error().message);
  }
}

// Moves a system to the end of the tick order and keeps its typed pointer.
template <typename System>
System* add(GameSystems& game, std::unique_ptr<System> system) {
  System* typed = system.get();
  game.systems.push_back(std::move(system));
  return typed;
}

// The adapters the others wire to, made in the order they wire up, before they join the list.
struct WiredAdapters {
  std::shared_ptr<MapHeadLineCache> lines;
  std::unique_ptr<StoryAdapter> story;
  std::unique_ptr<EvolutionAdapter> evolution;
  std::unique_ptr<CardsAdapter> cards;
  std::unique_ptr<InventoryAdapter> inventory;
  std::unique_ptr<BattleAdapter> battle;
  std::unique_ptr<CalendarAdapter> calendar;
  std::unique_ptr<FieldItemsAdapter> fieldItems;
  std::unique_ptr<StoryGameOrders> storyOrders;
  std::unique_ptr<ShopCounter> shop;
  std::unique_ptr<ItemKeeper> itemKeeper;
  std::unique_ptr<CardShop> cardShop;
  std::unique_ptr<MeritShop> meritShop;
  std::unique_ptr<DiscardMenu> discardMenu;
  std::unique_ptr<Jukebox> jukebox;
  std::unique_ptr<ItemTrader> itemTrader;
  std::unique_ptr<BirdTransport> birdTransport;
  std::unique_ptr<StoryScenes> scenes;
};

// The story, the evolution, the cards, the bag and the battle.
void makeRaising(WiredAdapters& made, const assets::VirtualFileSystem& files,
                 SystemTables& tables) {
  // The story owns the raised forms the evolution rules read; a save from before the story section
  // takes them from the evolution section, which is read first.
  made.story =
      std::make_unique<StoryAdapter>(StoryAdapterDesc{.files = &files, .lineCache = made.lines});
  made.evolution = std::make_unique<EvolutionAdapter>(EvolutionAdapterDesc{
      .files = &files, .tables = std::move(tables.evolution), .story = made.story.get()});
  made.story->record().setSavedRaised(
      [evolution = made.evolution.get()] { return evolution->parts().record.state().raised; });
  // The cards name their Digimon by number; the table goes to the battle next.
  made.cards = std::make_unique<CardsAdapter>(*made.story, std::move(tables.cards),
                                              tables.digimon ? &*tables.digimon : nullptr);
  made.inventory = std::make_unique<InventoryAdapter>(
      InventoryAdapterDesc{.files = &files,
                           .items = std::move(tables.items),
                           .effects = std::move(tables.itemEffects),
                           .evolution = made.evolution.get()});
  made.battle =
      std::make_unique<BattleAdapter>(BattleAdapterDesc{.files = &files,
                                                        .digimon = std::move(tables.digimon),
                                                        .moves = std::move(tables.moves),
                                                        .inventory = made.inventory.get()});
  // The evolution requirements read the partner's learned moves from the battle adapter.
  made.evolution->parts().sources.setMoveSource(*made.battle);
  made.calendar = std::make_unique<CalendarAdapter>(*made.story);
  made.fieldItems = std::make_unique<FieldItemsAdapter>(*made.inventory, *made.story);
  made.storyOrders =
      std::make_unique<StoryGameOrders>(StoryGameOrdersDesc{.files = &files,
                                                            .story = made.story.get(),
                                                            .inventory = made.inventory.get(),
                                                            .battle = made.battle.get(),
                                                            .calendar = made.calendar.get(),
                                                            .fieldItems = made.fieldItems.get(),
                                                            .cards = made.cards.get(),
                                                            .evolution = made.evolution.get()});
}

// The services the story opens, and its scenes.
void makeServices(WiredAdapters& made, const assets::VirtualFileSystem& files) {
  InventoryAdapter* inventory = made.inventory.get();
  StoryAdapter* story = made.story.get();
  made.shop = std::make_unique<ShopCounter>(ShopCounterDesc{
      .files = &files, .lineCache = made.lines, .inventory = inventory, .story = story});
  // handleItemLoss: what a lost battle takes goes to the recycle shop.
  inventory->setLossListener(
      [shop = made.shop.get()](const std::vector<game::inventory::Stack>& lost) {
        shop->recycleStock().recycleLost(lost);
      });
  made.itemKeeper = std::make_unique<ItemKeeper>(
      ItemKeeperDesc{.files = &files, .lineCache = made.lines, .inventory = inventory});
  // dailyPStatTrigger: each new day also rolls the card shop's stock; the shop trades after the
  // cards started.
  made.cardShop = std::make_unique<CardShop>(CardShopDesc{
      .files = &files, .lineCache = made.lines, .cards = made.cards.get(), .inventory = inventory});
  made.calendar->addNewDayListener(
      [shop = made.cardShop.get()](std::int32_t days) { shop->startNewDays(days); });
  made.meritShop = std::make_unique<MeritShop>(MeritShopDesc{.files = &files,
                                                             .lineCache = made.lines,
                                                             .cards = made.cards.get(),
                                                             .inventory = inventory,
                                                             .story = story});
  made.discardMenu = std::make_unique<DiscardMenu>(DiscardMenuDesc{
      .files = &files, .lineCache = made.lines, .inventory = inventory, .story = story});
  made.jukebox = std::make_unique<Jukebox>(
      JukeboxDesc{.files = &files, .lineCache = made.lines, .story = story});
  made.itemTrader = std::make_unique<ItemTrader>(ItemTraderDesc{
      .files = &files, .lineCache = made.lines, .inventory = inventory, .story = story});
  made.birdTransport = std::make_unique<BirdTransport>(BirdTransportDesc{
      .files = &files, .lineCache = made.lines, .inventory = inventory, .story = story});
  // The story's scenes tick before the story, so what the app reported is seen the same tick.
  made.scenes = std::make_unique<StoryScenes>(StoryScenesDesc{.story = story,
                                                              .evolution = made.evolution.get(),
                                                              .inventory = inventory,
                                                              .battle = made.battle.get(),
                                                              .cardShop = made.cardShop.get()});
}

// The wired adapters in their tick order, with the mods' scripts and the gym among them.
void listWired(GameSystems& game, WiredAdapters made) {
  game.raising.evolution = add(game, std::move(made.evolution));
  game.raising.inventory = add(game, std::move(made.inventory));
  game.raising.battle = add(game, std::move(made.battle));
  game.world.storyOrders = add(game, std::move(made.storyOrders));
  game.world.scenes = add(game, std::move(made.scenes));
  // The mods' scripts run once the story's VM exists, after its readRules.
  auto modScripts = std::make_unique<ModScripts>(*made.story);
  game.world.story = add(game, std::move(made.story));
  game.world.mods = add(game, std::move(modScripts));
  game.world.storyOrders->attachGym(add(game, std::make_unique<GymAdapter>()));
  game.services.shop = add(game, std::move(made.shop));
  game.services.itemKeeper = add(game, std::move(made.itemKeeper));
  game.services.discardMenu = add(game, std::move(made.discardMenu));
  game.services.jukebox = add(game, std::move(made.jukebox));
  game.services.itemTrader = add(game, std::move(made.itemTrader));
  game.services.birdTransport = add(game, std::move(made.birdTransport));
  // The calendar runs a new game's day on the story after the story started it.
  game.world.calendar = add(game, std::move(made.calendar));
  game.raising.fieldItems = add(game, std::move(made.fieldItems));
  game.raising.cards = add(game, std::move(made.cards));
  game.services.cardShop = add(game, std::move(made.cardShop));
  game.services.meritShop = add(game, std::move(made.meritShop));
}

// The fishing, the arena's games, the poop piles, the city and its medals.
void listArena(GameSystems& game, const assets::VirtualFileSystem& files,
               std::optional<assets::FishingTable> fishing) {
  RaisingSystems& raising = game.raising;
  StoryAdapter& story = *game.world.story;
  raising.fishing =
      add(game, std::make_unique<FishingAdapter>(*raising.inventory, story, std::move(fishing)));
  game.world.collections = add(game, std::make_unique<CollectionRecord>());
  raising.tournament = add(game, std::make_unique<TournamentAdapter>(
                                     TournamentAdapterDesc{.files = &files,
                                                           .lineCache = game.mapHeadLines,
                                                           .story = &story,
                                                           .battle = raising.battle,
                                                           .inventory = raising.inventory,
                                                           .cards = raising.cards,
                                                           .record = game.world.collections}));
  game.world.scenes->setup().attachTournament(raising.tournament);
  // A species' cup gate reads the cups won.
  raising.evolution->parts().sources.setCupSource(*raising.tournament);
  raising.curling =
      add(game, std::make_unique<CurlingAdapter>(CurlingAdapterDesc{.story = &story}));
  raising.poop = add(game, std::make_unique<PoopAdapter>());
  game.world.storyOrders->attachPoop(raising.poop);
  // After the story, whose digimon table and new game they read.
  warnStoryClaimOverlaps(files);
  game.world.figures = add(game, std::make_unique<StoryFigures>());
  game.world.packState = add(game, std::make_unique<StoryPackState>());
  game.world.city = add(game, std::make_unique<CityAdapter>(story));
  game.world.city->attachPackState(game.world.packState);
  auto* challenges = add(game, std::make_unique<ResidentChallenges>(
                                   ResidentChallengesDesc{.files = &files,
                                                          .story = &story,
                                                          .city = game.world.city,
                                                          .inventory = raising.inventory}));
  game.world.storyOrders->attachPackState(game.world.packState, game.world.city, challenges);
  raising.battle->setRequestAdjuster(
      [challenges](const GameSession& session, BattleRequest& request) {
        challenges->adjustBattle(session, request);
      });
  game.world.medals = add(
      game, std::make_unique<MedalsAdapter>(MedalsAdapterDesc{.story = &story,
                                                              .battle = raising.battle,
                                                              .inventory = raising.inventory,
                                                              .cards = raising.cards,
                                                              .files = &files,
                                                              .record = game.world.collections,
                                                              .tournament = raising.tournament}));
  raising.tournament->attachMedals(game.world.medals);
}

// The registry, the map visits, the weather seed and the engine's own jobs.
void listExtras(GameSystems& game, const assets::VirtualFileSystem& files) {
  RaisingSystems& raising = game.raising;
  raising.registry = add(game, std::make_unique<BattleRegistry>());
  game.world.mapVisits = add(game, std::make_unique<MapVisits>());
  game.world.notebook =
      add(game, std::make_unique<Notebook>(NotebookDesc{.files = &files,
                                                        .story = game.world.story,
                                                        .packState = game.world.packState,
                                                        .visits = game.world.mapVisits}));
  game.raising.fieldItems->pickups().attachDaily(add(game, std::make_unique<DailyPickups>()));
  game.world.weather = add(game, std::make_unique<WeatherSeed>());
  game.world.climate = add(game, std::make_unique<WorldWeather>(WorldWeatherDesc{
                                     .files = &files, .seed = game.world.weather}));
  game.raising.battle->attachWeather(game.world.climate);
  game.world.storyOrders->attachWorld(game.world.climate, game.world.notebook);
  game.world.weatherCare =
      add(game, std::make_unique<WeatherCare>(WeatherCareDesc{.weather = game.world.climate,
                                                              .battle = raising.battle,
                                                              .seed = game.world.weather}));
  add(game, std::make_unique<WeatherFishing>(
                WeatherFishingDesc{.weather = game.world.climate, .fishing = raising.fishing}));
  game.services.shopJob =
      add(game,
          std::make_unique<ShopJobAdapter>(ShopJobAdapterDesc{.story = game.world.story,
                                                              .inventory = raising.inventory,
                                                              .keeper = game.services.itemKeeper}));
  game.world.scenes->setup().attachShopJob(game.services.shopJob);
  game.services.cardDuel =
      add(game, std::make_unique<CardDuelAdapter>(CardDuelAdapterDesc{
                    .files = &files, .story = game.world.story, .inventory = raising.inventory}));
  game.world.scenes->setup().attachCardDuel(game.services.cardDuel);
  game.services.cardDecks = add(game, std::make_unique<CardDecks>(game.services.cardDuel));
  game.services.cardMarket =
      add(game, std::make_unique<CardMarket>(CardMarketDesc{.duels = game.services.cardDuel,
                                                            .cards = raising.cards,
                                                            .inventory = raising.inventory,
                                                            .decks = game.services.cardDecks}));
  game.world.scenes->setup().attachCardMarket(game.services.cardMarket);
  game.world.calendar->addNewDayListener([market = game.services.cardMarket](std::int32_t days) {
    market->shelves().startNewDays(days);
    market->collectors().startNewDays(days);
  });
  if (game.services.cardShop != nullptr) {
    game.services.cardShop->packs().setAlwaysNew(
        [market = game.services.cardMarket] { return market->alwaysNewOriginals(); });
  }
  raising.tools = add(game, std::make_unique<PlayerToolsAdapter>(PlayerToolsDesc{
                                .inventory = raising.inventory, .story = game.world.story}));
  game.world.storyOrders->attachItemPlaces(game.services.itemKeeper, raising.tools);
  add(game, std::make_unique<StoryKeyItems>(StoryKeyItemsDesc{.story = game.world.story,
                                                              .inventory = raising.inventory,
                                                              .tools = raising.tools,
                                                              .keeper = game.services.itemKeeper}));
  auto poopCare = std::make_unique<PoopCareAdapter>(PoopCareDesc{.inventory = raising.inventory,
                                                                 .keeper = game.services.itemKeeper,
                                                                 .cards = raising.cards,
                                                                 .evolution = raising.evolution,
                                                                 .story = game.world.story,
                                                                 .poop = raising.poop,
                                                                 .tools = raising.tools});
  if (game.services.shop != nullptr) {
    game.services.shop->storyStock().setExtra(
        [care = poopCare.get()](const assets::ItemEntry& item) {
          return care->gifts().sellsInShop(item.id);
        });
  }
  raising.poopCare = add(game, std::move(poopCare));
  if (game.world.medals != nullptr) {
    game.world.medals->attach(raising.poopCare, game.services.cardMarket);
  }
  raising.partnerRewind =
      add(game, std::make_unique<PartnerRewind>(raising.evolution, raising.inventory));
}

} // namespace

GameSystems createGameSystems(const assets::VirtualFileSystem& files, SystemTables tables) {
  // Without the cards' table the player would never hold a card; without the fishing's no map
  // would have water and the pause menu would never offer Fish.
  loadMissing(tables.cards, files, &assets::loadCardTable);
  loadMissing(tables.fishing, files, &assets::loadFishingTable);
  WiredAdapters made;
  made.lines = std::make_shared<MapHeadLineCache>();
  makeRaising(made, files, tables);
  makeServices(made, files);
  GameSystems game;
  game.mapHeadLines = made.lines;
  listWired(game, std::move(made));
  listArena(game, files, std::move(tables.fishing));
  listExtras(game, files);
  return game;
}

} // namespace dwe::session
