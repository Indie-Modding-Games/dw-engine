#include "ControlReplyFields.hpp"

#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>
#include <type_traits>

namespace dwe::app {

namespace {

// A number as JSON: the shortest text that reads back the same, 0 for what JSON cannot hold.
// Written with to_chars, as live writes a few hundred of them a call.
template <typename Number>
void appendNumber(std::string& out, Number value) {
  if constexpr (std::is_floating_point_v<Number>) {
    if (!std::isfinite(value)) {
      out += '0';
      return;
    }
  }
  std::array<char, 32> text{};
  const auto written = std::to_chars(text.data(), text.data() + text.size(), value);
  out.append(text.data(), written.ptr);
}

// {"x":..,"y":..,"z":..,"yaw":..}, the keys after the opening brace's (an NPC's id) given.
void appendPose(std::string& out, const ControlPose& pose) {
  out += R"("x":)";
  appendNumber(out, pose.x);
  out += R"(,"y":)";
  appendNumber(out, pose.y);
  out += R"(,"z":)";
  appendNumber(out, pose.z);
  out += R"(,"yaw":)";
  appendNumber(out, pose.yaw);
  out += '}';
}

void appendPose(std::string& out, const std::optional<ControlPose>& pose) {
  if (!pose) {
    out += "null";
    return;
  }
  out += '{';
  appendPose(out, *pose);
}

std::string optionalText(const std::optional<std::string>& text) {
  return text ? jsonString(*text) : std::string{"null"};
}

void appendPoses(std::string& out, const std::vector<ControlNpcPose>& poses) {
  for (std::size_t index = 0; index < poses.size(); ++index) {
    out += index == 0 ? R"({"id":)" : R"(,{"id":)";
    appendNumber(out, poses[index].id);
    out += ',';
    appendPose(out, poses[index].pose);
  }
}

void appendView(std::string& out, const std::optional<ControlView>& view) {
  if (!view) {
    out += "null";
    return;
  }
  out += R"({"x":)";
  appendNumber(out, view->x);
  out += R"(,"y":)";
  appendNumber(out, view->y);
  out += R"(,"w":)";
  appendNumber(out, view->width);
  out += R"(,"h":)";
  appendNumber(out, view->height);
  out += '}';
}

} // namespace

std::string namesJson(const std::vector<std::string>& names) {
  std::string out = "[";
  for (const std::string& name : names) {
    out += out.size() > 1 ? "," : "";
    out += jsonString(name);
  }
  out += ']';
  return out;
}

std::string statusFields(const ControlStatus& status, const ControlPace& pace,
                         const std::string& held) {
  std::string fields =
      std::format(R"(,"tick":{},"paused":{},"mode":{},"map":{},"held":{},"pending":{})", pace.ticks,
                  pace.paused, jsonString(status.mode), jsonString(status.map), held, pace.pending);
  if (status.textures) {
    fields += std::format(R"(,"textures":{})", *status.textures);
  }
  if (status.gpuBytes) {
    fields += std::format(R"(,"gpu_bytes":{})", *status.gpuBytes);
  }
  if (status.overlay) {
    fields += std::format(R"(,"overlay":{})", *status.overlay);
  }
  if (status.clients) {
    fields += std::format(R"(,"clients":{})", *status.clients);
  }
  fields += std::format(R"(,"preview":{})", optionalText(status.preview));
  return fields;
}

std::string liveFields(const ControlLive& live, const ControlPace& pace) {
  // About 80 bytes an NPC.
  constexpr std::size_t FixedBytes = 320;
  constexpr std::size_t NpcBytes = 80;
  std::string fields;
  fields.reserve(FixedBytes + (NpcBytes * live.npcs.size()));
  std::format_to(std::back_inserter(fields),
                 R"(,"tick":{},"paused":{},"mode":{},"map":{},"busy":{},"preview":{},"log":{},)",
                 pace.ticks, pace.paused, jsonString(live.mode), jsonString(live.map), live.busy,
                 optionalText(live.preview), live.log);
  fields += R"("player":)";
  appendPose(fields, live.player);
  fields += R"(,"partner":)";
  appendPose(fields, live.partner);
  fields += R"(,"npcs":[)";
  appendPoses(fields, live.npcs);
  fields += R"(],"players":[)";
  appendPoses(fields, live.players);
  fields += R"(],"view":)";
  appendView(fields, live.view);
  return fields;
}

std::string logTailFields(const ControlLogTail& tail) {
  std::string fields = std::format(R"(,"next":{},"entries":[)", tail.next);
  for (std::size_t index = 0; index < tail.entries.size(); ++index) {
    const ControlLogEntry& entry = tail.entries[index];
    std::format_to(std::back_inserter(fields), R"({}{{"seq":{},"level":{},"text":{}}})",
                   index == 0 ? "" : ",", entry.seq, entry.error ? R"("error")" : R"("warning")",
                   jsonString(entry.text));
  }
  fields += ']';
  return fields;
}

} // namespace dwe::app
