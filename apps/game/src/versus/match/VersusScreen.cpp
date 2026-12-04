#include "versus/match/VersusScreen.hpp"

#include <dwe/core/log.hpp>
#include <dwe/game/save/settings.hpp>
#include <dwe/game/save/slots.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/game/versus/network.hpp>
#include <dwe/net/rtc_peer_link.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/session/battle_adapter.hpp>
#include <dwe/session/slot_names.hpp>
#include <dwe/session/tournament_adapter.hpp>
#include <dwe/session/versus_match.hpp>

#include <algorithm>
#include <chrono>
#include <functional>
#include <optional>
#include <random>
#include <span>
#include <utility>
#include <vector>

#include "arena_view.hpp"
#include "common.hpp"
#include "session_start.hpp"

#ifndef DWE_GAME_VERSION
#define DWE_GAME_VERSION "0.0.0"
#endif

namespace dwe::app {

namespace {

constexpr std::string_view Revision = "versus.revision";
// Off every arena: where the battle keeps the trainer figure nobody plays.
constexpr std::int32_t BystanderDistance = 4000;

// The saves of the saves folder with their registered partners, in the slots' order; a save that
// cannot be read is left out.
std::vector<VersusSave> savesIn(const assets::VirtualFileSystem& files, const Options& options,
                                bool keepsSaves) {
  std::vector<VersusSave> saves;
  const std::unique_ptr<game::save::DiskSaveStorage> storage = saveStorageFor(options, keepsSaves);
  const auto settings = game::save::loadSaveSettings(files);
  if (!storage || !settings) {
    return saves;
  }
  game::save::SaveSlots slots{*storage, *settings};
  slots.setSummaryReader(session::summaryFromSections);
  for (const game::save::SlotInfo& info : slots.list()) {
    if (info.state != game::save::SlotInfo::State::Saved) {
      continue;
    }
    auto file = slots.load(info.slot);
    if (!file) {
      core::logWarning("versus: cannot read a save: {}", file.error().message);
      continue;
    }
    auto partners = session::registeredPartnersIn(*file);
    if (!partners) {
      core::logWarning("versus: cannot read a save's partners: {}", partners.error().message);
      continue;
    }
    saves.push_back({.player = file->header.summary.tamer,
                     .nickname = file->header.summary.nickname,
                     .partners = std::move(*partners)});
  }
  return saves;
}

// The other player's flow of --versus-loopback: its battles are readied as this machine's are, so
// both play the same battle, and shown nowhere.
class ReadiedOnly final : public VersusBattleView {
public:
  explicit ReadiedOnly(VersusArena& arena) : arena_{&arena} {}
  void battleStarted(game::battle::Battle& battle) override { arena_->prepare(battle); }
  void battleFrame(const game::battle::Battle& /*battle*/,
                   std::span<const game::battle::BattleEvents> /*ticks*/) override {}
  void battlesOver() override {}

private:
  VersusArena* arena_;
};

// The arenas a versus series may be on (battle.yaml: versus.arenas, numbers of the tournament's
// arenas: vs_scene.c: VS_loadArenaAssets(VS_BATTLE_SETUP.stage)), by their number; none, logged,
// when the rules give none.
std::vector<session::TournamentAdapter::ArenaStage>
arenasFor(const assets::VirtualFileSystem& files, const ruleset::Ruleset& rules,
          const session::BattleAdapter& battles) {
  std::vector<session::TournamentAdapter::ArenaStage> stages;
  const auto& versus = battles.rules().versus;
  if (!versus || versus->arenas.empty()) {
    return stages;
  }
  session::TournamentAdapterDesc arenasDesc;
  arenasDesc.files = &files;
  session::TournamentAdapter arenas{arenasDesc};
  if (auto read = arenas.readRules(rules); !read) {
    core::logWarning("versus: no arena: {}", read.error().message);
    return stages;
  }
  const std::int32_t last = std::ranges::max(versus->arenas);
  for (std::int32_t index = 0; index <= last; ++index) {
    auto stage = arenas.arenaStageAt(static_cast<std::size_t>(index));
    if (!stage) {
      core::logWarning("versus: arenas from {} on are missing: {}", index, stage.error().message);
      break;
    }
    stages.push_back(std::move(*stage));
  }
  return stages;
}

// The arena of the versus' battles; none, logged, when the renderer or the arenas give none.
std::unique_ptr<VersusArena> arenaFor(const assets::VirtualFileSystem& files,
                                      std::vector<session::TournamentAdapter::ArenaStage> stages,
                                      const session::BattleAdapter& battles,
                                      render::Renderer* renderer, audio::Audio* audio, ui::Ui& ui) {
  if (renderer == nullptr || stages.empty()) {
    return nullptr;
  }
  auto arena = VersusArena::create(VersusArenaDesc{.renderer = renderer,
                                                   .files = &files,
                                                   .species = battles.digimonTable(),
                                                   .audio = audio,
                                                   .arenas = std::move(stages),
                                                   .clock = {},
                                                   .ui = &ui});
  if (!arena) {
    core::logWarning("versus: no arena: {}", arena.error().message);
    return nullptr;
  }
  return std::move(*arena);
}

// vs_intro.c: VS__placePlayer1 and VS__placePlayer2: each battle starts with the fighters on the
// arena's start (the same on both machines: their content is checked alike); no map, the rules'
// arena radius holds them, and nobody stands aside.
std::vector<session::VersusPlacement>
placementsOf(const std::vector<session::TournamentAdapter::ArenaStage>& stages) {
  std::vector<session::VersusPlacement> placements;
  for (const session::TournamentAdapter::ArenaStage& stage : stages) {
    placements.push_back({.map = "",
                          .host = battlePointOf(stage.start.partner),
                          .guest = battlePointOf(stage.start.rival),
                          .bystander = {.x = 0, .z = -BystanderDistance}});
  }
  return placements;
}

// Whether the players wait on the network in this view: the arena is built and loaded then.
bool waitsOnLink(VersusFlow::View view) {
  using View = VersusFlow::View;
  return view == View::Hosting || view == View::Joining || view == View::WaitingLineup;
}

// Whether the players are linked or linking in this view: the battles need the arena from then on.
bool linked(VersusFlow::View view) {
  using View = VersusFlow::View;
  return view != View::Menu && view != View::HostSetup && view != View::JoinEntry &&
         view != View::Result && view != View::Error;
}

// The rules, the battles and the servers, read the first time the screen opens; false, logged,
// when they cannot be.
std::optional<game::versus::Identity> readRules(VersusScreenState& s) {
  auto rules = ruleset::loadRuleset(*s.desc.files, s.desc.options->ruleset);
  if (!rules) {
    core::logError("versus: {}", rules.error().message);
    return std::nullopt;
  }
  auto battles = std::make_unique<session::BattleAdapter>(
      session::BattleAdapterDesc{s.desc.files, {}, {}, nullptr});
  if (auto read = battles->readRules(*rules); !read) {
    core::logError("versus: {}", read.error().message);
    return std::nullopt;
  }
  auto identity = session::versusIdentity(DWE_GAME_VERSION, *rules, *s.desc.files);
  if (!identity) {
    core::logError("versus: {}", identity.error().message);
    return std::nullopt;
  }
  s.battles = std::move(battles);
  s.rules = std::make_unique<ruleset::Ruleset>(std::move(*rules));
  return std::move(*identity);
}

// The servers: the game pack's, and the command line's signaling server over it. Without a
// signaling server the links fail at once and the screen says that none is set up.
net::RtcSettings serversOf(const VersusScreenDesc& desc) {
  net::RtcSettings settings;
  if (auto network = game::versus::loadNetworkConfig(*desc.files); network) {
    settings.signalServer = std::move(network->signalServer);
    settings.iceServers = std::move(network->iceServers);
  } else {
    core::logWarning("versus: {}", network.error().message);
  }
  if (!desc.options->versusServer.empty()) {
    settings.signalServer = desc.options->versusServer;
  }
  return settings;
}

VersusFlowDesc flowDescOf(VersusScreenState& s, game::versus::Identity identity,
                          const net::RtcSettings& settings) {
  const assets::VirtualFileSystem* files = s.desc.files;
  const Options* options = s.desc.options;
  const bool keepsSaves = s.desc.keepsSaves;
  return VersusFlowDesc{
      .battles = s.battles.get(),
      .identity = std::move(identity),
      .saves = [files, options, keepsSaves] { return savesIn(*files, *options, keepsSaves); },
      // The online profile's «relay only» as it is when the link is made.
      .host =
          [&s, settings] {
            net::RtcSettings link = settings;
            link.relayOnly = s.relayOnly;
            return net::RtcPeerLink::host(std::move(link), net::openWebSocket);
          },
      .join =
          [&s, settings](std::string_view code) {
            net::RtcSettings link = settings;
            link.relayOnly = s.relayOnly;
            return net::RtcPeerLink::join(std::move(link), code, net::openWebSocket);
          },
      .seed =
          [] {
            std::random_device device;
            return (static_cast<std::uint64_t>(device()) << 32U) | device();
          },
      .boostedMoves = [&s] { return s.boostedMoves; },
      .view = nullptr,
      .placement = [&s](std::int32_t arena) -> std::optional<session::VersusPlacement> {
        if (arena < 0 || static_cast<std::size_t>(arena) >= s.placements.size()) {
          return std::nullopt;
        }
        return s.placements.at(static_cast<std::size_t>(arena));
      }};
}

// The versus flow, the first time the screen opens; false when the rules cannot be read.
bool makeFlow(VersusScreenState& s) {
  std::optional<game::versus::Identity> identity = readRules(s);
  if (!identity) {
    return false;
  }
  VersusFlowDesc desc = flowDescOf(s, std::move(*identity), serversOf(s.desc));
  if (s.desc.options->versusLoopback) {
    s.rivalDesc = desc;
    desc.host = [&s] { return s.loopback->host(); };
    desc.join = &VersusLoopback::join;
    core::logInfo("versus: --versus-loopback: the other player is this process' own");
  }
  s.flow.emplace(std::move(desc));
  return true;
}

void close(VersusScreenState& s) {
  s.active = false;
  s.closed = true;
  s.desc.ui->hide(VersusDocument);
}

void buildArena(VersusScreenState& s) {
  s.arenaBuilt = true;
  const auto started = std::chrono::steady_clock::now();
  std::vector<session::TournamentAdapter::ArenaStage> stages =
      arenasFor(*s.desc.files, *s.rules, *s.battles);
  s.placements = placementsOf(stages);
  s.arena = arenaFor(*s.desc.files, std::move(stages), *s.battles, s.desc.renderer, s.desc.audio,
                     *s.desc.ui);
  if (!s.arena) {
    return;
  }
  s.arena->scene().field().setSmoothMotion(s.smoothMotion);
  s.flow->attachView(s.arena.get());
  if (s.rivalDesc) {
    s.rivalView = std::make_unique<ReadiedOnly>(*s.arena);
    s.rivalDesc->view = s.rivalView.get();
    if (s.loopback) {
      s.loopback->attachView(s.rivalView.get());
    }
  }
  core::logInfo("versus: the arena is built in {} ms",
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::steady_clock::now() - started)
                    .count());
}

// Builds the arena ahead of the battles: once the players link, on the tick after the wait
// shows (it takes a second or two), then one more arena's model a tick.
void readyArena(VersusScreenState& s) {
  const VersusFlow::View view = s.flow->view();
  if (!s.arenaBuilt && linked(view) && (s.linking || !waitsOnLink(view))) {
    buildArena(s);
  } else if (s.arenaBuilt && s.arena && s.preloading && s.linking && waitsOnLink(view)) {
    s.preloading = s.arena->preloadArena();
  }
  s.linking = waitsOnLink(view);
}

} // namespace

VersusScreen::VersusScreen(const assets::VirtualFileSystem& files, const Options& options,
                           bool keepsSaves, ui::Ui& ui, render::Renderer* renderer,
                           audio::Audio* audio) {
  state_.desc = VersusScreenDesc{.files = &files,
                                 .options = &options,
                                 .keepsSaves = keepsSaves,
                                 .ui = &ui,
                                 .renderer = renderer,
                                 .audio = audio};
}

VersusScreen::~VersusScreen() = default;

bool VersusScreen::open() {
  if (!state_.flow && !makeFlow(state_)) {
    return false;
  }
  state_.flow->open();
  // A new opening, a new other player (once the flow let go of the last one's link): the last one
  // may have left its series.
  if (state_.rivalDesc) {
    state_.loopback = std::make_unique<VersusLoopback>(*state_.rivalDesc);
  }
  state_.lastSeconds.reset();
  state_.active = true;
  state_.closed = false;
  screens::publish(*state_.desc.ui, state_.flow->settings(), Revision);
  state_.desc.ui->show(VersusDocument, true);
  return true;
}

void VersusScreen::shutDown() {
  // The flows first: they call the views and the arena.
  state_.flow.reset();
  state_.loopback.reset();
  state_.rivalDesc.reset();
  state_.rivalView.reset();
  state_.arena.reset();
  state_.arenaBuilt = false;
  state_.active = false;
}

bool VersusScreen::handle(const ui::UiCommand& command) {
  if (!state_.active) {
    return false;
  }
  if (command.name != VersusActionCommand) {
    return command.name.starts_with("versus_");
  }
  if (const auto* action = std::get_if<std::string>(&command.value)) {
    state_.flow->act(*action);
  }
  return true;
}

void VersusScreen::type(std::string_view text, bool enter) {
  if (state_.active) {
    state_.flow->type(text, enter);
  }
}

void VersusScreen::tick(double nowSeconds) {
  if (!state_.active) {
    return;
  }
  constexpr double MillisPerSecond = 1000.0;
  readyArena(state_);
  if (state_.loopback) {
    // A tick's time at most a quarter second: a paused or stalled game (a debugger, a slow load)
    // does not make the two flows of this one process miss each other for longer.
    constexpr double LongestTick = 0.25;
    const double elapsed =
        state_.lastSeconds ? std::clamp(nowSeconds - *state_.lastSeconds, 0.0, LongestTick) : 0.0;
    state_.flow->tick(state_.loopback->now());
    state_.loopback->tick(net::Millis{static_cast<std::int64_t>(elapsed * MillisPerSecond)});
  } else {
    state_.flow->tick(net::Millis{static_cast<std::int64_t>(nowSeconds * MillisPerSecond)});
  }
  state_.lastSeconds = nowSeconds;
  if (const auto won = state_.flow->takeOutcome(); won && !state_.loopback) {
    state_.outcome = won;
  }
  if (state_.arena) {
    state_.arena->tick(TickSeconds);
  }
  if (state_.flow->closed()) {
    close(state_);
    return;
  }
  screens::publish(*state_.desc.ui, state_.flow->settings(), Revision);
}

bool VersusScreen::takeClosed() {
  return std::exchange(state_.closed, false);
}

void VersusScreen::pressFinisher() {
  if (state_.active) {
    state_.flow->act("finisher");
  }
}

FieldFeature* VersusScreen::arenaScene() {
  return state_.active && state_.arena && state_.arena->showing() ? &state_.arena->scene()
                                                                  : nullptr;
}

void VersusScreen::update(double frameSeconds, float alpha, const GraphicsOptions& graphics) {
  if (arenaScene() != nullptr) {
    state_.arena->update(frameSeconds, alpha, graphics);
  }
}

void VersusScreen::setSmoothMotion(bool on) {
  state_.smoothMotion = on;
  if (state_.arena) {
    state_.arena->scene().field().setSmoothMotion(on);
  }
}

} // namespace dwe::app
