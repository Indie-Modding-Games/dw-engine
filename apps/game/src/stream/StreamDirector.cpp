#include "stream/StreamDirector.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <Platform.hpp>

#include <cmath>
#include <format>
#include <fstream>
#include <system_error>
#include <utility>

#include "common.hpp"

namespace dwe::app::stream {
namespace {

constexpr double OverlayWriteSeconds = 0.5;

std::string jsonText(std::string_view text) {
  std::string out{"\""};
  for (const char character : text) {
    switch (character) {
    case '"':
      out += "\\\"";
      break;
    case '\\':
      out += "\\\\";
      break;
    default:
      if (static_cast<unsigned char>(character) < 0x20) {
        out += std::format("\\u{:04x}", static_cast<unsigned>(character));
      } else {
        out += character;
      }
    }
  }
  return out + "\"";
}

std::string joined(const std::vector<std::string>& parts) {
  std::string out;
  for (const std::string& part : parts) {
    out += (out.empty() ? "" : "|") + part;
  }
  return out;
}

bool writeFile(const std::filesystem::path& path, std::string_view text) {
  const std::filesystem::path temporary = path.string() + ".part";
  {
    std::ofstream out{temporary, std::ios::binary | std::ios::trunc};
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!out) {
      return false;
    }
  }
  std::error_code error;
  std::filesystem::rename(temporary, path, error);
  return !error;
}

constexpr std::string_view OverlayPage = R"(<!doctype html>
<html>
<head>
<meta charset="utf-8">
<title>Stream effects</title>
<style>
  body { margin: 0; background: transparent; font: 600 22px/1.3 system-ui, sans-serif; color: #f4f6f8; }
  #box { display: inline-block; margin: 12px; padding: 10px 16px; border-radius: 10px;
         background: rgba(14, 20, 28, 0.82); min-width: 260px; }
  .row { display: flex; justify-content: space-between; gap: 18px; }
  .bar { height: 4px; background: #f2a93b; margin: 2px 0 6px; border-radius: 2px; }
  #time, #fired, #gifts { font-size: 16px; color: #b8c4d2; }
  #fired { color: #f2a93b; }
</style>
</head>
<body>
<div id="box">
  <div id="time"></div>
  <div id="choices"></div>
  <div id="fired"></div>
  <div id="gifts"></div>
</div>
<script>
async function refresh() {
  try {
    const state = await (await fetch("overlay.json?" + Date.now())).json();
    const total = state.choices.reduce((sum, choice) => sum + choice.votes, 0) || 1;
    document.getElementById("time").textContent = state.playing ? "Vote: " + state.seconds + " s" : "";
    document.getElementById("choices").innerHTML = state.choices.map((choice, index) =>
      `<div class="row"><span>${index + 1}. ${choice.name}</span><span>${choice.votes}</span></div>` +
      `<div class="bar" style="width:${Math.round(100 * choice.votes / total)}%"></div>`).join("");
    document.getElementById("fired").textContent = state.fired;
    document.getElementById("gifts").textContent = state.donations.map(gift => gift.viewer + " " + gift.amount).join(" · ");
    document.getElementById("box").style.display = state.enabled ? "inline-block" : "none";
  } catch (error) {}
}
setInterval(refresh, 1000);
refresh();
</script>
</body>
</html>
)";

// The name a vote's choice shows: its effect's, or its id when the catalog lost it.
std::string_view choiceName(const StreamRound& round, std::size_t index) {
  const StreamEffect* effect = round.catalog().find(round.choices().at(index));
  return effect != nullptr ? std::string_view{effect->name} : round.choices().at(index);
}

int wholeSecondsLeft(const StreamRound& round) {
  return static_cast<int>(std::ceil(std::max(round.secondsLeft(), 0.0)));
}

} // namespace

std::optional<std::filesystem::path> streamFolder() {
  auto data = platform::userDataFolder(UserDataOrganization, UserDataApplication);
  if (!data) {
    core::logWarning("stream: no folder for the stream files: {}", data.error().message);
    return std::nullopt;
  }
  return *data / StreamFolderName;
}

std::string_view overlayPage() {
  return OverlayPage;
}

std::string overlayJson(const StreamRound& round, std::string_view fired) {
  std::string choices;
  for (std::size_t index = 0; index < round.choices().size(); ++index) {
    choices += std::format("{}{{\"id\":{},\"name\":{},\"votes\":{}}}", index == 0 ? "" : ",",
                           jsonText(round.choices().at(index)), jsonText(choiceName(round, index)),
                           round.tallies().at(index));
  }
  std::string donations;
  for (const StreamDonation& donation : round.donations()) {
    donations += std::format("{}{{\"viewer\":{},\"amount\":{}}}", donations.empty() ? "" : ",",
                             jsonText(donation.viewer), donation.amount);
  }
  return std::format("{{\"enabled\":true,\"playing\":true,\"seconds\":{},\"choices\":[{}],"
                     "\"fired\":{},\"donations\":[{}]}}\n",
                     wholeSecondsLeft(round), choices, jsonText(fired), donations);
}

std::string overlayText(const StreamRound& round, std::string_view fired) {
  std::string out = std::format("Vote ({} s)\n", wholeSecondsLeft(round));
  for (std::size_t index = 0; index < round.choices().size(); ++index) {
    out +=
        std::format("{}. {}  {}\n", index + 1, choiceName(round, index), round.tallies().at(index));
  }
  if (!fired.empty()) {
    out += std::format("{}\n", fired);
  }
  return out;
}

StreamDirector::StreamDirector(std::optional<std::filesystem::path> folder)
    : folder_{std::move(folder)} {}

bool StreamDirector::start(const Frame& frame) {
  if (round_) {
    return true;
  }
  if (failed_ || !folder_) {
    return false;
  }
  const auto id = assets::AssetId::parse(StreamEffectsAsset);
  auto bytes = id ? frame.files.read(*id) : core::Result<std::vector<std::byte>>{};
  if (!id || !bytes) {
    core::logWarning("stream: {} cannot be read; the stream effects stay off", StreamEffectsAsset);
    failed_ = true;
    return false;
  }
  auto catalog = parseStreamCatalog(
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  std::error_code error;
  std::filesystem::create_directories(*folder_, error);
  if (!catalog || error) {
    core::logWarning("stream: {}", !catalog ? catalog.error().message : error.message());
    failed_ = true;
    return false;
  }
  if (!writeFile(*folder_ / StreamOverlayPage, OverlayPage)) {
    core::logWarning("stream: the overlay page cannot be written in {}", folder_->string());
  }
  const std::filesystem::path inbox = *folder_ / StreamInboxFile;
  if (!std::filesystem::exists(inbox, error)) {
    std::ofstream{inbox};
  }
  inbox_.emplace(inbox);
  round_.emplace(std::move(*catalog));
  core::logInfo("stream: effects on; the inbox is {}", inbox.string());
  return true;
}

void StreamDirector::stop(const Frame& frame) {
  if (!round_) {
    return;
  }
  if (frame.playing) {
    for (const Running& running : running_) {
      run(frame.scripts, running.undo);
    }
    running_.clear();
  }
  round_.reset();
  inbox_.reset();
  fired_.clear();
  frame.ui.hide(StreamNoticeDocument);
  if (folder_) {
    writeFile(*folder_ / StreamOverlayState, "{\"enabled\":false}\n");
    writeFile(*folder_ / StreamOverlayText, "");
  }
}

void StreamDirector::run(script::ScriptVm& scripts, const std::vector<std::string>& lines) {
  for (const std::string& line : lines) {
    if (!streamLineAllowed(line)) {
      continue;
    }
    if (auto ran = scripts.runString(line, "stream"); !ran) {
      core::logWarning("stream: {}: {}", line, ran.error().message);
    }
  }
}

void StreamDirector::fire(const Frame& frame, const StreamFired& fired) {
  const StreamEffect* effect = round_->catalog().find(fired.effect);
  if (effect == nullptr) {
    return;
  }
  run(frame.scripts, effect->lines);
  if (effect->seconds > 0 && !effect->undo.empty()) {
    running_.push_back({.undo = effect->undo, .left = static_cast<double>(effect->seconds)});
  }
  fired_ = fired.viewer.empty() ? fired.effect : fired.effect + "|" + fired.viewer;
  core::logInfo("stream: {} ({}{}{})", fired.effect, fired.reason, fired.viewer.empty() ? "" : ", ",
                fired.viewer);
}

void StreamDirector::publish(ui::Ui& ui) {
  ui.setSetting(StreamChoicesSetting, joined(round_->choices()));
  std::vector<std::string> tallies;
  for (const int tally : round_->tallies()) {
    tallies.push_back(std::to_string(tally));
  }
  ui.setSetting(StreamTalliesSetting, joined(tallies));
  ui.setSetting(StreamSecondsSetting, std::ceil(std::max(round_->secondsLeft(), 0.0)));
  ui.setSetting(StreamFiredSetting, fired_);
}

void StreamDirector::writeOverlay(bool force) {
  if (!folder_ || (!force && writeWait_ > 0.0)) {
    return;
  }
  writeWait_ = OverlayWriteSeconds;
  std::string fired = fired_;
  if (const auto bar = fired.find('|'); bar != std::string::npos) {
    const StreamEffect* effect = round_->catalog().find(fired.substr(0, bar));
    fired = std::format("{} ({})", effect != nullptr ? effect->name : fired.substr(0, bar),
                        fired.substr(bar + 1));
  } else if (const StreamEffect* effect = round_->catalog().find(fired)) {
    fired = effect->name;
  }
  writeFile(*folder_ / StreamOverlayState, overlayJson(*round_, fired));
  writeFile(*folder_ / StreamOverlayText, overlayText(*round_, fired));
}

void StreamDirector::update(const Frame& frame) {
  if (!frame.enabled) {
    stop(frame);
    return;
  }
  if (!start(frame)) {
    return;
  }
  writeWait_ -= frame.seconds;
  if (!frame.playing || frame.sharedWorld) {
    inbox_->poll();
    frame.ui.hide(StreamNoticeDocument);
    return;
  }
  if (frame.held) {
    frame.ui.hide(StreamNoticeDocument);
    return;
  }
  std::vector<StreamEvent> events = inbox_->poll();
  bool changed = !events.empty();
  for (const StreamFired& fired : round_->update(frame.seconds, events)) {
    fire(frame, fired);
    changed = true;
  }
  for (auto it = running_.begin(); it != running_.end();) {
    it->left -= frame.seconds;
    if (it->left <= 0.0) {
      run(frame.scripts, it->undo);
      it = running_.erase(it);
    } else {
      ++it;
    }
  }
  publish(frame.ui);
  if (!frame.ui.isVisible(StreamNoticeDocument)) {
    frame.ui.show(StreamNoticeDocument);
  }
  writeOverlay(changed);
}

} // namespace dwe::app::stream
