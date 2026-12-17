#include "flow/new_game/InterviewScript.hpp"

#include <AssetsSpeciesTablesPack.hpp>
#include <CoreLog.hpp>
#include <LocalizationCatalog.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <string_view>
#include <utility>

namespace dwe::app {
namespace {

// The selections' two choices (tickSelectionDialogue).
constexpr std::int64_t InterviewScriptChoices = 2;

// The states of newGameStateMachine that do something else than show a line.
constexpr std::uint8_t AnswerFirst = 0x08;
constexpr std::uint8_t AnswerSecond = 0x09;
constexpr std::uint8_t AfterAnswer = 0x11;
constexpr std::uint8_t CloseForName = 0x13;
constexpr std::uint8_t OpenNaming = 0x14;
constexpr std::uint8_t StoreName = 0x15;
constexpr std::uint8_t ConfirmName = 0x16;
constexpr std::uint8_t TamerNameAsked = 0x17;
constexpr std::uint8_t NameTheTamerAgain = 0x19;
constexpr std::uint8_t NameThePartner = 0x1A;
constexpr std::uint8_t PartnerNameAsked = 0x1B;
constexpr std::uint8_t NameThePartnerAgain = 0x1D;
constexpr std::uint8_t Done = 0x1F;
// A pack's interview (NewGameSceneRules::interview): its next page, and the row picked on top of
// the first answer's state.
constexpr std::uint8_t InterviewPage = 0x40;
constexpr std::uint8_t InterviewAnswer = 0x50;

// The lines of the scene's table (newGameStateMachine: resolveMapHeadEntry(0x4D6, i)).
constexpr std::size_t Greeting = 0x10;
constexpr std::size_t AskDigivice = 0x11;
constexpr std::size_t YesNo = 0x12;
constexpr std::size_t ISeeYes = 0x13;
constexpr std::size_t AskDayNight = 0x14;
constexpr std::size_t DayNight = 0x15;
constexpr std::size_t ISeeNo = 0x16;
constexpr std::size_t AskFriends = 0x17;
constexpr std::size_t FriendsYesNo = 0x18;
constexpr std::size_t Alright = 0x19;
constexpr std::size_t AskName = 0x1A;
constexpr std::size_t NameRight = 0x1B;
constexpr std::size_t RightYesNo = InterviewNameConfirmLine;
constexpr std::size_t AskPartnerName = 0x1D;
constexpr std::size_t PartnerNameRight = 0x1E;
constexpr std::size_t GoodName = 0x1F;
constexpr std::size_t ThatsAll = InterviewLastLine;

// A state that shows the scene's line, or its two choices, then goes on to `next` once the player
// closes it (plus the row picked, for the choices).
struct LineState {
  std::uint8_t state;
  bool choices;
  std::size_t line;
  std::uint8_t next;
};

constexpr std::array LineStates{
    LineState{.state = 0x00, .choices = false, .line = Greeting, .next = 0x02},
    LineState{.state = 0x02, .choices = false, .line = AskDigivice, .next = 0x03},
    LineState{.state = 0x03, .choices = true, .line = YesNo, .next = 0x04},
    LineState{.state = 0x04, .choices = false, .line = ISeeYes, .next = 0x06},
    LineState{.state = 0x06, .choices = false, .line = AskDayNight, .next = 0x07},
    LineState{.state = 0x07, .choices = true, .line = DayNight, .next = AnswerFirst},
    LineState{.state = 0x05, .choices = false, .line = ISeeNo, .next = 0x0A},
    LineState{.state = 0x0A, .choices = false, .line = AskFriends, .next = 0x0B},
    LineState{.state = 0x0B, .choices = true, .line = FriendsYesNo, .next = AnswerFirst},
    LineState{.state = AfterAnswer, .choices = false, .line = Alright, .next = 0x12},
    LineState{.state = 0x12, .choices = false, .line = AskName, .next = CloseForName},
    LineState{.state = TamerNameAsked, .choices = true, .line = RightYesNo, .next = 0x18},
    LineState{.state = 0x18, .choices = false, .line = AskPartnerName, .next = NameThePartner},
    LineState{.state = PartnerNameAsked, .choices = true, .line = RightYesNo, .next = 0x1C},
    LineState{.state = 0x1C, .choices = false, .line = GoodName, .next = 0x1E},
    LineState{.state = 0x1E, .choices = false, .line = ThatsAll, .next = Done},
};

std::uint64_t ticksOf(const NewGameSceneRules& rules, std::uint32_t frames) {
  return static_cast<std::uint64_t>(frames) * rules.frameTicks;
}

StoryInput storyInputOf(const InterviewProgress& progress, const InterviewBox& box) {
  if (!progress.turned || progress.endTick || !box.takesPresses(progress.ticks)) {
    return StoryInput::None;
  }
  switch (box.waiting()) {
  case InterviewWaiting::Line:
    return StoryInput::Page;
  case InterviewWaiting::Selection:
    return StoryInput::Choice;
  case InterviewWaiting::Nothing:
  case InterviewWaiting::Naming:
    break;
  }
  return StoryInput::None;
}

// A pack's interview in place of the original's questions; false when the state is not its.
bool stepInterview(const session::NewGameInterview& interview, InterviewProgress& progress,
                   InterviewBox& box, const InterviewNames& names) {
  std::uint8_t& state = progress.state;
  if (state == 0x02) {
    state = InterviewPage;
  }
  const auto row = static_cast<std::size_t>(state) - InterviewAnswer;
  if (state >= InterviewAnswer && row < session::InterviewMostAnswers) {
    progress.picks.push_back(row);
    ++progress.question;
    progress.introSaid = false;
    state = InterviewPage;
  }
  if (state != InterviewPage) {
    return false;
  }
  if (progress.question >= interview.questions.size()) {
    progress.partner = session::interviewPartner(interview, progress.picks);
    core::logDebug("[new-game] interview: {} answers pick '{}'", progress.picks.size(),
                   *progress.partner);
    state = AfterAnswer;
    return false;
  }
  const session::InterviewQuestion& question = interview.questions[progress.question];
  if (question.intro && !progress.introSaid) {
    progress.introSaid = true;
    progress.next = InterviewPage;
    box.say(std::vector<std::string>{*question.intro}, names, progress.ticks);
    return true;
  }
  std::vector<std::string> keys{question.prompt};
  for (const session::InterviewAnswer& answer : question.answers) {
    keys.push_back(answer.text);
  }
  progress.next = InterviewAnswer;
  box.ask(std::move(keys), names, progress.ticks);
  return true;
}

// The rows the shown selection offers: a pack question's answers, or the original's two choices.
std::int64_t choicesOf(const NewGameSceneRules& rules, const InterviewProgress& progress) {
  if (rules.interview && progress.next == InterviewAnswer &&
      progress.question < rules.interview->questions.size()) {
    return static_cast<std::int64_t>(rules.interview->questions[progress.question].answers.size());
  }
  return InterviewScriptChoices;
}

} // namespace

InterviewScript::InterviewScript(ui::Ui& ui, NewGameSceneRules rules,
                                 std::vector<std::string> lines, game::story::SoundPort* sound)
    : rules_(std::move(rules)), box_(ui, std::move(lines), rules_, sound),
      naming_(ui, rules_.naming, rules_.sounds) {
  naming_.setSound(sound);
}

bool InterviewScript::advance() {
  ++progress_.ticks;
  if (progress_.turned || progress_.ticks < ticksOf(rules_, rules_.host.turnFrame)) {
    return false;
  }
  progress_.turned = true;
  return true;
}

void InterviewScript::run(const input::InputState& input) {
  if (!progress_.turned || progress_.endTick) {
    return;
  }
  take(input);
  step();
}

bool InterviewScript::press(const StoryPress& press) {
  const StoryInput input = storyInputOf(progress_, box_);
  const auto keys = storyKeysOf(press, input, choicesOf(rules_, progress_));
  if (!keys) {
    core::logDebug("[port:story] {} refused: the box waits for {}",
                   contract::commandName(storyCommandOf(press.key)),
                   input == StoryInput::None ? "nothing" : storyInputName(input));
    return true;
  }
  asked_.confirm = asked_.confirm || keys->confirm;
  asked_.cancel = asked_.cancel || keys->cancel;
  if (keys->clicked) {
    asked_.clicked = keys->clicked;
  }
  return true;
}

void InterviewScript::publish() const {
  ui::Ui& ui = box_.ui();
  ui.setSetting(StoryInputSetting, std::string{storyInputName(storyInputOf(progress_, box_))});
  ui.setSetting(StoryPageSetting, static_cast<double>(box_.pages()));
}

void InterviewScript::take(const input::InputState& input) {
  // The UI's commands count in this tick only, as a press does.
  const game::story::DialogueKeys asked = std::exchange(asked_, {});
  if (!box_.takesPresses(progress_.ticks)) {
    return;
  }
  switch (box_.waiting()) {
  case InterviewWaiting::Nothing:
    return;
  case InterviewWaiting::Line:
    if (box_.confirmLine(input, asked)) {
      progress_.state = progress_.next;
    }
    return;
  case InterviewWaiting::Selection:
    // The state machine goes on to the next state plus the row (nextState + choice).
    if (const auto row = box_.select(input, asked, names_, progress_.ticks)) {
      progress_.state = static_cast<std::uint8_t>(progress_.next + *row);
      core::logDebug("[port:story] newGameStateMachine (script_menu.c:1144): choice {} → state "
                     "{:#x}",
                     *row, progress_.state);
    }
    return;
  case InterviewWaiting::Naming:
    if (naming_.press(input)) {
      box_.wait(InterviewWaiting::Nothing);
      progress_.state = StoreName;
    }
    return;
  }
}

void InterviewScript::step() {
  if (box_.waiting() != InterviewWaiting::Nothing || progress_.endTick) {
    return;
  }
  if (rules_.interview && stepInterview(*rules_.interview, progress_, box_, names_)) {
    return;
  }
  // shop/script_menu.c: newGameStateMachine: a state shows a line and waits for it, or acts.
  const auto shown = std::ranges::find(LineStates, progress_.state, &LineState::state);
  if (shown == LineStates.end()) {
    act();
    return;
  }
  progress_.next = shown->next;
  if (shown->choices) {
    box_.ask(shown->line, names_, progress_.ticks);
  } else {
    box_.say(shown->line, names_, progress_.ticks);
  }
}

void InterviewScript::act() {
  std::uint8_t& state = progress_.state;
  switch (state) {
  case AnswerFirst:
  case AnswerSecond:
    // pstat 0xFE: the answer that picks the partner (main.c: main).
    names_.answer = static_cast<std::size_t>(state - AnswerFirst);
    names_.partnerSpecies = localization::tr(assets::speciesNameKey(
        rules_.partners.at(std::min(*names_.answer, rules_.partners.size() - 1))));
    core::logDebug("[port:story] newGameStateMachine (script_menu.c:1144): answer {} (pstat 0xFE)",
                   *names_.answer);
    state = AfterAnswer;
    break;
  case CloseForName:
    box_.close();
    state = OpenNaming;
    break;
  case OpenNaming:
    // initializeNamingBuffer: the box starts from the name so far (none yet for the partner).
    naming_.open(names_.target, names_.target == NameTarget::Tamer ? names_.tamer : names_.partner);
    box_.wait(InterviewWaiting::Naming);
    return;
  case StoreName:
    (names_.target == NameTarget::Tamer ? names_.tamer : names_.partner) = naming_.name();
    naming_.close();
    state = ConfirmName;
    break;
  case ConfirmName:
    progress_.next = names_.target == NameTarget::Tamer ? TamerNameAsked : PartnerNameAsked;
    box_.say(names_.target == NameTarget::Tamer ? NameRight : PartnerNameRight, names_,
             progress_.ticks);
    return;
  case NameThePartner:
    names_.target = NameTarget::Partner;
    names_.partner.clear();
    state = CloseForName;
    break;
  case NameTheTamerAgain:
  case NameThePartnerAgain:
    state = CloseForName;
    break;
  case Done:
    // The box closes and the scene fades out (main.c: newGameScene: fadeToBlack(0x28)).
    box_.close();
    progress_.endTick = progress_.ticks;
    // The American version starts the player's name empty (newGameStateMachine:
    // MAIN_D_80134600[7]).
    core::logDebug(
        "[port:story] newGameScene (main.c:3767): the questions are over; '{}' and '{}', "
        "answer {}; fadeToBlack({})",
        names_.tamer, names_.partner, names_.answer.value_or(0), rules_.fadeOutFrames);
    return;
  default:
    core::logWarning("new game scene: no state {:#x}", state);
    state = Done;
    break;
  }
  step();
}

float InterviewScript::fadeLevel() const {
  const std::uint64_t ticks = progress_.ticks;
  if (progress_.endTick) {
    const std::uint64_t length = ticksOf(rules_, rules_.fadeOutFrames);
    return length == 0 ? 1.0F
                       : std::min(1.0F, static_cast<float>(ticks - *progress_.endTick) /
                                            static_cast<float>(length));
  }
  const std::uint64_t length = ticksOf(rules_, rules_.fadeInFrames);
  return length == 0 || ticks >= length
             ? 0.0F
             : 1.0F - (static_cast<float>(ticks) / static_cast<float>(length));
}

bool InterviewScript::finished() const {
  return progress_.endTick &&
         progress_.ticks - *progress_.endTick >= ticksOf(rules_, rules_.fadeOutFrames);
}

session::NewGameChoice InterviewScript::choice() const {
  if (progress_.partner && !progress_.partner->empty()) {
    return {
        .partner = *progress_.partner, .tamerName = names_.tamer, .partnerName = names_.partner};
  }
  const std::size_t answer = std::min(names_.answer.value_or(0), rules_.partners.size() - 1);
  return {.partner = rules_.partners.at(answer),
          .tamerName = names_.tamer,
          .partnerName = names_.partner};
}

void InterviewScript::close() {
  naming_.close();
  box_.close();
}

} // namespace dwe::app
