#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <ScriptVm.hpp>
#include <SessionAudio.hpp>
#include <SessionMessages.hpp>
#include <StoryScripts.hpp>

#include <memory>
#include <utility>

namespace dwe::session {
namespace {

bool sameFlow(const game::story::StoryFlowRules& a, const game::story::StoryFlowRules& b) {
  return a.frozenVariable == b.frozenVariable && a.frozenValue == b.frozenValue &&
         a.talkFacingTrigger == b.talkFacingTrigger && a.showNameVariable == b.showNameVariable &&
         a.showNameByEvent == b.showNameByEvent && a.showNameAlways == b.showNameAlways &&
         a.showNameNever == b.showNameNever;
}

} // namespace

StoryScripts::StoryScripts() : ports_{runner_} {}

StoryScripts::~StoryScripts() = default;

core::Result<void> StoryScripts::build(const assets::VirtualFileSystem& files,
                                       game::story::StoryState& state,
                                       const StorySectionRules& story,
                                       const game::story::DialogueRules& dialogue) {
  core::logDebug("[port:story] initializeScripts (script_interp.c:2190): the game's script VM, "
                 "ticks_per_frame {}, variable_max {}",
                 story.ticksPerFrame, story.rules.variableMax);
  auto vm = script::ScriptVm::create();
  if (!vm) {
    return std::unexpected{vm.error()};
  }
  vm_ = std::move(*vm);
  statePort_ = std::make_unique<StoryStateLink>(state);
  ports_.roaming.follow(story.roamingRares);
  orders_ = std::make_unique<game::story::StoryOrders>(*statePort_, ports_.random, story.rules,
                                                       &ports_.roaming);
  host_ = std::make_unique<StoryLuaHost>(*vm_, files);
  if (auto published = host_->publishApi(*statePort_, *orders_, ports_.sound); !published) {
    return core::fail(messages::formatMessage(messages::StoryApiFailed, published.error().message));
  }
  dialogue_ = std::make_unique<StoryDialogue>(*statePort_, dialogue);
  return host_->publishDialogue(dialogue_->dialogue());
}

core::Result<void> StoryScripts::startRunner(const StorySectionRules& story,
                                             game::story::StoryFlowPorts ports) {
  ports.state = statePort_.get();
  auto runner =
      game::story::StoryRunner::create(*host_, story.ticksPerFrame, std::move(ports), story.flow);
  if (!runner) {
    return std::unexpected{runner.error()};
  }
  runner_.emplace(std::move(*runner));
  dialogue_->attach(*runner_);
  ticksPerFrame_ = story.ticksPerFrame;
  flow_ = story.flow;
  return {};
}

void StoryScripts::follow(const StorySectionRules& story,
                          const game::story::DialogueRules& dialogue,
                          game::story::StoryFlowPorts ports) {
  *orders_ = game::story::StoryOrders{*statePort_, ports_.random, story.rules, &ports_.roaming};
  ports_.roaming.follow(story.roamingRares);
  dialogue_->dialogue().setRules(dialogue);
  if (story.ticksPerFrame == ticksPerFrame_ && sameFlow(story.flow, flow_)) {
    return;
  }
  if (busy()) {
    core::logWarning("{}", messages::StoryRunnerKept);
    return;
  }
  if (auto started = startRunner(story, std::move(ports)); !started) {
    core::logWarning("{}", started.error().message);
  }
}

void StoryScripts::bind(GameSession& session) {
  ports_.bind(session);
  dialogue_->dialogue().bindSound(session.audio().sound());
}

} // namespace dwe::session
