#include "tournament_bracket_screen.hpp"

#include <CoreLog.hpp>
#include <LocalizationCatalog.hpp>
#include <NameKeys.hpp>
#include <SessionMusic.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <utility>

namespace dwe::app {

namespace {

constexpr std::string_view BracketRevision = "tournament_bracket.revision";
constexpr std::string_view BracketPrefix = "tournament_bracket.";
// playSound(8, n): the board's sounds are in the map's slot, where loadMapSounds(0x10) put them.
constexpr std::int64_t BoardSoundSlot = 8;
// The engine's texts of the board (localization/<language>/tournament.yaml), shown by skins that
// name the round.
constexpr std::string_view RoundKey = "tournament.bracket.round";
constexpr std::string_view FinalKey = "tournament.bracket.final";
constexpr std::string_view ChampionKey = "tournament.bracket.champion";
// The cup's name by its grade, for skins that write it on the intro's card.
constexpr std::string_view CupKey = "tournament.bracket.cup";
constexpr std::size_t FinalRound = 2;

std::string bracketSetting(std::string_view name) {
  return std::format("{}{}", BracketPrefix, name);
}

std::string rectOf(const game::tournament::BracketCell& cell) {
  return std::format("{} {} {} {}", cell.u, cell.v, cell.width, cell.height);
}

const char* bracketPhaseName(std::uint8_t phase) {
  constexpr std::array<const char*, 4> Names{"hidden", "intro", "board", "tail"};
  return phase < Names.size() ? Names.at(phase) : "?";
}

// Plays a track of the board's font; false without the session's music.
bool playMusic(session::GameSession* session, const game::tournament::BracketRules& rules,
               std::int32_t track) {
  session::SessionMusic* music = session != nullptr ? session->audio().music() : nullptr;
  if (music == nullptr) {
    return false;
  }
  // stopBGM(), playMusic(0x1d, track).
  music->jukebox().playSong({.font = rules.musicFont, .track = track});
  return true;
}

void stopMusic(session::GameSession* session) {
  session::SessionMusic* music = session != nullptr ? session->audio().music() : nullptr;
  if (music != nullptr) {
    music->jukebox().stopSong();
  }
}

// The sounds the board asked for this frame.
void playBoardSounds(session::GameSession* session, game::tournament::BracketAnimation& animation) {
  game::story::SoundPort* port = session != nullptr ? session->audio().sound() : nullptr;
  for (const std::int32_t sound : animation.takeSounds()) {
    if (port != nullptr) {
      port->playSound(BoardSoundSlot, sound);
    }
  }
}

std::string pageSource(const game::tournament::BracketRules& rules, std::int32_t page,
                       std::int32_t palette) {
  const std::size_t index = std::clamp<std::size_t>(static_cast<std::size_t>(std::max(page, 0)), 0,
                                                    rules.pages.size() - 1);
  return std::format("/{}?palette={}", rules.pages.at(index), palette);
}

// A board sprite's settings under `base`: where it stands, its page and cell, and its facing.
void pushSprite(screens::ScreenSettings& out, const std::string& base, const auto& shown,
                const game::tournament::BracketRules& rules,
                const game::tournament::BracketCell& cell) {
  out.push_back({.name = bracketSetting(base + "x"), .value = static_cast<double>(shown.x)});
  out.push_back({.name = bracketSetting(base + "y"), .value = static_cast<double>(shown.y)});
  out.push_back(
      {.name = bracketSetting(base + "src"), .value = pageSource(rules, cell.page, cell.palette)});
  out.push_back({.name = bracketSetting(base + "rect"), .value = rectOf(cell)});
  out.push_back({.name = bracketSetting(base + "flip"), .value = shown.flipped});
}

std::string speciesName(const TournamentBracketScreenDesc& desc, std::int32_t number) {
  if (desc.tournament == nullptr) {
    return {};
  }
  const std::string id = desc.tournament->speciesId(number);
  if (id.empty()) {
    return {};
  }
  const screens::NameKeys names{desc.species, nullptr, nullptr};
  return localization::tr(names.species(id));
}

// The board's label: none on the intro, else the round, the final or the champion.
std::string label(bool intro, game::tournament::BracketShow show, std::size_t round) {
  if (intro) {
    return {};
  }
  if (show == game::tournament::BracketShow::Champion) {
    return localization::tr(ChampionKey);
  }
  if (round >= FinalRound) {
    return localization::tr(FinalKey);
  }
  const std::array<localization::TextArgument, 1> arguments{
      {{.name = "round", .value = std::to_string(round + 1)}}};
  return localization::tr(RoundKey, arguments);
}

} // namespace

bool TournamentBracketScreen::open() {
  animation_.reset();
  const session::TournamentAdapter* tournament = desc_.tournament;
  const game::tournament::BracketLayout* layout =
      tournament != nullptr ? tournament->tables().arenas().bracketLayout() : nullptr;
  const game::tournament::Bracket* bracket =
      tournament != nullptr ? tournament->run().bracket() : nullptr;
  if (layout == nullptr || tournament->tables().arenas().bracketRules() == nullptr ||
      bracket == nullptr || desc_.ui == nullptr) {
    core::logWarning("[port:tournament] STD_initializeBracket (std_main.c): no bracket tables in "
                     "the extraction or no bracket rules; the cup is fought without the board");
    return false;
  }
  rules_ = *tournament->tables().arenas().bracketRules();
  cup_ = {.card = tournament->run().cardImage(),
          .grade = tournament->lines().grade(tournament->run().cup()),
          .species = bracket->entrants};
  showing_ = {};
  musicPlayed_ = false;
  animation_.emplace(*layout, *bracket);
  // STD_tournamentMain: loadMapSounds(0x10), then STD_addBracketIntro.
  if (desc_.session != nullptr) {
    desc_.session->audio().useSceneSounds(rules_->soundBank);
  }
  musicPlayed_ = playMusic(desc_.session, *rules_, rules_->introTrack) || musicPlayed_;
  animation_->startIntro();
  phase_ = Phase::Intro;
  seconds_ = 0.0;
  screens::publish(*desc_.ui, settings(), BracketRevision);
  desc_.ui->show(TournamentBracketDocument);
  core::logInfo("[port:tournament] STD_addBracketIntro (std_main.c:3672): cup {} card '{}'",
                tournament->run().cup(), cup_.card);
  return true;
}

void TournamentBracketScreen::show(game::tournament::BracketShow show) {
  if (!animation_) {
    return;
  }
  showing_ = {.show = show,
              .round = desc_.tournament != nullptr ? desc_.tournament->run().round() : 0};
  // A match gave slot 8 to the battle: loadMapSounds(0x10) again.
  if (desc_.session != nullptr) {
    desc_.session->audio().useSceneSounds(rules_->soundBank);
  }
  const std::int32_t track =
      show == game::tournament::BracketShow::Champion ? rules_->championTrack : rules_->matchTrack;
  musicPlayed_ = playMusic(desc_.session, *rules_, track) || musicPlayed_;
  animation_->show(show);
  phase_ = Phase::Board;
  tailFrames_ = 0;
  seconds_ = 0.0;
  screens::publish(*desc_.ui, settings(), BracketRevision);
  desc_.ui->show(TournamentBracketDocument);
}

void TournamentBracketScreen::matchOver(bool won) {
  if (animation_) {
    animation_->matchOver(won);
  }
}

void TournamentBracketScreen::close() {
  if (!animation_) {
    return;
  }
  if (playing()) {
    hide();
  }
  animation_.reset();
  if (desc_.session == nullptr) {
    return;
  }
  // STD_deinitializeTournament: the map's sounds; after the champion's climb its music still
  // plays, and the map's comes back.
  desc_.session->audio().useSceneSounds(std::nullopt);
  session::SessionMusic* music = desc_.session->audio().music();
  if (music != nullptr && musicPlayed_ &&
      showing_.show == game::tournament::BracketShow::Champion) {
    music->replayActive();
  }
}

void TournamentBracketScreen::tick(double seconds) {
  if (phase_ == Phase::Hidden || !animation_) {
    return;
  }
  const double frameSeconds = 1.0 / static_cast<double>(rules_->framesPerSecond);
  seconds_ += seconds;
  bool changed = false;
  while (seconds_ >= frameSeconds && phase_ != Phase::Hidden) {
    seconds_ -= frameSeconds;
    frame();
    changed = true;
  }
  if (changed && phase_ != Phase::Hidden) {
    screens::publish(*desc_.ui, settings(), BracketRevision);
  }
}

void TournamentBracketScreen::frame() {
  switch (phase_) {
  case Phase::Hidden:
    return;
  case Phase::Intro:
    animation_->tick();
    playBoardSounds(desc_.session, *animation_);
    // STD_tickFrames(0x78), STD_removeBracketIntro.
    if (animation_->introDone()) {
      hide();
    }
    return;
  case Phase::Board:
    animation_->tick();
    playBoardSounds(desc_.session, *animation_);
    if (!animation_->finished()) {
      return;
    }
    if (showing_.show == game::tournament::BracketShow::Champion) {
      // fadeToBlack(10) and 11 frames before STD_removeBracket(2).
      phase_ = Phase::Tail;
      tailFrames_ = 0;
      return;
    }
    // STD_removeBracket(1): the music stops for the match.
    stopMusic(desc_.session);
    hide();
    return;
  case Phase::Tail:
    if (++tailFrames_ >= rules_->championTailFrames) {
      hide();
    }
    return;
  }
}

void TournamentBracketScreen::hide() {
  phase_ = Phase::Hidden;
  screens::publish(*desc_.ui, settings(), BracketRevision);
  desc_.ui->hide(TournamentBracketDocument);
}

screens::ScreenSettings TournamentBracketScreen::settings() const {
  screens::ScreenSettings out{
      {.name = bracketSetting("phase"),
       .value = std::string{bracketPhaseName(std::to_underlying(phase_))}},
  };
  if (phase_ == Phase::Hidden || !animation_) {
    return out;
  }
  const game::tournament::BracketAnimation::View view = animation_->view();
  const game::tournament::BracketLayout& layout =
      *desc_.tournament->tables().arenas().bracketLayout();
  const auto number = [](auto value) { return static_cast<double>(value); };
  out.push_back({.name = bracketSetting("fade"), .value = number(view.fade)});
  out.push_back({.name = bracketSetting("card"), .value = number(view.card)});
  out.push_back({.name = bracketSetting("shade"), .value = number(view.shade)});
  out.push_back({.name = bracketSetting("intro"), .value = view.intro});
  // fadeToBlack(10) after the champion's climb.
  const double blackout =
      phase_ == Phase::Tail && rules_->championFadeFrames > 0
          ? std::min(1.0, number(tailFrames_) / number(rules_->championFadeFrames))
          : 0.0;
  out.push_back({.name = bracketSetting("blackout"), .value = blackout});
  out.push_back({.name = bracketSetting("board"), .value = std::format("/{}", rules_->board)});
  out.push_back({.name = bracketSetting("card_src"),
                 .value = cup_.card.empty() ? std::string{} : std::format("/{}", cup_.card)});
  out.push_back({.name = bracketSetting("label"),
                 .value = label(phase_ == Phase::Intro, showing_.show, showing_.round)});
  const std::array<localization::TextArgument, 1> cup{{{.name = "grade", .value = cup_.grade}}};
  out.push_back({.name = bracketSetting("cup"),
                 .value = cup_.grade.empty() ? std::string{} : localization::tr(CupKey, cup)});
  for (std::size_t slot = 0; slot < view.slots.size(); ++slot) {
    const auto& shown = view.slots.at(slot);
    const game::tournament::BracketCell cell =
        game::tournament::bracketSpriteCell(layout, shown.species, shown.face);
    const std::string base = std::format("slot.{}.", slot);
    pushSprite(out, base, shown, *rules_, cell);
    out.push_back({.name = bracketSetting(base + "name"),
                   .value = speciesName(desc_, cup_.species.at(slot))});
  }
  out.push_back({.name = bracketSetting("shots"), .value = number(view.shots.size())});
  for (std::size_t shot = 0; shot < view.shots.size(); ++shot) {
    const auto& shown = view.shots[shot];
    const game::tournament::BracketCell cell =
        game::tournament::bracketShotCell(layout, shown.species);
    const std::string base = std::format("shot.{}.", shot);
    pushSprite(out, base, shown, *rules_, cell);
    out.push_back({.name = bracketSetting(base + "doubled"), .value = shown.doubled});
  }
  out.push_back({.name = bracketSetting("flashes"), .value = number(view.flashes.size())});
  out.push_back({.name = bracketSetting("flash_src"),
                 .value = pageSource(*rules_, rules_->flash.page, rules_->flash.palette)});
  out.push_back({.name = bracketSetting("flash_rect"), .value = rectOf(rules_->flash)});
  for (std::size_t flash = 0; flash < view.flashes.size(); ++flash) {
    const auto& slot = view.slots.at(view.flashes[flash]);
    out.push_back(
        {.name = bracketSetting(std::format("flash.{}.x", flash)), .value = number(slot.x)});
    out.push_back(
        {.name = bracketSetting(std::format("flash.{}.y", flash)), .value = number(slot.y)});
  }
  return out;
}

} // namespace dwe::app
