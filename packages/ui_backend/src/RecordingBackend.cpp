#include <RecordingBackend.hpp>

#include <algorithm>
#include <format>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

namespace dwe::ui_backend {
namespace {

RecordingBackend& self(dwe_ui_backend* backend) {
  return *reinterpret_cast<RecordingBackend*>(backend);
}

const RecordingBackend& self(const dwe_ui_backend* backend) {
  return *reinterpret_cast<const RecordingBackend*>(backend);
}

void note(dwe_ui_backend* backend, StepKind kind, std::uint32_t number = 0,
          std::string_view text = {}) {
  self(backend).record(
      {.kind = kind, .key = {}, .value = {}, .number = number, .text = std::string{text}});
}

std::string_view viewOf(const char* data, std::uint32_t length) {
  return data == nullptr ? std::string_view{} : std::string_view{data, length};
}

std::string_view viewOf(const char* text) {
  return text == nullptr ? std::string_view{} : std::string_view{text};
}

std::vector<StepField> keptFields(const dwe_ui_field* fields, std::uint32_t count) {
  std::vector<StepField> kept;
  if (fields != nullptr) {
    std::ranges::transform(std::span{fields, count}, std::back_inserter(kept),
                           [](const dwe_ui_field& field) {
                             return StepField{.key = field.key, .value = OwnedValue{field.value}};
                           });
  }
  return kept;
}

int create(const dwe_ui_host* host, const dwe_ui_create* /*config*/, dwe_ui_backend** out,
           char* error, std::uint32_t errorCap) {
  if (host == nullptr || host->game == nullptr) {
    writeError("the recording backend needs the host's contract table", error, errorCap);
    return 0;
  }
  *out = reinterpret_cast<dwe_ui_backend*>(std::make_unique<RecordingBackend>(*host).release());
  return 1;
}

void destroy(dwe_ui_backend* backend) {
  std::unique_ptr<RecordingBackend> owned{&self(backend)};
}

void setLook(dwe_ui_backend* backend, const dwe_ui_look* look) {
  note(backend, StepKind::Look, static_cast<std::uint32_t>(look->width),
       std::string_view{look->skin});
}

int event(dwe_ui_backend* /*backend*/, const dwe_ui_event* /*event*/) {
  return 0;
}

void tick(dwe_ui_backend* backend, const std::uint8_t* /*steps*/, std::uint32_t count,
          std::uint32_t /*device*/, double /*seconds*/) {
  note(backend, StepKind::Tick, count);
}

void settingsChanged(dwe_ui_backend* backend, const dwe_ui_key* keys, std::uint32_t count) {
  self(backend).settingsChanged({keys, count});
}

std::uint32_t fireEvent(dwe_ui_backend* backend, dwe_ui_key event, const dwe_ui_field* fields,
                        std::uint32_t count) {
  self(backend).record({.kind = StepKind::Event,
                        .key = event,
                        .value = {},
                        .number = count,
                        .text = {},
                        .fields = keptFields(fields, count)});
  return 0;
}

void update(dwe_ui_backend* backend, double /*seconds*/) {
  self(backend).update();
}

int drawList(dwe_ui_backend* /*backend*/, dwe_ui_draw_list* out) {
  *out = {.size = sizeof(dwe_ui_draw_list), .count = 0, .draws = nullptr};
  return 1;
}

int screenOpen(dwe_ui_backend* backend, std::uint32_t screen, int modal, const dwe_ui_field* args,
               std::uint32_t count) {
  self(backend).openScreen(screen, modal != 0, keptFields(args, count));
  return 1;
}

void screenClose(dwe_ui_backend* backend, std::uint32_t screen) {
  self(backend).closeScreen(screen);
}

int screenIsOpen(const dwe_ui_backend* backend, std::uint32_t screen) {
  return self(backend).screenOpen(screen) ? 1 : 0;
}

void setMenuScreen(dwe_ui_backend* backend, std::uint32_t screen) {
  note(backend, StepKind::MenuScreen, screen);
}

void setMenuShut(dwe_ui_backend* backend, int shut) {
  note(backend, StepKind::MenuShut, shut != 0 ? 1U : 0U);
}

int modal(const dwe_ui_backend* backend) {
  return self(backend).modal() ? 1 : 0;
}

void directionsFree(dwe_ui_backend* /*backend*/, int /*free*/) {}

std::uint32_t promptActions(const dwe_ui_backend* /*backend*/, std::uint8_t* /*out*/,
                            std::uint32_t /*cap*/) {
  return 0;
}

int editingField(const dwe_ui_backend* /*backend*/, dwe_ui_rect* /*out*/) {
  return 0;
}

void hudMinimap(dwe_ui_backend* backend, const dwe_ui_minimap_grid* grid, std::uint32_t /*name*/) {
  note(backend, StepKind::Minimap, static_cast<std::uint32_t>(grid->columns * grid->rows));
}

void hudMarkers(dwe_ui_backend* backend, const dwe_ui_marker* /*player*/,
                const dwe_ui_marker* /*partner*/, const dwe_ui_marker* /*enemies*/,
                std::uint32_t enemyCount, const dwe_ui_marker* /*items*/, std::uint32_t itemCount) {
  note(backend, StepKind::Markers, enemyCount + itemCount);
}

void hudMarks(dwe_ui_backend* backend, const dwe_ui_minimap_mark* /*marks*/, std::uint32_t count) {
  note(backend, StepKind::MinimapMarks, count);
}

std::uint32_t setImage(dwe_ui_backend* backend, const char* name, std::uint32_t length,
                       const dwe_ui_image* /*image*/) {
  note(backend, StepKind::Image, 0, viewOf(name, length));
  return 1;
}

void setSplit(dwe_ui_backend* backend, int enabled, std::uint32_t home, int /*touchFan*/) {
  note(backend, StepKind::Split, enabled != 0 ? home : 0U);
}

std::uint32_t skins(const dwe_ui_backend* /*backend*/, char* out, std::uint32_t cap) {
  constexpr std::string_view Only = "default";
  if (Only.size() <= cap) {
    std::ranges::copy(Only, out);
  }
  return static_cast<std::uint32_t>(Only.size());
}

int setSkin(dwe_ui_backend* backend, const char* id, std::uint32_t length) {
  note(backend, StepKind::Skin, 0, viewOf(id, length));
  return 1;
}

int useAddon(dwe_ui_backend* backend, const char* folder, std::uint32_t length, char* /*error*/,
             std::uint32_t /*cap*/) {
  note(backend, StepKind::Addon, 1, viewOf(folder, length));
  return 1;
}

void useDefault(dwe_ui_backend* backend) {
  note(backend, StepKind::Addon, 0);
}

// An entry's key by its kind and plain name in the host's contract; none without names.
std::optional<dwe_ui_key> keyNamed(const dwe_ui_host& host, std::uint8_t kind,
                                   std::string_view name) {
  if (host.contract == nullptr) {
    return std::nullopt;
  }
  for (const dwe_ui_entry_desc& desc :
       std::span{host.contract->entries, host.contract->entry_count}) {
    if (desc.kind == kind && name == desc.name) {
      return dwe_ui_key{.entry = desc.entry, .index = {0, 0, 0}};
    }
  }
  return std::nullopt;
}

int eval(dwe_ui_backend* backend, const char* screen, const char* fn, const char* arg, char* error,
         std::uint32_t cap) {
  const std::string why = self(backend).script(viewOf(screen), viewOf(fn), viewOf(arg));
  writeError(why, error, cap);
  return why.empty() ? 1 : 0;
}

constexpr dwe_ui_dev_api Dev{.size = sizeof(dwe_ui_dev_api),
                             .reload_changed = nullptr,
                             .element_rect = nullptr,
                             .drawn_rects = nullptr,
                             .text = nullptr,
                             .overflowing_texts = nullptr,
                             .eval = eval};

constexpr dwe_ui_frame_api Frame{.size = sizeof(dwe_ui_frame_api),
                                 .event = event,
                                 .tick = tick,
                                 .settings_changed = settingsChanged,
                                 .fire_event = fireEvent,
                                 .update = update,
                                 .draw_list = drawList,
                                 .captures_input = modal,
                                 .has_modal = modal,
                                 .directions_free = directionsFree,
                                 .prompt_actions = promptActions,
                                 .editing_field = editingField};

constexpr dwe_ui_screen_api Screens{.size = sizeof(dwe_ui_screen_api),
                                    .open = screenOpen,
                                    .close = screenClose,
                                    .is_open = screenIsOpen,
                                    .set_menu_screen = setMenuScreen,
                                    .set_menu_shut = setMenuShut};

constexpr dwe_ui_look_api Look{
    .size = sizeof(dwe_ui_look_api), .set_look = setLook, .skins = skins, .set_skin = setSkin};

constexpr dwe_ui_hud_api Hud{.size = sizeof(dwe_ui_hud_api),
                             .minimap = hudMinimap,
                             .markers = hudMarkers,
                             .set_image = setImage,
                             .set_split = setSplit,
                             .minimap_marks = hudMarks};

constexpr dwe_ui_addon_api Addons{
    .size = sizeof(dwe_ui_addon_api), .use = useAddon, .use_default = useDefault};

constexpr dwe_ui_backend_api Table{
    .size = sizeof(dwe_ui_backend_api),
    .info = {.size = sizeof(dwe_ui_backend_info),
             .abi = Abi,
             .name = "recording",
             .version = "1.0.0",
             .ui_api = {.minimum = {.major = 0, .minor = 0, .patch = 0},
                        .below = {.major = 1000, .minor = 0, .patch = 0}},
             .contract_hash = 0,
             .requires_caps = 0,
             .uses_caps = 0,
             .provides = DWE_UI_PROVIDES_SKINS | DWE_UI_PROVIDES_ADDONS | DWE_UI_PROVIDES_EVAL},
    .create = create,
    .destroy = destroy,
    .frame = &Frame,
    .screens = &Screens,
    .look = &Look,
    .hud = &Hud,
    .addons = &Addons,
    .dev = &Dev,
    .file_ready = nullptr,
    .extension = nullptr};

} // namespace

const dwe_ui_backend_api& RecordingBackend::api() {
  return Table;
}

RecordingBackend& RecordingBackend::of(dwe_ui_backend* backend) {
  return self(backend);
}

std::vector<Step> RecordingBackend::scenario() const {
  std::vector<Step> steps;
  std::ranges::copy_if(recorded_.log, std::back_inserter(steps), [](const Step& step) {
    switch (step.kind) {
    case StepKind::Tick:
    case StepKind::Setting:
    case StepKind::Event:
    case StepKind::Update:
    case StepKind::ScreenOpen:
    case StepKind::ScreenClose:
      return true;
    default:
      return false;
    }
  });
  return steps;
}

const OwnedValue* RecordingBackend::setting(const dwe_ui_key& key) const {
  const auto found = recorded_.settings.find(keyBits(key));
  return found == recorded_.settings.end() ? nullptr : &found->second;
}

void RecordingBackend::queueCommand(const dwe_ui_key& key, const OwnedValue& value,
                                    bool fromAddon) {
  recorded_.outgoing.push_back(
      {.kind = StepKind::Command, .key = key, .value = value, .fromAddon = fromAddon, .cue = 0});
}

void RecordingBackend::queueReport(const dwe_ui_key& key, const OwnedValue& value) {
  recorded_.outgoing.push_back(
      {.kind = StepKind::Report, .key = key, .value = value, .fromAddon = false, .cue = 0});
}

void RecordingBackend::queueCue(std::uint32_t cue) {
  recorded_.outgoing.push_back(
      {.kind = StepKind::Cue, .key = {}, .value = {}, .fromAddon = false, .cue = cue});
}

std::string RecordingBackend::script(std::string_view name, std::string_view action,
                                     std::string_view argument) {
  const bool report = action == "report";
  const std::optional<dwe_ui_key> key = keyNamed(
      *host_, report ? std::uint8_t{DWE_UI_K_REPORT} : std::uint8_t{DWE_UI_K_COMMAND}, name);
  if (!key) {
    return std::format("the contract has no {} {}", report ? "report" : "command", name);
  }
  if (action == "echo") {
    const std::optional<dwe_ui_key> from = keyNamed(*host_, DWE_UI_K_SETTING, argument);
    const OwnedValue* value = from ? setting(*from) : nullptr;
    queueCommand(*key, value != nullptr ? *value : OwnedValue{});
    return {};
  }
  if (action != "command" && !report) {
    return std::format("the recording backend runs command, echo and report, not {}", action);
  }
  const OwnedValue value{textValue(argument)};
  if (report) {
    queueReport(*key, value);
  } else {
    queueCommand(*key, value);
  }
  return {};
}

void RecordingBackend::settingsChanged(std::span<const dwe_ui_key> keys) {
  for (const dwe_ui_key& key : keys) {
    dwe_ui_value answer = noValue();
    const bool published = host_->game->setting(host_->user, key, &answer) != 0;
    OwnedValue value{published ? answer : noValue()};
    recorded_.settings.insert_or_assign(keyBits(key), value);
    record({.kind = StepKind::Setting, .key = key, .value = value, .number = 0, .text = {}});
  }
}

void RecordingBackend::update() {
  const dwe_ui_host_contract& game = *host_->game;
  for (const Outgoing& out : std::exchange(recorded_.outgoing, {})) {
    if (out.kind == StepKind::Command) {
      std::ignore = game.command(host_->user, out.key, &out.value.get(), out.fromAddon ? 1 : 0);
    } else if (out.kind == StepKind::Report) {
      std::ignore = game.report(host_->user, out.key, &out.value.get());
    } else if (game.cue != nullptr) {
      game.cue(host_->user, out.cue);
    }
    record({.kind = out.kind, .key = out.key, .value = out.value, .number = out.cue, .text = {}});
  }
  ++recorded_.updates;
  record({.kind = StepKind::Update, .key = {}, .value = {}, .number = 0, .text = {}});
}

void RecordingBackend::openScreen(std::uint32_t screen, bool modal,
                                  std::vector<StepField> arguments) {
  recorded_.open.insert(screen);
  if (modal) {
    recorded_.modal.insert(screen);
  }
  record({.kind = StepKind::ScreenOpen,
          .key = {},
          .value = OwnedValue{boolValue(modal)},
          .number = screen,
          .text = {},
          .fields = std::move(arguments)});
}

void RecordingBackend::closeScreen(std::uint32_t screen) {
  recorded_.open.erase(screen);
  recorded_.modal.erase(screen);
  record({.kind = StepKind::ScreenClose, .key = {}, .value = {}, .number = screen, .text = {}});
}

} // namespace dwe::ui_backend

extern "C" int dwe_ui_backend_entry_recording(std::uint32_t hostAbi, const dwe_ui_host* /*host*/,
                                              const dwe_ui_backend_api** out, char* error,
                                              std::uint32_t errorCap) {
  if ((hostAbi >> 16U) != DWE_UI_ABI_MAJOR) {
    dwe::ui_backend::writeError("the recording backend speaks ABI 1", error, errorCap);
    return 1;
  }
  *out = &dwe::ui_backend::RecordingBackend::api();
  return 0;
}
