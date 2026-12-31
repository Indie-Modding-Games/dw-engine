#include "CardDuelPresenter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <format>

#include "CardDuelBoardSettings.hpp"

namespace dwe::app {
namespace {

namespace duel = game::card_duel;
using screens::ScreenSettings;

constexpr std::array<std::string_view, 2> SideNames{"you", "rival"};

// The name of an enum's value in a list in the enum's order.
template <std::size_t N, typename Enum>
std::string_view nameIn(const std::array<std::string_view, N>& names, Enum value) {
  return names.at(static_cast<std::size_t>(value));
}

std::string_view viewName(CardDuelView view) {
  constexpr std::array<std::string_view, 4> Names{"closed", "duel", "deck", "guide"};
  return nameIn(Names, view);
}

std::string_view askName(CardDuelAsk ask) {
  constexpr std::array<std::string_view, 4> Names{"", "leave", "end", "redraw"};
  return nameIn(Names, ask);
}

std::string_view resultName(duel::MatchResult result) {
  constexpr std::array<std::string_view, 3> Names{"playing", "won", "lost"};
  return nameIn(Names, result);
}

// What the big button does: attack, skip the support, wait for a creature or go on.
std::string_view buttonName(const CardDuelPlay& play, duel::Phase phase) {
  if (phase == duel::Phase::Attack) {
    return "attack";
  }
  if (play.choices().plan().pass.empty()) {
    return "blocked";
  }
  return stageOf(phase) == CardDuelStage::Battle ? "skip" : "next";
}

void addHand(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  const CardDuelPlay& play = table.play();
  const duel::DuelState& board = *play.board();
  const std::uint8_t human = play.match()->human();
  const bool choosing = play.pages().first() == nullptr;
  for (std::size_t slot = 0; slot < duel::HandSize; ++slot) {
    const std::string prefix = std::format("card_duel.hand.{}", slot);
    addCardSettings(out, prefix, *table.data(), look,
                    cardIdOf(board, human, board.player(human).zones.hand.at(slot)));
    const CardDuelCardPlan card =
        choosing ? play.choices().plan().hand.at(slot) : CardDuelCardPlan{};
    addTextSetting(out, prefix + ".use", cardDuelUseName(card.use));
    addSetting(out, prefix + ".useful", card.useful ? 1 : 0);
    addSetting(out, prefix + ".charge", card.charge.empty() ? 0 : 1);
    addSetting(out, prefix + ".evolvable", card.evolvable ? 1 : 0);
    addSetting(out, prefix + ".divisor", card.divisor);
  }
}

void addChoices(ScreenSettings& out, const CardDuelPlay& play) {
  const bool choosing =
      play.pages().first() == nullptr && play.result() == duel::MatchResult::Playing;
  const auto spot = choosing ? play.choices().spot() : std::nullopt;
  constexpr std::array<std::string_view, 4> SpotNames{"hand", "attack", "deck", "next"};
  addSetting(out, "card_duel.choosing", choosing ? 1 : 0);
  addTextSetting(out, "card_duel.spot", spot ? nameIn(SpotNames, spot->kind) : "");
  addSetting(out, "card_duel.spot.slot", spot ? spot->slot : -1);
  addSetting(out, "card_duel.can_charge", choosing && play.choices().plan().canCharge() ? 1 : 0);
  addSetting(out, "card_duel.can_redraw",
             choosing && !play.choices().plan().redraw.empty() ? 1 : 0);
  addSetting(out, "card_duel.can_draw_support", choosing && play.choices().plan().fromDeck ? 1 : 0);
  addTextSetting(out, "card_duel.button", choosing ? buttonName(play, play.board()->phase) : "");
  addTextSetting(out, "card_duel.goal",
                 cardDuelGoalName(choosing ? play.choices().plan().goal : CardDuelGoal::None));
}

void addNote(ScreenSettings& out, const CardDuelPlay& play) {
  const CardDuelNote* note = play.pages().first();
  addSetting(out, "card_duel.notes", static_cast<double>(play.pages().left()));
  addTextSetting(out, "card_duel.note.kind", note == nullptr ? "" : cardDuelNoteName(note->kind));
  addTextSetting(out, "card_duel.note.side", note == nullptr ? "" : SideNames.at(note->side));
  addSetting(out, "card_duel.note.card", note == nullptr ? -1 : note->card);
  addSetting(out, "card_duel.note.value", note == nullptr ? 0 : note->value);
}

// The lesson's line; without one its step is 0, and without a lesson its steps are too.
void addLesson(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  constexpr std::array<std::string_view, 6> Acts{"read",   "place",  "charge",
                                                 "evolve", "attack", "support"};
  const CardDuelLesson* lesson = table.lesson();
  const duel::LessonStep* told =
      lesson != nullptr && table.tableHasKeys() ? lesson->told() : nullptr;
  addTextSetting(out, "card_duel.lesson.line", told == nullptr ? "" : told->line);
  addTextSetting(out, "card_duel.lesson.zone", told == nullptr ? "" : told->zone);
  addTextSetting(out, "card_duel.lesson.do", told == nullptr ? "" : nameIn(Acts, told->act));
  addSetting(out, "card_duel.lesson.step",
             told == nullptr ? 0 : static_cast<double>(std::min(lesson->step(), lesson->steps())));
  addSetting(out, "card_duel.lesson.steps",
             lesson == nullptr ? 0 : static_cast<double>(lesson->steps()));
  addTextSetting(out, "card_duel.lesson.portrait", lesson == nullptr ? "" : look.seats[1].portrait);
}

void addFigures(ScreenSettings& out, const CardDuelLook& look) {
  for (std::size_t side = 0; side < look.seats.size(); ++side) {
    const CardDuelFigureView view = look.figures ? look.figures->at(side) : CardDuelFigureView{};
    const std::string prefix = std::format("card_duel.side.{}.figure", side);
    addTextSetting(out, prefix, view.texture);
    addSetting(out, prefix + ".left", view.place.x);
    addSetting(out, prefix + ".top", view.place.y);
    addSetting(out, prefix + ".width", view.place.z - view.place.x);
    addSetting(out, prefix + ".height", view.place.w - view.place.y);
  }
}

void addDuel(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  const CardDuelPlay& play = table.play();
  const duel::DuelState& board = *play.board();
  const CardDuelNote* note = play.pages().first();
  const bool rivalTurn = note != nullptr && note->kind == CardDuelNoteKind::RivalTurn;
  addTextSetting(out, "card_duel.stage",
                 cardDuelStageName(rivalTurn ? CardDuelStage::Prepare : stageOf(board.phase)));
  addTextSetting(out, "card_duel.step", cardDuelStepName(board.phase));
  addTextSetting(out, "card_duel.turn",
                 SideNames.at(board.turnPlayer == play.match()->human() ? 0 : 1));
  addSetting(out, "card_duel.round", board.turn);
  addSetting(out, "card_duel.wins_needed", board.rules.winsNeeded);
  addTextSetting(out, "card_duel.result", resultName(play.result()));
  addTextSetting(out, "card_duel.ask", askName(play.question().asked));
  addSetting(out, "card_duel.ask.yes", play.question().yes ? 1 : 0);
  addSetting(out, "card_duel.menu",
             table.over().menu.open ? static_cast<double>(table.over().menu.cursor) : -1);
  addTextSetting(out, "card_duel.table", look.table);
  addFigures(out, look);
  addBoardSettings(out, table, look);
  addHand(out, table, look);
  addChoices(out, play);
  addNote(out, play);
  addLesson(out, table, look);
}

void addGuide(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  for (std::size_t i = 0; i < look.guide.size(); ++i) {
    addCardSettings(out, std::format("card_duel.guide.{}", i), *table.data(), look,
                    look.guide.at(i));
  }
}

void addDeck(ScreenSettings& out, const CardDuelTable& table, const CardDuelLook& look) {
  for (std::size_t i = 0; i < table.deck().cards.size(); ++i) {
    addCardSettings(out, std::format("card_duel.deck.{}", i), *table.data(), look,
                    table.deck().cards.at(i));
  }
}

} // namespace

ScreenSettings cardDuelSettings(const CardDuelTable& table, const CardDuelLook& look) {
  ScreenSettings out;
  addTextSetting(out, "card_duel.view", viewName(table.view()));
  addSetting(out, "card_duel.cursor", static_cast<double>(table.deck().cursor));
  addSetting(out, "card_duel.details", table.over().panel.isOpen() ? 1 : 0);
  const bool guide = table.over().guide || table.view() == CardDuelView::Guide;
  addSetting(out, "card_duel.guide", guide ? 1 : 0);
  if (table.data() == nullptr) {
    return out;
  }
  addCardSettings(out, "card_duel.detail", *table.data(), look, table.over().panel.card());
  addSetting(out, "card_duel.detail.index", static_cast<double>(table.over().panel.index()));
  addSetting(out, "card_duel.detail.count", static_cast<double>(table.over().panel.count()));
  if (guide) {
    addGuide(out, table, look);
  }
  if (table.view() == CardDuelView::Deck) {
    addDeck(out, table, look);
  } else if (table.play().match() != nullptr && table.play().board() != nullptr) {
    addDuel(out, table, look);
  }
  return out;
}

std::string_view cardDuelStageName(CardDuelStage stage) {
  constexpr std::array<std::string_view, 4> Names{"prepare", "evolve", "battle", "over"};
  return nameIn(Names, stage);
}

std::string_view cardDuelStepName(duel::Phase phase) {
  constexpr std::array<std::string_view, 10> Names{
      "redraw", "place",  "charge",  "evolve_card", "evolve_target",
      "evolve", "attack", "support", "support",     "over"};
  return nameIn(Names, phase);
}

std::string_view cardDuelNoteName(CardDuelNoteKind kind) {
  constexpr std::array<std::string_view, 13> Names{
      "rival_redrew", "rival_placed",   "rival_charged", "rival_evolved", "rival_support",
      "you_evolved",  "support_failed", "strike",        "knockout",      "revived",
      "over",         "stage",          "rival_turn"};
  return nameIn(Names, kind);
}

std::string_view cardDuelUseName(CardDuelUse use) {
  constexpr std::array<std::string_view, 5> Names{"", "place", "evolve_card", "evolve", "support"};
  return nameIn(Names, use);
}

std::string_view cardDuelGoalName(CardDuelGoal goal) {
  constexpr std::array<std::string_view, 5> Names{"", "evolve", "battle", "support", "strike"};
  return nameIn(Names, goal);
}

} // namespace dwe::app
