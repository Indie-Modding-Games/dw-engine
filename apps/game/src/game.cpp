#include "game.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/character_model.hpp>
#include <dwe/assets/image.hpp>
#include <dwe/assets/texture.hpp>
#include <dwe/audio/output.hpp>
#include <dwe/content/game_content.hpp>
#include <dwe/core/fixed_step.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/log_ring.hpp>
#include <dwe/core/message.hpp>
#include <dwe/debug/debug_ui.hpp>
#include <dwe/game/partner/field_animation.hpp>
#include <dwe/game/save/save_file.hpp>
#include <dwe/game/save/settings.hpp>
#include <dwe/game/save/slots.hpp>
#include <dwe/input/action_map.hpp>
#include <dwe/input/input_state.hpp>
#include <dwe/input/keys.hpp>
#include <dwe/input/touch/controls/fan_commands.hpp>
#include <dwe/input/touch/controls/menu_action_buttons.hpp>
#include <dwe/input/touch/controls/touch_controls.hpp>
#include <dwe/input/touch/controls/touch_pad.hpp>
#include <dwe/input/touch/ds/ds_format.hpp>
#include <dwe/input/touch/report_chord/report_chord.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/net/signal.hpp>
#include <dwe/platform/locale.hpp>
#include <dwe/platform/platform.hpp>
#include <dwe/platform/window.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/render/screen_fade.hpp>
#include <dwe/render/upscale_cache.hpp>
#include <dwe/rhi/device.hpp>
#include <dwe/rhi/gpu_diagnosis.hpp>
#include <dwe/rhi/system_check.hpp>
#include <dwe/screens/battle_view.hpp>
#include <dwe/screens/screen_settings.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/session/session_sound.hpp>
#include <dwe/ui/image_reference.hpp>
#include <dwe/ui/ui.hpp>
#include <dwe/ui/ui_addon.hpp>
#include <dwe/ui/ui_renderer.hpp>

#include <SDL3/SDL_events.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "android/device_sensors.hpp"
#include "android/haptics.hpp"
#include "android_bridge.hpp"
#include "app_flow.hpp"
#include "autotest.hpp"
#include "battle_speed.hpp"
#include "bug_report.hpp"
#include "bug_reporter.hpp"
#include "chibi_style.hpp"
#include "common.hpp"
#include "content_mount.hpp"
#include "control_log.hpp"
#include "control_socket.hpp"
#include "coop_battles.hpp"
#include "coop_duels.hpp"
#include "coop_events.hpp"
#include "coop_gameplay_bridge.hpp"
#include "coop_guest_return.hpp"
#include "coop_hud.hpp"
#include "coop_lead_battles.hpp"
#include "coop_roam.hpp"
#include "coop_screen.hpp"
#include "coop_snapshot.hpp"
#include "coop_sync.hpp"
#include "coop_trades.hpp"
#include "coop_training.hpp"
#include "coop_world.hpp"
#include "custom_images/custom_images.hpp"
#include "dev_assets_banner.hpp"
#include "dev_menu_screen.hpp"
#include "dev_tools.hpp"
#include "display_settings.hpp"
#include "field_scene.hpp"
#include "first_run/first_run.hpp"
#include "frame_stats.hpp"
#include "game_audio.hpp"
#include "graphics_options.hpp"
#include "gym_batch.hpp"
#include "hd_scenery_setting.hpp"
#include "language.hpp"
#include "launcher_choices/launcher_choices.hpp"
#include "map_debug_overlay.hpp"
#include "medal_figure.hpp"
#include "medal_sheet.hpp"
#include "menu_portraits.hpp"
#include "messages.hpp"
#include "minimap_setting.hpp"
#include "movie_screen.hpp"
#include "new_game_interview.hpp"
#include "new_game_scene_rules.hpp"
#include "online_coop_room.hpp"
#include "online_rooms.hpp"
#include "online_signal_directory.hpp"
#include "partner_menu.hpp"
#include "partner_portrait.hpp"
#include "pause_box.hpp"
#include "play_session.hpp"
#include "player_chart.hpp"
#include "player_commands.hpp"
#include "player_registry.hpp"
#include "remote_control.hpp"
#include "save_figure.hpp"
#include "save_indicator.hpp"
#include "screenshot.hpp"
#include "shared_pause.hpp"
#include "slow_frame_log.hpp"
#include "software_mode.hpp"
#include "state_trace.hpp"
#include "text_font_setting.hpp"
#include "title_options.hpp"
#include "title_screen.hpp"
#include "touch/finger_events.hpp"
#include "touch/touch_controls_drawer.hpp"
#include "ui_addon_setting.hpp"
#include "ui_skin_setting.hpp"
#include "user_settings.hpp"
#include "versus_screen.hpp"
#include "volume_setting.hpp"
#include "walk_control.hpp"

namespace dwe::app {

using input::touch::DsLayout;
using input::touch::ReportChord;
using input::touch::TouchAction;
using input::touch::TouchControls;

namespace {

// What the scenes play on the player and the partner, for the others' views; a battle draws its
// fighters itself (coop_battles.hpp).
CoopSceneClips sceneClipsOf(PlaySession& play, bool fighting) {
  if (fighting) {
    return {};
  }
  return {.player = play.scene().playerHeldClip(), .partner = play.scene().partnerSceneClip()};
}

// The launcher reads this log line (docs/architecture/graphics-diagnosis.md).
void logDiagnosis(std::optional<rhi::StartFailure> failure) {
  const rhi::SystemFacts facts = rhi::gatherSystemFacts(std::move(failure));
  core::logInfo("{}{}", rhi::DiagnosisLogPrefix, rhi::diagnosisJson(facts, rhi::diagnose(facts)));
}

// The launcher's first reason, else in the compatible mode the game's own diagnosis.
std::optional<NoticeReason> noticeReason(bool compatible) {
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once at start; nothing sets it.
  if (const char* passed = std::getenv(GraphicsReasonVariable.data()); passed != nullptr) {
    return parseNoticeReason(passed);
  }
  if (!compatible) {
    return std::nullopt;
  }
  const rhi::Diagnosis diagnosis = rhi::diagnose(rhi::gatherSystemFacts());
  const auto found = std::ranges::find_if(diagnosis.reasons, [](const rhi::Reason& reason) {
    return reason.severity != rhi::Severity::Info;
  });
  if (found == diagnosis.reasons.end()) {
    return std::nullopt;
  }
  return NoticeReason{.code = found->code, .params = found->params};
}

void showGraphicsNotice(ui::Ui& ui, bool compatible, const std::optional<NoticeReason>& reason) {
  ui.setSetting(NoticeKindSetting, std::string{compatible ? "compatible" : "software"});
  ui.setSetting(NoticeReasonSetting, reason ? reason->code : std::string{});
  for (const std::string_view key : NoticeParams) {
    ui.setSetting(std::format("software_notice.{}", key),
                  std::string{reason ? reason->param(key) : std::string_view{}});
  }
  ui.show(SoftwareNoticeDocument);
}

core::Result<game::save::SaveFile> readSaveSlot(const assets::VirtualFileSystem& files,
                                                const Options& options, game::save::SlotId slot,
                                                bool backup) {
  auto storage = saveStorageFor(options, true);
  if (!storage)
    return core::fail("save storage is not available");
  auto settings = game::save::loadSaveSettings(files);
  if (!settings)
    return std::unexpected{settings.error()};
  game::save::SaveSlots slots{*storage, *settings};
  return backup ? slots.loadBackup(slot) : slots.load(slot);
}

// Smaller changes of the map change's fade are not worth telling the UI.
constexpr double FadeEpsilon = 1e-4;

constexpr double CoopShutdownSeconds = 1.5;
constexpr double CoopSleepWaitSeconds = 8.0;

// Tells the HUD what the map change shows: how much the fade takes away and the key of the map name
// it shows, which the HUD writes in the player's language.
class MapChangeView {
public:
  explicit MapChangeView(ui::Ui& ui) : ui_(&ui) {
    ui_->setSetting(ScreenFadeSetting, fade_);
    ui_->setSetting(MapTitleKeySetting, titleKey_);
  }

  // Publishes the field's fade and map name key when they changed.
  void show(const FieldScene& scene, float fade) {
    showFade(fade);
    const auto named = scene.field().mapNameShown();
    showTitleKey(named ? scene.nameKeyOf(*named) : std::string{});
  }

private:
  void showFade(double fade) {
    if (std::abs(fade - fade_) > FadeEpsilon) {
      fade_ = fade;
      ui_->setSetting(ScreenFadeSetting, fade_);
    }
  }

  void showTitleKey(std::string titleKey) {
    if (titleKey != titleKey_) {
      titleKey_ = std::move(titleKey);
      ui_->setSetting(MapTitleKeySetting, titleKey_);
    }
  }

  ui::Ui* ui_;
  double fade_ = 0.0;
  std::string titleKey_;
};

std::string describe(const ui::UiValue& value) {
  if (const auto* flag = std::get_if<bool>(&value)) {
    return *flag ? "true" : "false";
  }
  if (const auto* number = std::get_if<double>(&value)) {
    return std::format("{}", *number);
  }
  if (const auto* text = std::get_if<std::string>(&value)) {
    return *text;
  }
  return "-";
}

// The menu's settings, published to the UI so its pages show the current state.
struct Settings {
  bool fullscreen = false;
  double uiScale = 1.0;
  bool vsync = true;
};

// Applies a command of the UI's documents and publishes the resulting state. Returns false for
// quit.
bool apply(const ui::UiCommand& command, ui::Ui& ui, platform::Window& window, rhi::Device& device,
           Settings& settings, DisplayChanger& display, LanguageChanger& language,
           TextFontChanger& textFont, UiSkinChanger& skin, MinimapChanger& minimap) {
  core::logInfo("game: command {} = {}", command.name, describe(command.value));
  if (command.name == "quit") {
    return false;
  }
  if (command.name == "open_menu") {
    ui.show(MenuDocument, true);
  } else if (command.name == LanguageCommand &&
             std::holds_alternative<std::string>(command.value)) {
    language.change(std::get<std::string>(command.value));
  } else if (command.name == MinimapSetting || command.name == LegacyMinimapVisibleSetting) {
    ui.setSetting(MinimapSetting, std::string{minimap.change(command.value)});
  } else if (command.name == MinimapSizeSetting) {
    ui.setSetting(MinimapSizeSetting, std::string{display.changeMinimapSize(command.value)});
  } else if (command.name == FullscreenSetting && std::holds_alternative<bool>(command.value)) {
    if (auto changed = window.setFullscreen(std::get<bool>(command.value)); changed) {
      settings.fullscreen = std::get<bool>(command.value);
      display.keepFullscreen(settings.fullscreen);
    } else {
      core::logWarning("game: {}", changed.error().message);
    }
    ui.setSetting(FullscreenSetting, settings.fullscreen);
  } else if (command.name == UiScaleSetting && std::holds_alternative<double>(command.value)) {
    ui.setScale(static_cast<float>(std::get<double>(command.value)));
    settings.uiScale = ui.scale();
    display.keepUiScale(ui.scale());
    ui.setSetting(UiScaleSetting, settings.uiScale);
  } else if (command.name == ui::TextFontSetting &&
             std::holds_alternative<std::string>(command.value)) {
    textFont.change(std::get<std::string>(command.value));
  } else if (command.name == ui::UiSkinSetting &&
             std::holds_alternative<std::string>(command.value)) {
    skin.change(std::get<std::string>(command.value));
  } else if (command.name == UiSkinPreviewCommand &&
             std::holds_alternative<std::string>(command.value)) {
    static_cast<void>(skin.preview(std::get<std::string>(command.value)));
  } else if (command.name == VsyncSetting && std::holds_alternative<bool>(command.value)) {
    // The swapchain is rebuilt with the new present mode before the next frame.
    settings.vsync = std::get<bool>(command.value);
    device.setVsync(settings.vsync);
    display.keepVsync(settings.vsync);
    core::logInfo("game: vsync {}", settings.vsync ? "on" : "off");
    ui.setSetting(VsyncSetting, settings.vsync);
  } else {
    core::logWarning("{}", core::formatMessage(messages::UiCommandUnhandled, command.name,
                                               describe(command.value)));
  }
  return true;
}

// Loads the default UI: the document of every screen its ui/addon.yaml names, under the screen's
// name (ui/dev_assets, which DevAssetsBanner loads itself, is not a screen).
core::Result<void> loadDocuments(ui::Ui& ui, const assets::VirtualFileSystem& files) {
  auto defaultUi = ui::readUiAddon(files, ui::DefaultUiFolder);
  if (!defaultUi) {
    return std::unexpected{defaultUi.error()};
  }
  for (const auto& [screen, document] : defaultUi->screens) {
    if (auto loaded = ui.loadDocument(screen, document); !loaded) {
      return loaded;
    }
  }
  // Warns about a skin's classes for a document the game does not load.
  static_cast<void>(ui.checkSkinDocuments());
  return {};
}

// The mouse on the ground (R2.2): a click walks to the point around walls (click-to-move), and
// holding the button walks towards the pointer for as long as it is held, like a stick, which also
// reaches exits at the edge of the screen that no click can point at.
class MouseSteering {
public:
  // Every move of the pointer, also those the UI takes: the UI keeps the first move after a resize
  // for itself, and a click there must still land where the pointer is, not where it was before.
  void pointerMoved(const platform::MouseMoved& moved) { pointer_ = {moved.x, moved.y}; }

  // Takes the button events the UI did not. `orders` says whether a press is a walk order now
  // (PlaySession::walksByPointer): a press while a textbox, a scene or a screen holds the player is
  // theirs (the confirm that closes a page), and neither walks to where it fell nor steers while
  // held, then or once they let go.
  void handle(const platform::Event& event, const FieldScene& scene, bool orders) {
    if (const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
        button != nullptr && button->button == platform::MouseButton::Left) {
      held_ = button->down && orders;
      heldTicks_ = 0;
      // The release keeps the press's target: a click is a press and a release in the same frame.
      if (button->down) {
        target_ = held_ ? scene.pickGround(pointer_) : std::nullopt;
      }
    }
  }

  // The click-to-move target set since the last call.
  std::optional<glm::vec3> take() { return std::exchange(target_, std::nullopt); }

  // Once per logic tick: while the button has been held for a moment, the direction towards the
  // pointer, as a stick (game::field::FieldInput).
  std::optional<glm::vec2> steer(const FieldScene& scene, glm::vec2 windowSize) {
    if (!held_ || ++heldTicks_ < HoldTicks) {
      return std::nullopt;
    }
    const auto ground = scene.pickGround(pointer_);
    if (!ground) {
      return std::nullopt;
    }
    const game::field::Field& field = scene.field();
    glm::vec3 toPointer = *ground - field.player().position;
    // At the edge of the window the player walks off that edge, even past the pointer: exits are
    // often there, under ground that the camera never shows.
    const float band = EdgeBand * std::min(windowSize.x, windowSize.y);
    const bool atEdge = pointer_.x < band || pointer_.y < band ||
                        pointer_.x > windowSize.x - band || pointer_.y > windowSize.y - band;
    if (const auto centre = scene.pickGround(windowSize * 0.5F); atEdge && centre) {
      toPointer = *ground - *centre;
    }
    const float length = std::hypot(toPointer.x, toPointer.z);
    if (length < DeadRadius) {
      return glm::vec2{0.0F};
    }
    const glm::vec3 forward = field.cameraForward();
    const glm::vec2 direction{toPointer.x / length, toPointer.z / length};
    return glm::vec2{glm::dot(direction, glm::vec2{-forward.z, forward.x}),
                     glm::dot(direction, glm::vec2{forward.x, forward.z})};
  }

  // A press taken by the UI (a click on the menu) must not leave the ground held.
  void release() {
    held_ = false;
    target_.reset();
  }

  // Whether a click that walks to `target` also presses confirm where the player stands: only near
  // him (on him, the machine or the character in front of him). A click farther away only walks,
  // or walking off a confirm cell (a save machine) would ask its question again with every click.
  static bool pressesInPlace(glm::vec3 target, glm::vec3 player) {
    return std::hypot(target.x - player.x, target.z - player.z) <= PressRadius;
  }

private:
  // Two cells of the collision grid.
  static constexpr float PressRadius = 200.0F;
  // A press longer than this (a quarter of a second) steers instead of only setting a target.
  static constexpr int HoldTicks = 15;
  // Closer to the pointer than this, the player stops instead of turning on the spot.
  static constexpr float DeadRadius = 30.0F;
  // The edge of the window, as a fraction of its smaller side.
  static constexpr float EdgeBand = 0.04F;

  glm::vec2 pointer_{0.0F};
  bool held_ = false;
  int heldTicks_ = 0;
  std::optional<glm::vec3> target_;
};

// Makes a catalog the one localization::tr reads while it lives, and clears it before the catalog
// goes.
class CatalogInUse {
public:
  explicit CatalogInUse(const localization::Catalog& texts) { localization::useCatalog(&texts); }
  CatalogInUse(const CatalogInUse&) = delete;
  CatalogInUse& operator=(const CatalogInUse&) = delete;
  CatalogInUse(CatalogInUse&&) = delete;
  CatalogInUse& operator=(CatalogInUse&&) = delete;
  ~CatalogInUse() { localization::useCatalog(nullptr); }
};

// The desktop's own pointer and keyboard; the gamepad is not among them, as an autotest's is a
// virtual one.
bool isPointerOrKeyEvent(const SDL_Event& event) {
  switch (event.type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
  case SDL_EVENT_TEXT_INPUT:
  case SDL_EVENT_MOUSE_MOTION:
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
  case SDL_EVENT_MOUSE_WHEEL:
    return true;
  default:
    return false;
  }
}

// Where main.c calls playMovie for each moment.
int movieCallSite(MovieMoment moment) {
  switch (moment) {
  case MovieMoment::Boot:
    return 3427;
  case MovieMoment::NewGame:
    return 3442;
  case MovieMoment::ClearedLoad:
    return 3476;
  case MovieMoment::Ending:
    return 3527;
  }
  return 0;
}

bool isPointerOrKey(const platform::Event& event) {
  return std::holds_alternative<platform::KeyChanged>(event) ||
         std::holds_alternative<platform::MouseMoved>(event) ||
         std::holds_alternative<platform::MouseButtonChanged>(event) ||
         std::holds_alternative<platform::MouseWheelMoved>(event);
}

// A route's load_save: the save copied as slot_01 into a folder of its own, which the run uses as
// its saves folder, so the run loads it as any slot and never writes next to the original.
core::Result<std::filesystem::path> stageRouteSave(const std::filesystem::path& save) {
  const std::filesystem::path folder =
      std::filesystem::temp_directory_path() /
      std::format("dwe-route-save-{}", std::chrono::steady_clock::now().time_since_epoch().count());
  std::error_code error;
  std::filesystem::create_directories(folder, error);
  if (!error) {
    std::filesystem::copy_file(
        save, folder / game::save::slotFileName({.kind = game::save::SlotKind::Manual, .index = 1}),
        std::filesystem::copy_options::overwrite_existing, error);
  }
  if (error) {
    return core::fail(std::format("load_save {}: {}", save.string(), error.message()));
  }
  return folder;
}

// Ends the process once the game is torn down when the sound device's open is still stuck (a sound
// server that never answered): SDL_Quit would wait for that thread forever, and so would the
// process's exit, so the platform is never shut down and the process ends at once with its code.
class StuckAudioExit {
public:
  explicit StuckAudioExit(const int& exitCode) : exitCode_{&exitCode} {}
  StuckAudioExit(const StuckAudioExit&) = delete;
  StuckAudioExit& operator=(const StuckAudioExit&) = delete;
  StuckAudioExit(StuckAudioExit&&) = delete;
  StuckAudioExit& operator=(StuckAudioExit&&) = delete;
  ~StuckAudioExit() {
    if (!audio::deviceOpenStuck()) {
      return;
    }
    core::logWarning("{}", messages::AudioStuckAtExit);
    std::fflush(stdout);
    std::fflush(stderr);
    std::_Exit(*exitCode_);
  }

private:
  const int* exitCode_;
};

// Where a frame's time went, in the order the loop runs them; the slow frame's line names them.
class FramePhases {
public:
  enum Phase : std::uint8_t { Ticks, Update, Ui, Render, Count };

  void start(double now) {
    last_ = now;
    seconds_.fill(0.0);
  }
  void mark(Phase phase, double now) {
    seconds_.at(phase) = now - last_;
    last_ = now;
  }
  [[nodiscard]] double seconds(Phase phase) const { return seconds_.at(phase); }
  [[nodiscard]] std::string text() const {
    return std::format("ticks {:.1f} ms, update {:.1f} ms, ui {:.1f} ms, render {:.1f} ms",
                       seconds_.at(Ticks) * 1000.0, seconds_.at(Update) * 1000.0,
                       seconds_.at(Ui) * 1000.0, seconds_.at(Render) * 1000.0);
  }

private:
  double last_ = 0.0;
  std::array<double, Count> seconds_{};
};

} // namespace

int runGame(const Options& requested) {
  // The log's last lines, for the bug reports.
  const std::shared_ptr<core::LogRing> logTail = core::keepLogTail(ReportLogLines);
  Options options = requested;
  auto platform = platform::Platform::create();
  if (!platform) {
    core::logError("{}", platform.error().message);
    return EXIT_FAILURE;
  }
  // The process's exit code, for StuckAudioExit; the error returns leave it a failure.
  int exitCode = EXIT_FAILURE;
  // Before the platform shuts SDL down: a sound device open that never returned would make it wait
  // forever.
  const StuckAudioExit stuckAudioExit{exitCode};
  audio::Audio sound = openGameAudio();
  // The saves folder a route's load_save made, removed when the run ends.
  std::optional<std::filesystem::path> routeSaves;
  // After the platform, so its virtual gamepad is unplugged before the platform goes.
  std::unique_ptr<Autotest> autotest;
  if (options.autotest) {
    auto loaded = Autotest::load(*options.autotest, options.shots, options.skipSteps);
    if (!loaded) {
      core::logError("autotest: {}", loaded.error().message);
      return EXIT_FAILURE;
    }
    autotest = std::move(*loaded);
    // Like the opening's questions and the movies, the opening's chain is left out of an
    // autotest: its routes start on a free field, unless one says new_game: original
    // (--new-game-chain still wins).
    if (!options.newGameChain) {
      options.newGameChain = autotest->newGameChain().value_or(session::NewGameChain::Seeded);
    }
    if (const auto& save = autotest->loadSave()) {
      auto staged = stageRouteSave(*save);
      if (!staged) {
        core::logError("autotest: {}", staged.error().message);
        return EXIT_FAILURE;
      }
      core::logInfo("autotest: loading {}", save->string());
      routeSaves = *staged;
      options.saves = *staged;
      options.load = game::save::SlotId{.kind = game::save::SlotKind::Manual, .index = 1};
      options.newGame = false;
    }
  }
  std::optional<StateTrace> trace;
  if (options.trace) {
    auto opened = StateTrace::open(*options.trace);
    if (!opened) {
      core::logError("trace: {}", opened.error().message);
      return EXIT_FAILURE;
    }
    trace = std::move(*opened);
  }
  // The debug control channel (remote_control.hpp); nothing of it exists without --control.
  std::unique_ptr<ControlSocket> controlSocket;
  // The warnings and errors its log_tail gives, kept from here on.
  std::shared_ptr<ControlLog> controlLog;
  if (options.control) {
    controlLog = keepControlLog();
    auto opened = ControlSocket::open(*options.control);
    if (!opened) {
      core::logError("{}", opened.error().message);
      return EXIT_FAILURE;
    }
    controlSocket = std::move(*opened);
  }
  // The saves folder the control channel's last load made, removed when the game ends.
  struct StagedSaves {
    std::optional<std::filesystem::path> folder;
    StagedSaves() = default;
    StagedSaves(const StagedSaves&) = delete;
    StagedSaves& operator=(const StagedSaves&) = delete;
    StagedSaves(StagedSaves&&) = delete;
    StagedSaves& operator=(StagedSaves&&) = delete;
    ~StagedSaves() {
      if (folder) {
        std::error_code ignored;
        std::filesystem::remove_all(*folder, ignored);
      }
    }
  } controlSaves;
  // An autotest neither reads nor writes the player's settings: its language is --lang or the
  // system's. Nor does a game driven by the control channel, which a tool starts next to the
  // player's own.
  const std::optional<std::filesystem::path> settingsFile =
      autotest || options.control ? std::nullopt : userSettingsFile();
  UserSettings userSettings = settingsFile ? loadUserSettings(*settingsFile) : UserSettings{};
  if (std::error_code missing; settingsFile && std::filesystem::exists(*settingsFile, missing) &&
                               migrateDevOptions(userSettings)) {
    saveUserSettings(*settingsFile, userSettings);
  }
  // Read before the window opens: its mode, vsync and the UI's scale are the player's from the
  // first frame (display_settings.hpp).
  const DisplayStart display = startDisplay(options.fullscreen, options.vsync, userSettings);
  DisplayChanger displayChanger{userSettings, settingsFile};
  auto window =
      platform::Window::create({.title = "dwe", .width = options.width, .height = options.height});
  if (!window) {
    core::logError("{}", window.error().message);
    logDiagnosis(rhi::StartFailure{
        .stage = rhi::StartStage::Window, .result = 0, .message = window.error().message});
    return EXIT_FAILURE;
  }
  Settings settings{.fullscreen = false, .uiScale = 1.0, .vsync = display.vsync};
  if (display.fullscreen) {
    if (auto changed = window->setFullscreen(true); changed) {
      settings.fullscreen = true;
    } else {
      core::logWarning("game: {}", changed.error().message);
    }
  }
  // Kept under the user's data like the settings, so the second start skips most shader builds.
  std::filesystem::path pipelineCacheFile;
  if (settingsFile) {
    if (const auto data =
            platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)) {
      pipelineCacheFile = *data / "cache" / "pipelines.bin";
    }
  }
  auto device = rhi::Device::create(*window, {.validation = Validation,
                                              .vsync = display.vsync,
                                              .compatibleMode = options.compatibleMode,
                                              .forceVulkan13 = options.forceVulkan13,
                                              .pipelineCacheFile = pipelineCacheFile});
  if (!device) {
    core::logError("{}", device.error().message);
    logDiagnosis(rhi::lastStartFailure());
    return GraphicsStartExitCode;
  }
  core::logInfo("game: validation layer {}, vsync {}",
                validationState((*device)->validationEnabled()), display.vsync ? "on" : "off");
  // The first start asks for the player's disc and reads it before anything mounts the content
  // (first_run_screen.hpp).
  const bool launcherRun = launcherApplies(options, LauncherPlatform);
  if (launcherRun) {
    // Android: one app. The launcher (Tauri, the app's home Activity) decides between installing,
    // updating and playing and starts this Activity only to play; what the ImGui launcher did here
    // (first_run_screen.hpp) is the launcher's job now. Content that is missing, or of another
    // extractor version, sends the player back to it.
    if (needsFirstRun(options)) {
      core::logInfo("game: no usable content, back to the launcher");
      if (auto restarted = android::restartToLauncher(); !restarted) {
        core::logError("game: back to the launcher: {}", restarted.error().message);
        return EXIT_FAILURE;
      }
      exitCode = EXIT_SUCCESS;
      return exitCode;
    }
    // The player's own images (Settings > Images) are a mod of the user layer while they are on.
    if (const auto data =
            platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)) {
      if (const auto images = activeCustomImagesPack(*data)) {
        options.mods.push_back(*images);
        core::logInfo("game: custom images from {}", assets::pathText(*images));
      }
    }
    // The screen's refresh rate the player asked for in the launcher (the launcher asks again when
    // it changes it; this also covers an auto start).
    if (const int rate = refreshRateChoice(userSettings.refreshRate); rate != RefreshAuto) {
      if (auto asked = android::setPreferredRefreshRate(rate); !asked) {
        core::logWarning("game: refresh rate {}: {}", rate, asked.error().message);
      }
    }
  } else if (needsFirstRun(options)) {
    auto installed = runFirstRun(*platform, *window, **device, options.language);
    if (!installed) {
      core::logError("game: {}", installed.error().message);
      return EXIT_FAILURE;
    }
    if (!*installed) {
      core::logInfo("game: the first start ended without a disc");
      exitCode = EXIT_SUCCESS;
      return exitCode;
    }
    options.content = **installed;
  }
  auto debugUi = debug::DebugUi::create(*window, **device);
  if (!debugUi) {
    core::logError("{}", debugUi.error().message);
    return EXIT_FAILURE;
  }
  (*debugUi)->mountContent(options.content);
  auto renderer = render::Renderer::create(**device);
  if (!renderer) {
    core::logError("{}", renderer.error().message);
    return EXIT_FAILURE;
  }
  // Safe mode (docs/modding/ui-addons.md): --safe-ui, or Shift held as the game starts, keeps the
  // game's own UI and leaves the player's addons folder out.
  options.safeUi = options.safeUi || platform::shiftHeld();
  auto content = mountGameContent(options, !options.safeUi);
  if (!content) {
    core::logError("game: {}", content.error().message);
    return EXIT_FAILURE;
  }
  const assets::VirtualFileSystem& files = (*content)->files();
  if (options.tuning) {
    (*debugUi)->openTuning();
  }
  const std::vector<std::string> languages = localization::availableLanguages(files);
  auto language =
      startLanguage(languages, options.language, userSettings.language, platform::systemLanguage());
  if (!language) {
    core::logError("game: {}", language.error().message);
    return EXIT_FAILURE;
  }
  auto texts = localization::Catalog::load(files, *language);
  if (!texts) {
    core::logError("game: {}", texts.error().message);
    return EXIT_FAILURE;
  }
  const CatalogInUse catalogInUse{*texts};
  auto uiRenderer = ui::UiRenderer::create(**renderer);
  if (!uiRenderer) {
    core::logError("{}", uiRenderer.error().message);
    return EXIT_FAILURE;
  }
  // The enhanced graphics: the saved choices, with --graphics on top for this run only.
  GraphicsOptions startGraphics = startGraphicsOptions(userSettings);
  // The launcher's low-performance mode starts the run from the potato preset; --graphics still
  // overrides on top of it, and the player can change each option in the menus as usual.
  const rhi::GpuInfo gpu = rhi::deviceGpu(**device);
  const bool softwareMode =
      softwareModeActive(parseSoftwareMode(options.softwareMode).value_or(SoftwareMode::Auto),
                         gpu.kind == rhi::GpuKind::Software, autotest != nullptr);
  GraphicsKnobs automaticKnobs;
  std::optional<QualityTuner> qualityTuner;
  if (softwareMode) {
    // NOLINTNEXTLINE(concurrency-mt-unsafe): read once at start; nothing sets it.
    const char* lpThreads = std::getenv("LP_NUM_THREADS");
    const unsigned threads = softwareThreads(
        lpThreads != nullptr ? std::optional<std::string_view>{lpThreads} : std::nullopt,
        std::thread::hardware_concurrency());
    const int level = startQuality(threads);
    automaticKnobs = unchosenKnobs(userSettings);
    startGraphics = withQuality(startGraphics, level, automaticKnobs);
    startGraphics.autoQuality = userSettings.autoQuality.value_or(true);
    if (automaticKnobs.test(knobIndex(GraphicsKnob::Weather))) {
      userSettings.weatherDefault = qualityStep(level).weather;
    }
    qualityTuner.emplace(level, startGraphics.frameLimit > 0 ? startGraphics.frameLimit
                                                             : SoftwareFrameLimit);
    core::logInfo("game: software mode on {} ({} threads): quality {}, scale {}%, {} fps limit, "
                  "automatic quality {}",
                  gpu.name, threads, level, startGraphics.renderScale, startGraphics.frameLimit,
                  startGraphics.autoQuality ? "on" : "off");
  }
  // Weak cards (integrated, Compatible12) start unchosen options balanced, auto quality on.
  const bool compatiblePath = (*device)->vulkanPath() == rhi::VulkanPath::Compatible12;
  const bool weakGpu = !softwareMode && autotest == nullptr && !options.lowPerformance &&
                       (gpu.kind == rhi::GpuKind::Integrated || compatiblePath);
  std::optional<SlowFrameWatch> weakGpuWatch;
  std::string autoReason = softwareMode ? "software" : "";
  if (weakGpu) {
    automaticKnobs = unchosenKnobs(userSettings);
    automaticKnobs.reset(knobIndex(GraphicsKnob::FrameLimit));
    automaticKnobs.reset(knobIndex(GraphicsKnob::Weather));
    startGraphics = withPreset(startGraphics, GraphicsPreset::Balanced, automaticKnobs);
    startGraphics.autoQuality = userSettings.autoQuality.value_or(true);
    weakGpuWatch.emplace();
    autoReason = compatiblePath ? "compatible" : "integrated";
    core::logInfo("game: weak graphics card {} ({}): the options not chosen start balanced, "
                  "automatic quality {}",
                  gpu.name, autoReason, startGraphics.autoQuality ? "on" : "off");
  }
  if (options.lowPerformance) {
    const GraphicsOptions kept = startGraphics;
    startGraphics = potatoGraphicsOptions();
    startGraphics.renderScale = kept.renderScale;
    startGraphics.frameLimit = kept.frameLimit;
    startGraphics.autoQuality = kept.autoQuality;
    automaticKnobs &= GraphicsKnobs{}
                          .set(knobIndex(GraphicsKnob::RenderScale))
                          .set(knobIndex(GraphicsKnob::FrameLimit));
  }
  if (options.graphics) {
    startGraphics = withGraphicsFlag(startGraphics, *options.graphics).value_or(startGraphics);
  }
  // HD scenery's and the models' upscales, kept under the user's data like the settings (not by
  // autotests).
  std::optional<std::filesystem::path> upscaleFolder;
  if (settingsFile) {
    if (const auto data =
            platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication)) {
      upscaleFolder = *data / "cache" / "upscale";
    }
  }
  const auto upscaleCache = std::make_shared<const render::UpscaleCache>(upscaleFolder);
  // The menus' 3D figures take the models' texture filter and the cache before their first model.
  const auto prepareFigure = [&](render::ModelRenderer& models) {
    prepareModels(models, startGraphics, upscaleCache);
  };
  auto portrait = PartnerPortrait::create(**renderer);
  if (portrait) {
    prepareFigure((*portrait)->models());
    if (auto bound = (*uiRenderer)->bindTexture("runtime/partner-portrait", (*portrait)->texture());
        !bound) {
      core::logError("Status portrait: {}", bound.error().message);
      return EXIT_FAILURE;
    }
  } else {
    core::logWarning("Status portrait: {}", portrait.error().message);
  }
  const auto raiseId = assets::AssetId::parse("data/raise");
  auto portraitRaise = assets::loadRaiseTable(files, *raiseId);
  if (!portraitRaise)
    core::logWarning("Status portrait: {}", portraitRaise.error().message);
  std::string portraitSpecies;
  // The partner's animation names (models/partner.yaml): the same clip ids for every species.
  auto portraitClips = assets::loadCharacterModel(files, *assets::AssetId::parse("models/partner"));
  if (!portraitClips)
    core::logWarning("Status portrait: {}", portraitClips.error().message);
  auto playerPortrait = PartnerPortrait::create(**renderer);
  if (playerPortrait) {
    prepareFigure((*playerPortrait)->models());
    if (auto bound =
            (*uiRenderer)->bindTexture("runtime/player-portrait", (*playerPortrait)->texture());
        !bound) {
      core::logError("Player portrait: {}", bound.error().message);
      return EXIT_FAILURE;
    }
    if (const auto* placement = portraitRaise ? portraitRaise->find("boys") : nullptr; placement) {
      if (auto loaded = (*playerPortrait)->load(files, "boys", *placement); !loaded)
        core::logWarning("Player portrait: {}", loaded.error().message);
    } else {
      core::logWarning("Player portrait: missing tamer placement in raise table");
    }
  } else {
    core::logWarning("Player portrait: {}", playerPortrait.error().message);
  }
  // The save indicator's figure (save_indicator.hpp), from the player's content; without it the
  // indicator shows its text alone.
  auto saveFigure = SaveFigure::create(**renderer);
  if (saveFigure) {
    prepareFigure((*saveFigure)->models());
    if (auto bound =
            (*uiRenderer)->bindTexture(std::string{SaveFigureTexture}, (*saveFigure)->texture());
        !bound) {
      core::logError("Save figure: {}", bound.error().message);
      return EXIT_FAILURE;
    }
    if (auto loaded = (*saveFigure)->load(files); !loaded) {
      core::logWarning("Save figure: {}", loaded.error().message);
    }
  } else {
    core::logWarning("Save figure: {}", saveFigure.error().message);
  }
  // The medal that turns on the medals page (medal_figure.hpp); without it the page shows none.
  auto medalFigure = MedalFigure::create(**renderer);
  if (medalFigure) {
    prepareFigure((*medalFigure)->models());
    if (auto bound =
            (*uiRenderer)->bindTexture(std::string{MedalFigureTexture}, (*medalFigure)->texture());
        !bound) {
      core::logError("Medal figure: {}", bound.error().message);
      return EXIT_FAILURE;
    }
    if (auto loaded = (*medalFigure)->load(files); !loaded) {
      core::logWarning("Medal figure: {}", loaded.error().message);
    }
  } else {
    core::logWarning("Medal figure: {}", medalFigure.error().message);
  }
  // The map change's fade, subtracted from the scene before the UI is drawn (fade.c: renderFade).
  std::optional<render::ScreenFade> screenFade;
  if (auto fade = render::ScreenFade::create(**renderer)) {
    screenFade.emplace(std::move(*fade));
  } else {
    core::logError("{}", fade.error().message);
    return EXIT_FAILURE;
  }
  // A phone's or tablet's own buttons, drawn over the UI and read as a gamepad
  // (docs/modules/engine/input_touch.md); only on Android, and hidden while a real gamepad is
  // connected.
  TouchControls touchControls{android::hapticTick};
  std::optional<touch::TouchControlsDrawer> touchDrawer;
  // The DS format's panel ground and hinge, drawn under the UI (the menus open on the panel).
  std::optional<touch::TouchControlsDrawer> dsFrameDrawer;
  bool dsWasActive = false;
  std::optional<double> batteryCheckedAt;
  // A menu is open in the DS panel but the stick still walks the partner (the last frame's value).
  bool panelWalks = false;
  int lastShakes = android::deviceShakeCount();
  // Where the pointer (a finger too) last was, in window pixels.
  glm::vec2 lastPointer{0.0F};
  // The DigiBuddy home is up in the panel.
  bool homeShown = false;
  // The touch buttons' pictures, by the UI skin shown: the skin's own field menu icons (the disc's
  // for the original look), or the concept's (ui/touch) for a skin without them, in the order of
  // the pictures' names below.
  std::array<render::TextureId, 11> touchIconsConcept{};
  std::map<std::string, std::array<render::TextureId, 11>, std::less<>> touchIconSets;
  std::string touchIconsSkin;
#ifdef __ANDROID__
  // The player's size and opacity for the buttons (launcher_screen.hpp), read once: only the
  // launcher sets them.
  touchControls.setScale(static_cast<float>(touchScalePercent(userSettings.touchScale)) / 100.0F);
  touchControls.setOpacityScale(static_cast<float>(touchOpacityPercent(userSettings.touchOpacity)) /
                                100.0F);
  if (auto made = touch::TouchControlsDrawer::create(**renderer, touchControls)) {
    touchDrawer.emplace(std::move(*made));
    if (auto frame = touch::TouchControlsDrawer::create(**renderer, touchControls)) {
      dsFrameDrawer.emplace(std::move(*frame));
      dsFrameDrawer->setFrameOnly(true);
    }
    // The big button's pictures, from the game pack (ui/touch), in the order of TouchAction.
    std::array<render::TextureId, 11> icons{};
    bool loaded = true;
    const std::array<std::string_view, 11> names{
        "ui/touch/icon_praise", "ui/touch/icon_talk",   "ui/touch/icon_accept",
        "ui/touch/icon_fish",   "ui/touch/icon_scold",  "ui/touch/icon_sleep",
        "ui/touch/icon_items",  "ui/touch/icon_map",    "ui/touch/icon_back",
        "ui/touch/icon_player", "ui/touch/icon_partner"};
    const auto load = [&](std::string_view name) -> core::Result<render::TextureId> {
      const auto id = assets::AssetId::parse(name);
      if (!id) {
        return std::unexpected{id.error()};
      }
      auto bytes = files.read(*id);
      if (!bytes) {
        return std::unexpected{bytes.error()};
      }
      // A loose pack has the PNG; a cooked one has it as a KTX2 texture (dwx cook).
      if (auto image = assets::decodePng(*bytes)) {
        return (*renderer)->createTexture({image->width, image->height}, image->pixels);
      }
      auto texture = assets::decodeKtx2(*bytes, assets::TexelEncoding::Rgba8);
      if (!texture) {
        return std::unexpected{texture.error()};
      }
      return (*renderer)->createTexture({texture->width, texture->height}, texture->levels.front());
    };
    for (std::size_t i = 0; i < names.size(); ++i) {
      const auto texture = load(names[i]);
      if (!texture) {
        core::logWarning("Touch controls: icon {}: {}", names[i], texture.error().message);
        loaded = false;
        break;
      }
      icons[i] = *texture;
    }
    if (loaded) {
      touchIconsConcept = icons;
      // The pictures of each skin's field menu, cut from the sheet the skin draws them from: the
      // original's from the disc's FI_INFO (palette 12: item, player; 13: the partner, praise,
      // scold, sleep and fish), the pixel and devvago looks' from their own icon sheets. What a
      // skin has no picture for (talk, accept, back, map) stays the concept's.
      struct Cut {
        std::size_t icon;
        std::size_t palette;               // 0: the sheet is not paletted
        std::array<std::uint32_t, 4> rect; // x, y, width, height in the sheet's own pixels
      };
      const auto cutSet = [&](std::string_view sheetName, std::uint32_t sheetWidth,
                              std::span<const Cut> cuts, std::array<render::TextureId, 11>& into) {
        const auto asset = assets::AssetId::parse(sheetName);
        if (!asset) {
          return false;
        }
        into = icons;
        std::optional<std::size_t> loadedPalette;
        std::optional<ui::DrawnImage> sheet;
        for (const Cut& cut : cuts) {
          if (loadedPalette != cut.palette) {
            ui::ImageReference reference{.asset = *asset};
            if (cut.palette != 0) {
              reference.palette = cut.palette;
            }
            auto loaded = ui::loadDrawnImage(files, reference);
            if (!loaded) {
              return false;
            }
            sheet = std::move(*loaded);
            loadedPalette = cut.palette;
          }
          if (sheet->pixels.width < sheetWidth || sheet->pixels.width % sheetWidth != 0) {
            return false;
          }
          const std::uint32_t scale = sheet->pixels.width / sheetWidth;
          if (cut.rect[0] + cut.rect[2] > sheetWidth ||
              static_cast<std::uint64_t>(cut.rect[1] + cut.rect[3]) * scale >
                  sheet->pixels.height) {
            return false;
          }
          const std::uint32_t width = cut.rect[2] * scale;
          const std::uint32_t height = cut.rect[3] * scale;
          std::vector<std::byte> pixels(static_cast<std::size_t>(width) * height * 4);
          for (std::uint32_t y = 0; y < height; ++y) {
            const std::size_t from =
                ((static_cast<std::size_t>(cut.rect[1] * scale + y) * sheet->pixels.width) +
                 cut.rect[0] * scale) *
                4;
            std::copy_n(sheet->pixels.pixels.begin() + static_cast<std::ptrdiff_t>(from), width * 4,
                        pixels.begin() +
                            static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * width * 4));
          }
          const auto texture = (*renderer)->createTexture({width, height}, pixels);
          if (!texture) {
            return false;
          }
          into[cut.icon] = *texture;
        }
        return true;
      };
      constexpr std::array<Cut, 7> fromDisc{
          Cut{0, 13, {40, 20, 20, 20}}, Cut{3, 13, {80, 0, 20, 19}}, Cut{4, 13, {0, 40, 20, 20}},
          Cut{5, 13, {40, 40, 20, 20}}, Cut{6, 12, {0, 0, 20, 20}},  Cut{9, 12, {0, 20, 20, 20}},
          Cut{10, 13, {40, 0, 20, 20}}};
      // The concept's sheet: partner, item, player, praise, scold, settings, sleep, 128 pixels
      // each.
      constexpr std::array<Cut, 6> fromConcept{
          Cut{10, 0, {0, 0, 128, 128}},  Cut{6, 0, {128, 0, 128, 128}},
          Cut{9, 0, {256, 0, 128, 128}}, Cut{0, 0, {384, 0, 128, 128}},
          Cut{4, 0, {512, 0, 128, 128}}, Cut{5, 0, {768, 0, 128, 128}}};
      std::array<render::TextureId, 11> set{};
      if (cutSet("texture/etcdat/fi_info", 256, fromDisc, set)) {
        touchIconSets["original"] = set;
      } else {
        core::logWarning("Touch controls: the original's icons are not on the disc's images");
      }
      if (cutSet("ui/skins/pixel/assets/menu_icons", 896, fromConcept, set)) {
        touchIconSets["pixel"] = set;
      }
      if (cutSet("ui/skins/devvago/assets/menu_icons", 896, fromConcept, set)) {
        touchIconSets["devvago"] = set;
      }
      touchDrawer->setIcons(icons);
    }
  } else {
    core::logWarning("Touch controls: {}", made.error().message);
  }
#endif
  // The original's movies (docs/architecture/movies.md). None in an autotest, whose routes start
  // where they say, unless its route asks for them (movies: true).
  std::optional<MovieRules> movieRules;
  std::unique_ptr<MovieScreen> movies;
  if (!autotest || autotest->playsMovies()) {
    movieRules = loadMovieRules(files, options.ruleset);
    if (auto screen = MovieScreen::create(**renderer, sound); screen && movieRules) {
      movies = std::move(*screen);
    } else if (!screen) {
      core::logWarning("movies: {}", screen.error().message);
    }
  }
  // The new game's opening questions before its movie (main.c: newGameScene); none in an autotest,
  // as the movies, unless its route asks for them.
  const std::optional<NewGameSceneRules> newGameScene =
      autotest && !autotest->asksNewGameScene() ? std::nullopt
                                                : loadNewGameSceneRules(files, options.ruleset);
  // The opening plays the system sounds before any game exists (sound.c: playSound, bank 0).
  session::SessionSound openingSound{sound, files};
  const platform::PixelSize size = window->pixelSize();
  auto ui = ui::Ui::create({
      .files = &files,
      .renderer = uiRenderer->get(),
      .texts = &*texts,
      .width = size.width,
      .height = size.height,
      .scale = display.uiScale,
      .hotReload = options.tuning,
      .clock = [&platform] { return platform->nowSeconds(); },
      .scripts = {},
      // The current skin installs its own mouse cursor as the system pointer (so it stays on top of
      // every screen); a skin without a cursor returns the arrow to the system.
      .cursor =
          [&platform](std::optional<ui::UiCursor> cursor) {
            if (!cursor) {
              platform->clearColorCursor();
              return;
            }
            if (auto set = platform->setColorCursor(
                    std::span<const std::byte>{cursor->image.pixels},
                    static_cast<int>(cursor->image.width), static_cast<int>(cursor->image.height),
                    static_cast<int>(cursor->hotX), static_cast<int>(cursor->hotY));
                !set) {
              core::logWarning("skin cursor: {}", set.error().message);
            }
          },
  });
  if (!ui) {
    core::logError("{}", ui.error().message);
    return EXIT_FAILURE;
  }
  settings.uiScale = (*ui)->scale();
  // The hidden developer menu over the title (Ctrl+Shift+F9): its settings page only.
  DevMenuScreen titleDevMenu{**ui};
  DeveloperMenuChord devMenuChord;
  // The prologue's naming box hides its documents in its destructor: it must be destroyed
  // before the UI (locals go in reverse order).
  std::unique_ptr<NewGameInterview> interview;
  // The skin goes on before the documents load, so they are styled once.
  applyStartUiSkin(**ui, startUiSkin(options.uiSkin, userSettings.uiSkin));
  UiSkinChanger uiSkinChanger{**ui, userSettings, settingsFile};
  if (auto loaded = loadDocuments(**ui, files); !loaded) {
    core::logError("game: {}", loaded.error().message);
    return EXIT_FAILURE;
  }
  loadPlayerChart(**ui, files);
  loadPlayerMedalsAndCards(**ui, files);
  UiAddonChanger uiAddons{
      **ui, userSettings, settingsFile,
      withLeftOutArchives(ui::findUiAddons(files), (*content)->leftOutUiAddonArchives()),
      options.safeUi};
  uiAddons.start();
  LanguageChanger languageChanger{*texts, **ui, userSettings, settingsFile};
  MenuSounds menuSounds{sound, files};
  PauseBox pauseBox;
  (*ui)->setSetting(LanguageSetting, texts->language());
  // The original look's title screen asks for the language before the "Press Start" screen
  // (title.language_first; an addition, as a remaster's) until the player has chosen one; an
  // autotest only when its route asks.
  (*ui)->setSetting(LanguageFirstSetting,
                    autotest ? autotest->asksLanguageFirst()
                             : asksLanguage(options.language, userSettings.language));
  MinimapChanger minimapChanger{userSettings, settingsFile};
  GraphicsChanger graphics{userSettings, settingsFile, startGraphics};
  graphics.setAutomatic(automaticKnobs);
  if (weakGpu) {
    graphics.setAutomaticPreset(GraphicsPreset::Balanced);
  }
  (*ui)->setSetting(GraphicsModeSetting,
                    std::string{gpu.kind == rhi::GpuKind::Software ? "processor"
                                : compatiblePath                   ? "compatible"
                                                                   : "card"});
  (*ui)->setSetting(GraphicsGpuSetting, gpu.name);
  (*ui)->setSetting(GraphicsAutoReasonSetting, autoReason);
  (*ui)->setSetting(SoftwareModeSetting, softwareMode);
  const bool compatibleNotice = !softwareMode && autotest == nullptr &&
                                (*device)->vulkanPath() == rhi::VulkanPath::Compatible12;
  double softwareNoticeLeft = softwareMode || compatibleNotice ? SoftwareNoticeSeconds : 0.0;
  if (softwareMode || compatibleNotice) {
    showGraphicsNotice(**ui, compatibleNotice, noticeReason(compatibleNotice));
  }
  // Seconds to an early cache save, so the first field's pipelines survive a crash.
  double pipelineCacheSaveLeft = 15.0;
  FrameLimiter frameLimiter;
  double limiterWaited = 0.0;
  // The title's pictures, smoothed with the texture filter «upscaled», keep what the upscaler made
  // where the models' textures do.
  (*ui)->setUpscaleCache(upscaleCache);
  graphics.publish(**ui);
  // The music's and the effects' volumes: the saved steps, applied to the audio from the start.
  VolumeChanger volumes{userSettings, settingsFile, sound};
  volumes.publish(**ui);
  HdSceneryChanger hdScenery{userSettings, settingsFile};
  WalkControlChanger walkControl{userSettings, settingsFile};
  ChibiModeChanger chibiMode{userSettings, settingsFile};
  (*ui)->setSetting(ChibiStyleSetting, std::string{chibiModeName(chibiMode.mode())});
  // An autotest walks with the device of its route (it reads no settings file).
  if (autotest) {
    walkControl.use(autotest->walksWithMouse() ? WalkControl::Mouse : WalkControl::Keys, nullptr);
  }
  (*ui)->setSetting(WalkControlSetting, std::string{walkControlName(walkControl.control())});
  // Quick battles (battle_speed.hpp): the saved speed; an autotest reads none, so it fights at the
  // original's.
  BattleSpeedChanger battleSpeed{userSettings, settingsFile};
  (*ui)->setSetting(BattleSpeedSetting, std::string{battleSpeedName(battleSpeed.speed())});
  std::optional<bool> battleFastShown;
  // Batch training (gym_batch.hpp): the saved number of sessions; an autotest reads none, so it
  // trains one session a course, as the original.
  const auto gymSessions = [&userSettings] {
    return std::clamp(userSettings.gymSessions.value_or(GymSessionsMin), GymSessionsMin,
                      GymSessionsMax);
  };
  (*ui)->setSetting(GymSessionsSetting, static_cast<double>(gymSessions()));
  (*ui)->setSetting(DifficultySetting,
                    userSettings.difficulty.value_or(std::string{DifficultyNormal}));
  (*ui)->setSetting(ShopJobModeSetting,
                    userSettings.shopJobMode.value_or(std::string{ShopJobImproved}));
  (*ui)->setSetting(BattleSystemSetting, std::string{game::modes::DefaultBattle});
  (*ui)->setSetting(std::string{OptionsLockedPrefix} + std::string{BattleSystemSetting}, true);
  (*ui)->setSetting(CoopDifficultySetting,
                    std::string{coopLevelName(coopLevelOf(userSettings.coopDifficulty))});
  (*ui)->setSetting(RoamingRareChanceSetting,
                    std::string{roamingRareStep(userSettings.roamingRareChance)});
  (*ui)->setSetting(BattleStartStanceSetting, std::string{screens::stanceName(
                                                  startStanceOf(userSettings.battleStartStance))});
  (*ui)->setSetting(AutosaveSetting, userSettings.autosave.value_or(true));
  // The options only a game applies, for the title's options page (title_options.hpp).
  publishGameToggles(**ui, userSettings);
  (*ui)->setSetting(MinimapSetting, std::string{startMinimapMode(userSettings.minimap)});
  (*ui)->setSetting(MinimapSizeSetting, std::string{display.minimapSize});
  (*ui)->setSetting(WeatherSetting, userSettings.weather.value_or(userSettings.weatherDefault));
  (*ui)->setSetting(SeasonsSetting, userSettings.seasons.value_or(true));
  (*ui)->setSetting(HdScenerySetting, hdScenery.on());
  (*ui)->setSetting(FullscreenSetting, settings.fullscreen);
  (*ui)->setSetting(UiScaleSetting, settings.uiScale);
  (*ui)->setSetting(VsyncSetting, settings.vsync);
  (*ui)->setSetting(SaveIndicatorFigureSetting, saveFigure && (*saveFigure)->loaded());
  TextFontChanger textFontChanger{**ui, userSettings, settingsFile};
  if (const auto font = startTextFont(options.textFont, userSettings.textFont)) {
    (*ui)->setTextFont(*font);
  }
  (*ui)->setSetting(ui::TextFontSetting, std::string{ui::textFontName((*ui)->textFont())});
  MapChangeView mapChangeView{**ui};
  (*ui)->setMenuDocument(MenuDocument);
  if (options.devAssets) {
    if (auto shown = showDevAssetsBanner(**ui); !shown) {
      core::logError("game: {}", shown.error().message);
      return EXIT_FAILURE;
    }
  }
  loadUserGamepadMappings();

  input::InputState input{input::defaultActionMap()};
  // With the touch controls the prompts are theirs (or a gamepad's), never the keyboard's.
  input.setTouchScreen(touchDrawer.has_value());
  PlayerRegistry players;
  auto scripts = script::ScriptVm::create();
  if (!scripts) {
    core::logError("{}", scripts.error().message);
    return EXIT_FAILURE;
  }
  (*scripts)->bindInput(input);
  (*scripts)->bindTexts(*texts);
  // The console's text_font("original"|"modern"), the main menu's setting; applied between frames,
  // like a menu's command, so the UI never changes fonts while a frame draws it.
  std::optional<std::string> consoleTextFont;
  (*scripts)->bindCommand(ui::TextFontSetting, [&consoleTextFont](std::string_view name) {
    consoleTextFont = std::string{name};
  });
  // The console's and the routes' hd_scenery("on"|"off"), the options row's setting, applied
  // between frames in the same way.
  std::optional<bool> consoleHdScenery;
  (*scripts)->bindCommand(HdScenerySetting, [&consoleHdScenery](std::string_view value) {
    consoleHdScenery = value != "off";
  });
  // The console's and the routes' scenery_quality("smooth"|"upscaled"), antialiasing("on"|"off"),
  // texture_filter("nearest"|"smooth"|"upscaled"), render_scale("100"|"75"|"50") and
  // graphics_preset("performance"|"balanced"|"quality") (graphics_options.hpp), applied between
  // frames in the same way.
  std::vector<ui::UiCommand> consoleGraphics;
  for (const std::string_view name :
       {SceneryQualitySetting, TextureFilterSetting, RenderScaleSetting, GraphicsPresetSetting}) {
    (*scripts)->bindCommand(name, [&consoleGraphics, name](std::string_view value) {
      consoleGraphics.push_back({.name = std::string{name}, .value = std::string{value}});
    });
  }
  (*scripts)->bindCommand(AntialiasingSetting, [&consoleGraphics](std::string_view value) {
    consoleGraphics.push_back(
        {.name = std::string{AntialiasingSetting}, .value = ui::UiValue{value != "off"}});
  });
  // The console's and the routes' battle_speed("normal"|"key"|"fast"), the options row's setting
  // (battle_speed.hpp), applied between frames in the same way.
  std::optional<std::string> consoleBattleSpeed;
  (*scripts)->bindCommand(BattleSpeedSetting, [&consoleBattleSpeed](std::string_view value) {
    consoleBattleSpeed = std::string{value};
  });
  // The console's and the routes' ui_addon("<id>"), the options' UI addon row
  // (ui_addon_setting.hpp), applied between frames in the same way.
  std::optional<std::string> consoleUiAddon;
  (*scripts)->bindCommand(
      UiAddonSetting, [&consoleUiAddon](std::string_view id) { consoleUiAddon = std::string{id}; });
  // The console's and the routes' shop_job_mode("improved"|"original"), the options row's setting,
  // applied between frames in the same way.
  std::optional<std::string> consoleShopJobMode;
  (*scripts)->bindCommand(ShopJobModeSetting, [&consoleShopJobMode](std::string_view mode) {
    consoleShopJobMode = std::string{mode};
  });
  // The console's and routes' battle_system(), applied between frames like the options row.
  std::optional<std::string> consoleBattleSystem;
  (*scripts)->bindCommand(BattleSystemSetting, [&consoleBattleSystem](std::string_view name) {
    consoleBattleSystem = std::string{name};
  });
  // The console's ui_skin("<id>"), the menus' skin setting, applied between frames in the same way.
  std::optional<std::string> consoleUiSkin;
  (*scripts)->bindCommand(ui::UiSkinSetting, [&consoleUiSkin](std::string_view id) {
    consoleUiSkin = std::string{id};
  });

  // The field map's debug overlay (map_debug_overlay.hpp): F3 (debug_map_overlay), the console's
  // map_overlay("on"|"off"|"toggle") and the control channel's overlay turn it on and off.
  bool mapOverlay = false;
  debug::OverlayShapes mapOverlayShapes;
  const auto showMapOverlay = [&mapOverlay](std::optional<bool> on) {
    mapOverlay = on.value_or(!mapOverlay);
    core::logInfo("game: map overlay {}", mapOverlay ? "on" : "off");
    return mapOverlay;
  };
  (*scripts)->bindCommand(MapOverlayCommand, [showMapOverlay](std::string_view value) {
    showMapOverlay(value == "on"    ? std::optional<bool>{true}
                   : value == "off" ? std::optional<bool>{false}
                                    : std::nullopt);
  });
  // The co-op game's sync diagnostics (#359): the console's coop_sync("on"|"off"|"report"), a
  // developer tool like the console itself (F1), refused where the developer tools are off.
  CoopSync coopSync;
  (*scripts)->bindCommand(
      CoopSyncCommand, [&coopSync, &userSettings, tuning = options.tuning](std::string_view value) {
        if (!userSettings.devTools.value_or(DevToolsDefault) && !tuning) {
          core::logWarning("coop sync: the developer tools are off");
          return;
        }
        coopSync.ask(value);
      });
  std::optional<game::coop::PlayerId> coopFell;
  (*scripts)->bindCommand(CoopFellCommand, [&coopFell, &userSettings,
                                            tuning = options.tuning](std::string_view value) {
    if (!userSettings.devTools.value_or(DevToolsDefault) && !tuning) {
      core::logWarning("coop fell: the developer tools are off");
      return;
    }
    int player = -1;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), player);
    if (error != std::errc{} || end != value.data() + value.size() || player < 0 ||
        std::cmp_greater_equal(player, game::coop::MaxPlayers)) {
      core::logWarning("coop fell: \"{}\" names no player (0 to 3)", value);
      return;
    }
    coopFell = static_cast<game::coop::PlayerId>(player);
  });

  SessionCommands sessionCommands;
  sessionCommands.bind(**scripts);
  // The partner's status for the autotest's checks, refreshed every frame of a run.
  screens::ScreenSettings partnerStatus;

  const game::modes::ModeCatalog modeCatalog = game::modes::ModeCatalog::load(files);
  AppFlow<PlaySession> flow{[&](const PlayStart& start) {
    return PlaySession::create({.options = &options,
                                .keepsSaves = !autotest,
                                .files = &files,
                                .device = device->get(),
                                .renderer = renderer->get(),
                                .ui = ui->get(),
                                .sound = &sound,
                                .debugUi = debugUi->get(),
                                .userSettings = &userSettings,
                                .settingsFile = settingsFile,
                                .modes = &modeCatalog,
                                .upscaleCache = upscaleCache,
                                .returnsToLauncher = launcherRun},
                               start);
  }};
  TitleScreen title{files, options, !autotest, **ui, modeCatalog};
  // "Online versus" from the title's menu (versus_screen.hpp): no game behind it.
  VersusScreen versus{files, options, !autotest, **ui, renderer->get(), &sound};
  CoopScreen coop{files, options, **ui};
  // The online screens (online_rooms.hpp): the signaling server's public list and the co-op
  // connection; the sample rooms (--online-sample, or the developer tools' switch on the screen)
  // to look at them without a second machine. The online profile names this player to the others.
  OnlineRooms online = [&] {
    auto sampleDirectory = std::make_unique<SampleDirectory>();
    constexpr double SampleConnectSeconds = 1.2;
    auto sampleBackend =
        std::make_unique<SampleRoomBackend>(*sampleDirectory, SampleConnectSeconds);
    return OnlineRooms{OnlineRooms::Desc{
        .directory = std::make_unique<SignalRoomDirectory>(coopSignalServer(files, options),
                                                           net::openWebSocket, coop.compat()),
        .backend = std::make_unique<CoopRoomBackend>(coop),
        .sampleDirectory = std::move(sampleDirectory),
        .sampleBackend = std::move(sampleBackend),
        .sampleOffered = options.onlineSample || userSettings.devTools.value_or(DevToolsDefault),
        .codeLength = net::RoomCodeLength,
        .profile = OnlineProfile::fromSettings(userSettings,
                                               localization::tr(OnlineProfile::DefaultNameKey))}};
  }();
  // This player as the online rooms show it, and how they connect (the online profile).
  const auto applyOnlineProfile = [&] {
    coop.setPlayerName(online.profile().name());
    coop.setPlayerIcon(online.profile().icon());
    coop.setRelayOnly(online.profile().relayOnly());
    versus.setRelayOnly(online.profile().relayOnly());
  };
  applyOnlineProfile();
  if (userSettings.coopSeat) {
    if (auto ticket = parseSeatTicket(*userSettings.coopSeat)) {
      coop.restoreSeatTicket(std::move(*ticket));
    }
  }
  coop.setCoopDifficulty(coopDifficultyOf(coopLevelOf(userSettings.coopDifficulty)));
  coop.setOpenToJoin(userSettings.coopOpenToJoin.value_or(true));
  (*ui)->setSetting(CoopOpenToJoinSetting, userSettings.coopOpenToJoin.value_or(true));
  const game::coop::CoopRoam savedRoam = coopRoamOf(userSettings.coopRoam.value_or(std::string{}));
  coop.setCoopRoam(savedRoam);
  (*ui)->setSetting(CoopRoamSetting, std::string{coopRoamName(savedRoam)});
  if (options.onlineSample) {
    online.setSample(true, platform->nowSeconds());
  }
  // The co-op game's gameplay bridges, one per other player (#352): on the host one per guest in
  // play, by id; on a guest the one to the host. Each borrows its connection link (by generation).
  struct CoopPeer {
    game::coop::PlayerId id = game::coop::HostPlayerId;
    std::uint64_t link = 0;
    std::string name;
    std::string partner;
    // The host's: the registry's controller of this guest. A guest's: its own, of the host's.
    NetworkFieldController* controller = nullptr;
    std::unique_ptr<NetworkFieldController> ownController;
    std::unique_ptr<CoopGameplayBridge> bridge;
    // How the tag and the notices name this player.
    CoopPeerLabel label;
    // The game whose field refused this guest, so it is not tried again every frame.
    const PlaySession* attachFailed = nullptr;
  };
  std::vector<CoopPeer> coopPeers;
  // A guest's notice while its host is busy with a long load (the links stay alive meanwhile).
  CoopHostWait coopHostWait;
  // The bridge of what is shared with one other player at a time (the battles, #363): the host's
  // first guest's (the lowest id), or a guest's to the host.
  const auto coopBridge = [&]() -> CoopGameplayBridge* {
    return coopPeers.empty() ? nullptr : coopPeers.front().bridge.get();
  };
  // The links the co-op battles go through: every guest's on the host, the host's on a guest.
  const auto coopBattlePeers = [&] {
    std::vector<CoopBattles::Peer> peers;
    for (const CoopPeer& peer : coopPeers) {
      peers.push_back({.id = peer.id, .bridge = peer.bridge.get()});
    }
    return peers;
  };
  std::uint32_t coopWorldTick = 0;
  // The co-op game's shared world (coop_world.hpp): the host's authority over the session, or a
  // guest's side of it. Both go with the bridge.
  std::optional<CoopHostWorld> coopHostWorld;
  // Free roam (#450): the held seats' places while no guest is in (the world goes with the last).
  std::map<game::coop::PlayerId, game::coop::PlayerPose> coopSeatsKept;
  std::optional<CoopGuestWorld> coopGuestWorld;
  // Players that left while a battle ran: their bodies go once it ends.
  std::set<game::field::PlayerId> coopLeftBodies;
  // The co-op game's tag over the other player and its notices (coop_hud.hpp), and how the other
  // player is named while a gameplay bridge is up.
  CoopHud coopHud{**ui};
  // Co-op free roam (#450): where the others stand, for the HUD's list and the zone notices.
  CoopWhereabouts coopWhereabouts{[&](std::string_view mapId) {
    const PlaySession* play = flow.playing();
    return play != nullptr ? play->scene().nameKeyOf(mapId) : std::string{};
  }};
  // The battles while playing together (coop_battles.hpp).
  CoopBattles coopBattles{**ui};
  // Free roam (#450): the battles of a map the host is not on, run by its lead.
  CoopLeadBattles coopLeadBattles;
  // The item trades between the players (coop_trades.hpp).
  CoopTrades coopTrades{**ui};
  // The friendly duels between the players (coop_duels.hpp).
  CoopDuels coopDuels{**ui, coopBattles};
  // The world's clock and who trains (#365).
  CoopTraining coopTraining;
  CoopEvents coopEvents;
  bool coopSleepWaitShown = false;
  // The host's room went while the guest played: its game ends after this frame's ticks.
  bool coopHostLeft = false;
  // How a player of the session is named (the trades' document and notices): a player of a link
  // as its tag names it, any other by its name in the session, else "Guest {number}".
  const auto coopNamedLabelOf = [&](game::coop::PlayerId id) -> CoopPeerLabel {
    if (coop.isHost()) {
      const auto peer = std::ranges::find(coopPeers, id, &CoopPeer::id);
      if (peer != coopPeers.end()) {
        return peer->label;
      }
    } else if (id == game::coop::HostPlayerId && !coopPeers.empty()) {
      return coopPeers.front().label;
    }
    std::string name;
    if (coopHostWorld) {
      for (const game::coop::PlayerRecord& record : coopHostWorld->authority().players()) {
        if (record.id == id) {
          name = record.name;
        }
      }
    } else if (coopGuestWorld && coopGuestWorld->roster()) {
      for (const game::coop::RosterEntry& entry : coopGuestWorld->roster()->players) {
        if (entry.id == id) {
          name = entry.name;
        }
      }
    }
    if (!name.empty()) {
      return {.name = std::move(name), .key = {}, .number = 0};
    }
    if (id == game::coop::HostPlayerId) {
      return {.name = {}, .key = std::string{HostPlayerText}, .number = 0};
    }
    return {.name = {}, .key = std::string{GuestPlayerText}, .number = id};
  };
  const auto coopLabelOf = [&](game::coop::PlayerId id) {
    std::vector<std::string> names;
    if (coopHostWorld) {
      for (const game::coop::PlayerRecord& record : coopHostWorld->authority().players()) {
        names.push_back(record.name);
      }
    } else if (coopGuestWorld && coopGuestWorld->roster()) {
      for (const game::coop::RosterEntry& entry : coopGuestWorld->roster()->players) {
        names.push_back(entry.name);
      }
    }
    return distinctPeerLabel(coopNamedLabelOf(id), id, names);
  };
  CoopGuestHome guestHome;
  std::optional<game::save::SaveFile> guestSafeSave;
  double guestHomeCheckAt = 0.0;
  struct FieldNotice {
    std::string_view key;
    CoopPeerLabel peer;
  };
  std::optional<FieldNotice> fieldNotice;
  const auto bringGuestHome = [&](PlaySession& play, bool ending) {
    if (!play.coopGuest() || !guestHome.active()) {
      return;
    }
    // A trade under way may still swap or swap back: its bag is not safe to take until it closes.
    const bool trading = coopTrades.party() && (coopTrades.party()->state().has_value() ||
                                                coopTrades.party()->holdsBag());
    if (!trading) {
      if (auto now = play.coopGuestSave()) {
        guestSafeSave = std::move(*now);
      }
    }
    const double seconds = platform->nowSeconds();
    if (guestSafeSave &&
        (ending ? guestHome.changed(*guestSafeSave) : guestHome.due(*guestSafeSave, seconds))) {
      auto storage = saveStorageFor(options, true);
      auto settings = game::save::loadSaveSettings(files);
      core::Result<std::string> written = core::fail("save storage is not available");
      if (storage != nullptr && !settings) {
        written = std::unexpected{settings.error()};
      } else if (storage != nullptr) {
        written = guestHome.bringHome(
            *storage, *settings, *guestSafeSave,
            std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()), seconds);
      }
      if (written) {
        coop.keepBrought(std::move(*written));
        if (ending) {
          coopHud.noticeNext(CoopWentHomeText, coopPeerLabel(false, guestHome.host()));
        }
      } else {
        guestHome.failed(seconds);
        core::logWarning("coop: the partner and the bag could not go home: {}",
                         written.error().message);
        if (ending) {
          coopHud.noticeNext(CoopHomeFailedText);
        }
      }
    }
    if (ending) {
      guestHome.end();
      guestSafeSave.reset();
    }
  };
  flow.setBeforeEnd([&](PlaySession& play) { bringGuestHome(play, true); });
  // A new game asks its rules (an addition); an autotest only when its route asks.
  title.setAsksRules(autotest == nullptr || autotest->asksNewGameRules());
  title.setAsksRandomizer(autotest == nullptr || autotest->asksNewGameRandomizer());
  title.setClipboard([] { return platform::Window::clipboardText(); });
  // A boot asks the UI skin after the language box (an addition) until the player has chosen one;
  // an autotest only when its route asks, and a run with no settings to keep it in (the control
  // channel's) never.
  title.setAsksSkin(autotest ? autotest->asksSkinFirst()
                             : settingsFile && asksUiSkin(options.uiSkin, userSettings.uiSkin,
                                                          (*ui)->skins().offered().size()));
  // What waits for the movie that plays: the title, or a game to start (main.c: main).
  std::optional<PlayStart> startAfterMovie;
  // The new game that waits for the opening's questions.
  std::optional<PlayStart> startAfterInterview;
  bool titleAfterMovie = false;
  bool moviePlayed = false;
  // The ticks the "Press Start" screen has shown, and whether the boot movie plays again after them
  // (runLandingScreen: a countdown from its start that only Start leaves, whatever else is pressed;
  // the main menu, its slot lists and the language box never go back to the movie); not when it
  // could not play.
  std::uint32_t titleIdleTicks = 0;
  // The movie that plays as soon as the current one is over (movieAfter: the boot movie after the
  // ending's), before the title.
  std::optional<MovieMoment> nextMovie;
  bool replayBootMovie = true;
  const auto playMovie = [&](MovieMoment moment) {
    if (!movies) {
      return false;
    }
    // The music stops before a movie and starts again after it (main.c:3441 finalizeMusic,
    // playMovie, initializeMusic): a game playing under the movie holds its music until afterMovie.
    core::logDebug("[port:movie] playMovie (main.c:{}): movie {} '{}'", movieCallSite(moment),
                   static_cast<int>(moment), movieRules->of(moment).file);
    movies->setFillWindow(userSettings.widescreenPictures.value_or(WidescreenPicturesDefault));
    if (!movies->play(files, movieRules->of(moment))) {
      return false;
    }
    if (PlaySession* play = flow.playing()) {
      play->holdMusicForMovie(true);
    }
    title.hide();
    moviePlayed = true;
    return true;
  };
  // The game starts at the title screen, with no game; --new-game, --load, --start and an autotest
  // whose route does not ask for the main menu start playing.
  if ((autotest && !autotest->startsAtMainMenu()) || options.newGame || options.load ||
      options.startMap) {
    sessionCommands.drop(autotest.get());
    if (auto started = flow.play({.load = options.load,
                                  .backup = false,
                                  .saveTo = std::nullopt,
                                  .choice = autotest ? autotest->newGameNames() : std::nullopt});
        !started) {
      core::logError("game: {}", started.error().message);
      return EXIT_FAILURE;
    }
    if (const auto moment = flow.playing()->takeMovieRequest()) {
      playMovie(*moment);
    }
  } else if (playMovie(MovieMoment::Boot)) {
    titleAfterMovie = true;
  } else if (autotest && !autotest->startsAtBootScreen()) {
    // A route starts at the main menu itself, unless it asks for the screen before it.
    title.show();
  } else {
    title.showBoot();
  }

  BugReporter bugReporter{bugReportsFolder(options), logTail};
  // Whether the player asked for a bug report this frame (report_bug).
  bool reportAsked = false;
  // Select and Start held together ask for it on a gamepad or the touch controls
  // (docs/modules/engine/input_touch.md, «The bug report gesture»).
  ReportChord reportChord;

  FrameStats frameStats;
  SlowFrameLog slowFrames;
  MinimapCover minimapCover;
  AutotestHost host{
      .platform = &*platform,
      .window = &*window,
      .renderer = renderer->get(),
      .device = device->get(),
      .scene = nullptr,
      .ui = ui->get(),
      .input = &input,
      .stats = &frameStats,
      .scripts = scripts->get(),
      .partner = &partnerStatus,
      .story = nullptr,
      .saves = options.saves,
  };

  // The frame limit and low power of the launcher (launcher_screen.hpp): the loop waits out the
  // rest of a frame's time; none by default, so the display's own pace rules.
  const int fpsLimit =
      effectiveFpsLimit(userSettings.fpsLimit, userSettings.lowPower.value_or(false));
  if (fpsLimit > 0) {
    core::logInfo("game: frame limit {} fps{}", fpsLimit,
                  userSettings.lowPower.value_or(false) ? " (low power)" : "");
  }
  core::FixedStep step{TickSeconds, MaxFrameSeconds};
  FpsCounter fps;
  MouseSteering mouse;
  std::vector<platform::Event> events;
  bool touchAnnounced = false;
  // The keyboard of a naming box the player closed (the system's back) comes back with a touch on
  // the name's box.
  bool textInputWanted = false;
  bool reopenKeyboard = false;
  std::optional<ui::Ui::Area> textInputField;
  std::uint64_t ticksRun = 0;
  double previous = platform->nowSeconds();
  // Where the last frame's time went, for the slow frame's line: the ticks, the session's update,
  // the UI's layout and the renderer.
  FramePhases phases;
  bool running = true;
  std::optional<PlayStart> loadAfterIndicator;
  double loadingIndicatorSeconds = 0.0;
  debug::FrameStats overlayStats{};
  // Built once; the frame takes it by reference, so drawing it allocates nothing.
  const auto drawOverlay = [&](const rhi::Frame& frame) {
    (*debugUi)->draw(frame, overlayStats, input, **scripts, {.x = 0.0F, .y = 0.0F, .radius = 0.0F});
  };
  const auto startPlaying = [&](const PlayStart& start) {
    sessionCommands.drop(autotest.get());
    if (auto started = flow.play(start); !started) {
      core::logError("game: {}", started.error().message);
      title.startFailed(start, flow.saveFailed());
    } else {
      // The load is not game time: the next frame must not run it as a burst of ticks.
      step.reset();
      previous = platform->nowSeconds();
      fieldNotice.reset();
      if (!start.coopGuest()) {
        if (const auto note = flow.playing()->takeCoopReturnNote()) {
          fieldNotice =
              FieldNotice{.key = CoopCameHomeText, .peer = coopPeerLabel(false, note->host)};
        }
      }
      // A finished game's movie plays before its field (main.c: main, MAIN_STATE 2).
      if (const auto moment = flow.playing()->takeMovieRequest()) {
        playMovie(*moment);
      }
    }
  };
  // After a movie: the game that waited for it, or the title.
  const auto afterMovie = [&] {
    core::logDebug("[port:movie] playMovie (main.c:3443): the movie is over");
    if (PlaySession* play = flow.playing()) {
      play->holdMusicForMovie(false);
    }
    if (const auto next = std::exchange(nextMovie, std::nullopt); next && playMovie(*next)) {
      // main.c: main goes round its loop: the boot movie, then the "Press Start" screen.
      titleIdleTicks = 0;
      return;
    }
    if (startAfterMovie) {
      startPlaying(*std::exchange(startAfterMovie, std::nullopt));
    } else if (std::exchange(titleAfterMovie, false)) {
      // After the boot movie, the "Press Start" screen (main.c: main, runLandingScreen).
      title.showBoot();
    }
    titleIdleTicks = 0;
  };
  // A new game: its movie, then its first map (main.c: main, MAIN_STATE 0).
  const auto beginNewGame = [&](const PlayStart& start) {
    if (playMovie(MovieMoment::NewGame)) {
      startAfterMovie = start;
    } else {
      startPlaying(start);
    }
  };
  // A new game asks the opening's questions first (main.c: main: newGameScene).
  const auto askNewGame = [&](const PlayStart& start) {
    if (!newGameScene) {
      beginNewGame(start);
      return;
    }
    NewGameSceneRules sceneRules = *newGameScene;
    sceneRules.naming.length = nameLength(sceneRules.naming, userSettings.longNames.value_or(true));
    auto made = NewGameInterview::create(**renderer, **ui, files, std::move(sceneRules),
                                         &openingSound, [&](render::ModelRenderer& models) {
                                           prepareModels(models, graphics.options(), upscaleCache);
                                         });
    if (!made) {
      core::logWarning("new game scene: {}; the game starts without the questions",
                       made.error().message);
      beginNewGame(start);
      return;
    }
    core::logDebug("[port:story] newGameScene (main.c:3727): the opening's questions");
    title.hide();
    interview = std::move(*made);
    startAfterInterview = start;
    // Building the scene is not game time.
    step.reset();
    previous = platform->nowSeconds();
  };
  std::array<render::Drawer*, 1> movieDrawers{movies ? &movies->drawer() : nullptr};

  // The control channel's view of the game and what it may do to it.
  std::unique_ptr<RemoteControl> control;
  std::vector<platform::KeyChanged> controlKeys;
  if (controlSocket) {
    // A movie, the opening's questions or the title over the game; empty when the game shows.
    const auto modeOver = [&]() -> std::string {
      if (movies && movies->playing()) {
        return "movie";
      }
      if (interview) {
        return "interview";
      }
      return flow.playing() == nullptr ? "title" : "";
    };
    const auto status = [&, modeOver] {
      ControlStatus now;
      now.textures = (*renderer)->bindless().used();
      now.gpuBytes = (*device)->allocatedBytes();
      now.overlay = mapOverlay;
      now.clients = controlSocket->clients();
      now.mode = modeOver();
      if (const PlaySession* play = flow.playing()) {
        const TraceFrame frame = play->traceFrame(ticksRun, input);
        now.map = frame.map;
        if (now.mode.empty()) {
          now.mode = frame.battle ? "battle" : "field";
        }
        if (const auto& preview = play->scene().preview()) {
          now.preview = preview->map;
        }
      }
      return now;
    };
    // A game from a save or on a map, built as the title's start builds one. The host's functions
    // outlive this block, so they take status and playFrom by value.
    const auto playFrom = [&](const PlayStart& start) -> core::Result<void> {
      sessionCommands.drop(autotest.get());
      title.hide();
      if (auto started = flow.play(start); !started) {
        return core::fail(std::format("load: {}", started.error().message));
      }
      step.reset();
      previous = platform->nowSeconds();
      return {};
    };
    control = std::make_unique<RemoteControl>(
        ControlHost{
            .status = status,
            .state = [&]() -> std::optional<std::string> {
              const PlaySession* play = flow.playing();
              if (play == nullptr) {
                return std::nullopt;
              }
              return traceLine(play->traceFrame(ticksRun, input));
            },
            .runScript = [&](std::string_view code) -> core::Result<void> {
              return (*scripts)->runString(code, "control");
            },
            .load = [&, playFrom](const ControlRequest& request) -> core::Result<void> {
              if (request.path) {
                auto staged = stageRouteSave(*request.path);
                if (!staged) {
                  return std::unexpected{staged.error()};
                }
                if (controlSaves.folder) {
                  std::error_code ignored;
                  std::filesystem::remove_all(*controlSaves.folder, ignored);
                }
                controlSaves.folder = *staged;
                options.saves = *staged;
                options.startMap.reset();
                options.newGame = false;
                const game::save::SlotId slot{.kind = game::save::SlotKind::Manual, .index = 1};
                options.load = slot;
                core::logInfo("control: loading {}", request.path->string());
                return playFrom({.load = slot,
                                 .backup = false,
                                 .saveTo = std::nullopt,
                                 .choice = std::nullopt});
              }
              // A map, or a map and the exit to enter by: "twna01" or "twna01,2".
              const std::size_t comma = request.text.find(',');
              int exit = 0;
              if (comma != std::string::npos) {
                const std::string_view digits = std::string_view{request.text}.substr(comma + 1);
                const auto parsed =
                    std::from_chars(digits.data(), digits.data() + digits.size(), exit);
                if (parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
                  return core::fail(
                      std::format("load: '{}': expected <map>[,<exit>]", request.text));
                }
              }
              options.startMap = request.text.substr(0, comma);
              options.startExit = exit;
              options.load.reset();
              core::logInfo("control: a new game on {}", request.text);
              return playFrom({.load = std::nullopt,
                               .backup = false,
                               .saveTo = std::nullopt,
                               .choice = std::nullopt});
            },
            .screenshot =
                [&](const std::filesystem::path& path, ControlShotDone done) {
                  std::error_code ignored;
                  if (path.has_parent_path()) {
                    std::filesystem::create_directories(path.parent_path(), ignored);
                  }
                  (*renderer)->captureNextFrame(
                      [path, done = std::move(done)](core::Result<rhi::CapturedImage> captured) {
                        if (!captured) {
                          done(std::unexpected{captured.error()});
                          return;
                        }
                        if (auto written = writeScreenshot(std::move(*captured), path); !written) {
                          done(std::unexpected{written.error()});
                          return;
                        }
                        done(path.string());
                      });
                },
            .trace = [&](const std::optional<std::filesystem::path>& path) -> core::Result<void> {
              if (!path) {
                trace.reset();
                return {};
              }
              auto opened = StateTrace::open(*path);
              if (!opened) {
                return std::unexpected{opened.error()};
              }
              trace = std::move(*opened);
              return {};
            },
            .quit = [&] { running = false; },
            .rescan = [&]() -> core::Result<void> { return (*content)->rescan(); },
            .reloadMap = [&](std::optional<std::int32_t> exit) -> core::Result<ControlReload> {
              PlaySession* play = flow.playing();
              if (play == nullptr) {
                return core::fail("no game is being played");
              }
              if (auto editable = play->mapEditable(); !editable) {
                return std::unexpected{editable.error()};
              }
              // A map editor saved new files: the packs are listed again first.
              if (auto rescanned = (*content)->rescan(); !rescanned) {
                return std::unexpected{rescanned.error()};
              }
              // ... and the texts read again, for the lines a story patch brings or changes.
              if (auto reread = texts->setLanguage(std::string{texts->language()}); !reread) {
                return std::unexpected{reread.error()};
              }
              if (auto reloaded = play->reloadMap(exit); !reloaded) {
                return std::unexpected{reloaded.error()};
              }
              return ControlReload{.map = play->scene().field().mapId(), .exit = exit};
            },
            .storyState = [&]() -> core::Result<std::string> {
              const PlaySession* play = flow.playing();
              if (play == nullptr) {
                return core::fail("no game is being played");
              }
              return storyStateJson(play->storyStateView());
            },
            .overlay = showMapOverlay,
            .live =
                [&, modeOver] {
                  const PlaySession* play = flow.playing();
                  ControlLive live = play != nullptr ? play->live() : ControlLive{};
                  if (std::string over = modeOver(); !over.empty()) {
                    live.mode = std::move(over);
                  }
                  live.log = controlLog->newest();
                  return live;
                },
            .previewMap = [&](const ControlRequest& request) -> core::Result<ControlPreview> {
              PlaySession* play = flow.playing();
              if (play == nullptr) {
                return core::fail("no game is being played");
              }
              auto previewed = play->previewMap(request.text, request.patch, request.pack);
              if (!previewed) {
                return std::unexpected{previewed.error()};
              }
              return ControlPreview{.map = request.text, .reentered = *previewed};
            },
            .previewClear = [&]() -> core::Result<ControlPreviewCleared> {
              PlaySession* play = flow.playing();
              if (play == nullptr) {
                return ControlPreviewCleared{.map = {}, .cleared = false};
              }
              auto cleared = play->clearPreview();
              if (!cleared) {
                return std::unexpected{cleared.error()};
              }
              return ControlPreviewCleared{.map = play->scene().field().mapId(),
                                           .cleared = *cleared};
            },
            .logTail = [&](std::optional<std::uint64_t> since) { return controlLog->after(since); },
            .storySet = [&](const StoryWrite& write) -> core::Result<void> {
              PlaySession* play = flow.playing();
              if (play == nullptr) {
                return core::fail("no game is being played");
              }
              return play->storySet(write);
            },
            .storyRun = [&](const StoryRun& run) -> core::Result<void> {
              PlaySession* play = flow.playing();
              if (play == nullptr) {
                return core::fail("no game is being played");
              }
              return play->storyRun(run);
            },
        },
        options.controlPaused);
  }
  // The shop job's mode (play_session.hpp), from the options row or the console: improved or
  // original; anything else changes nothing.
  const auto changeShopJobMode = [&](std::string_view mode) {
    if (mode == ShopJobImproved || mode == ShopJobOriginal) {
      userSettings.shopJobMode = std::string{mode};
      if (settingsFile) {
        saveUserSettings(*settingsFile, userSettings);
      }
      if (PlaySession* play = flow.playing()) {
        play->applyPlayOptions();
      }
    }
    (*ui)->setSetting(ShopJobModeSetting,
                      userSettings.shopJobMode.value_or(std::string{ShopJobImproved}));
  };
  // A route run with the control channel ends without closing the game: the channel goes on.
  bool routeOver = false;
  // Whether the pad's Select opened the pause menu on its options page: a settings press closes it
  // then, and only then.
  bool optionsDirect = false;

  while (running) {
    if ((*device)->lost()) {
      core::logError("game: the GPU stopped responding (device lost); closing without saving");
      logDiagnosis(rhi::StartFailure{.stage = rhi::StartStage::Running,
                                     .result = VK_ERROR_DEVICE_LOST,
                                     .message = "device lost while playing"});
      exitCode = DeviceLostExitCode;
      return exitCode;
    }
    events.clear();
    if (autotest && !routeOver) {
      const PlaySession* play = flow.playing();
      partnerStatus = play != nullptr ? play->partnerStatus() : screens::ScreenSettings{};
      host.scene = play != nullptr ? &play->scene() : nullptr;
      host.story = play != nullptr ? play->storyState() : nullptr;
      autotest->frame(host, ticksRun, platform->nowSeconds(), events);
      if (autotest->finished()) {
        if (!control) {
          break;
        }
        routeOver = true;
        core::logInfo("control: the route is over; the game stays up for the control channel");
      }
    }
    if (control) {
      for (const ControlLine& line : controlSocket->receive()) {
        control->receive(line.client, line.text);
      }
      for (const std::uint64_t gone : controlSocket->takeGone()) {
        control->forget(gone);
      }
      for (const ControlReply& reply : control->takeReplies()) {
        controlSocket->send(reply.client, reply.line);
      }
    }
    // During an autotest the route is the only player: the desktop's own mouse and keyboard
    // (someone using the computer, the pointer resting over the window) would move the pointer
    // under a click or a hold.
    const std::size_t injected = events.size();
    // The DS format: a foldable half open shows the game in the upper half and the panel and
    // buttons in the lower.
    const platform::PixelSize windowPixels = window->pixelSize();
    const float fold = android::foldAngle();
    // Shaking the phone charges the finisher as mashing L1/R1 does (BattleChargeCommand).
    if (const int shakes = android::deviceShakeCount(); shakes != lastShakes) {
      const int fresh = std::clamp(shakes - lastShakes, 0, 4);
      lastShakes = shakes;
      if (PlaySession* play = flow.playing(); play != nullptr && play->battleScreen().active()) {
        for (int i = 0; i < fresh; ++i) {
          play->battleScreen().handle(
              ui::UiCommand{.name = std::string{BattleChargeCommand}, .value = {}});
        }
      }
    }
    const DsLayout ds = input::touch::dsLayout(
        windowPixels.width, windowPixels.height,
        input::touch::dsTarget(windowPixels.width, windowPixels.height, fold));
    if (ds.active != dsWasActive) {
      core::logInfo("DS format {} (fold {:.0f} degrees, window {}x{})", ds.active ? "on" : "off",
                    fold, windowPixels.width, windowPixels.height);
      dsWasActive = ds.active;
    }
    if (touchDrawer) {
      touchControls.setArea(ds.active && ds.progress >= 0.5F
                                ? glm::vec4{0.0F, static_cast<float>(ds.panelTop),
                                            static_cast<float>(windowPixels.width),
                                            static_cast<float>(ds.panelHeight)}
                                : glm::vec4{0.0F});
      touchDrawer->setDsLayout(ds);
      if (const double seconds = platform->nowSeconds();
          !batteryCheckedAt || seconds - *batteryCheckedAt > 5.0) {
        batteryCheckedAt = seconds;
        touchDrawer->setBattery(android::batteryState());
      }
      if (dsFrameDrawer) {
        dsFrameDrawer->setDsLayout(ds);
      }
    }
    if (touchDrawer) {
      if (!touchAnnounced) {
        events.push_back(TouchControls::connected());
        touchAnnounced = true;
      }
      touchControls.layout(static_cast<float>(windowPixels.width),
                           static_cast<float>(windowPixels.height));
    }
    platform->pollEvents(events, [&](const SDL_Event& raw) {
      if (!autotest || !isPointerOrKeyEvent(raw)) {
        (*debugUi)->handleRawEvent(raw);
      }
      if (touchDrawer && touchDrawer->visible()) {
        if (const auto finger = touch::fingerEventOf(raw)) {
          touchControls.handle(*finger, events);
        }
        if (textInputWanted && raw.type == SDL_EVENT_FINGER_DOWN && raw.tfinger.y > 0.2F &&
            raw.tfinger.y < 0.4F) {
          reopenKeyboard = true;
        }
      }
    });
    if (touchDrawer) {
      // The touch that holds a button is not a click on what lies under it.
      if (touchControls.holdsFinger()) {
        std::erase_if(events, [](const platform::Event& event) {
          return std::holds_alternative<platform::MouseMoved>(event) ||
                 std::holds_alternative<platform::MouseButtonChanged>(event);
        });
      }
      for (const platform::Event& event : events) {
        if (std::holds_alternative<platform::FocusLost>(event)) {
          std::vector<platform::Event> ignored;
          touchControls.releaseAll(ignored);
        }
      }
      // A real gamepad takes over: the buttons on the screen go away while one is connected.
      const bool realGamepad = std::ranges::any_of(
          input.gamepads(), [](const auto& pad) { return pad.id != input::touch::TouchPadId; });
      if (realGamepad && touchDrawer->visible()) {
        std::vector<platform::Event> released;
        touchControls.releaseAll(released);
        events.insert(events.end(), released.begin(), released.end());
      }
      touchDrawer->setVisible(!realGamepad);
      // The big button's picture follows what a confirm would do now: a menu or a dialog takes it
      // (accept), else the fishing, else what the field has in reach. Without a game in progress
      // (the movies, the intros, the title and the main menu) there is nobody to praise: the button
      // is the confirm one.
      TouchAction action = flow.playing() != nullptr ? TouchAction::Praise : TouchAction::Accept;
      if ((*ui)->capturesInput()) {
        action = TouchAction::Accept;
      } else if (const PlaySession* play = flow.playing(); play != nullptr) {
        if (play->fishing()) {
          action = TouchAction::Fish;
        } else {
          switch (play->scene().field().interaction()) {
          case game::field::Field::Interaction::Talk:
            action = TouchAction::Talk;
            break;
          case game::field::Field::Interaction::Cell:
            action = TouchAction::Accept;
            break;
          case game::field::Field::Interaction::None:
            break;
          }
        }
      }
      if (const PlaySession* play = flow.playing();
          play != nullptr && (play->training() || play->battleScreen().active())) {
        action = TouchAction::Accept;
      }
      // The pictures follow the skin: the original's own with the original look, the concept's
      // otherwise.
      if (touchDrawer && touchIconsSkin != (*ui)->skin()) {
        touchIconsSkin = std::string{(*ui)->skin()};
        core::logInfo("Touch controls: icons of the skin '{}' ({})", touchIconsSkin,
                      touchIconSets.contains(touchIconsSkin) ? "its own" : "the concept's");
        const auto set = touchIconSets.find(touchIconsSkin);
        touchDrawer->setIcons(set != touchIconSets.end() ? set->second : touchIconsConcept);
      }
      touchControls.setAction(action);
      // Over a menu the stick leaves the screen to it, and the actions the menu's help bar shows
      // that only a pad could do (Refresh, the tabs) become buttons in the bottom row
      // (docs/architecture/controls.md, «Touch buttons over a menu»).
      touchControls.setMenuOpen((*ui)->capturesInput());
      touchControls.setMenuActions(
          input::touch::menuActionButtons(input.actionMap(), (*ui)->promptActions()));
      // The care buttons show in the field only, not over a menu or a screen that holds the player.
      // Nor during a training course: there the buttons are the pad's own, and Back ends the
      // session.
      touchControls.setBattle(flow.playing() != nullptr && flow.playing()->battleScreen().active());
      touchControls.setCareShown(flow.playing() != nullptr && !flow.playing()->training() &&
                                 !flow.playing()->battleScreen().active() &&
                                 !(*ui)->capturesInput() && action != TouchAction::Fish);
      // What they ask for goes the way the menu's entries do: as the commands of the UI.
      for (std::string& name : touchControls.takeCommands()) {
        if (PlaySession* play = flow.playing(); play != nullptr) {
          // The bag is the partner menu opened on its items page.
          ui::UiCommand command =
              name == input::touch::BagCommand
                  ? ui::UiCommand{.name = std::string{OpenPartnerMenuCommand},
                                  .value = std::string{PartnerMenuShortcutPrefix} +
                                           std::string{PartnerMenuItemsPage}}
              : name == input::touch::PartnerCommand
                  ? ui::UiCommand{.name = std::string{OpenPartnerMenuCommand},
                                  .value = std::string{PartnerMenuShortcutPrefix} + "status"}
                  : ui::UiCommand{.name = std::move(name), .value = {}};
          static_cast<void>(play->handle(command));
        }
      }
    }
    if (autotest) {
      const auto real = std::ranges::remove_if(
          events.begin() + static_cast<std::ptrdiff_t>(injected), events.end(), isPointerOrKey);
      events.erase(real.begin(), real.end());
    }
    // The keyboard's text this frame, for a naming box (Window::setTextInput).
    std::string typed;
    bool typedEnter = false;
    for (const platform::Event& event : events) {
      if (const auto* text = std::get_if<platform::TextTyped>(&event)) {
        typed += text->text;
        continue;
      }
      if (const auto* key = std::get_if<platform::KeyChanged>(&event);
          key != nullptr && key->key == input::keys::Return && key->down && !key->repeat) {
        typedEnter = true;
      }
      if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
        mouse.pointerMoved(*moved);
        lastPointer = glm::vec2{moved->x, moved->y};
      }
      // A touch on the minimap opens the island map, as the map key does (no format has a map
      // button).
      if (const auto* tap = std::get_if<platform::MouseButtonChanged>(&event);
          tap != nullptr && tap->down && tap->button == platform::MouseButton::Left &&
          flow.playing() != nullptr && !(*ui)->capturesInput()) {
        if (const auto minimap = (*ui)->elementRect(HudDocument, MinimapPanel);
            minimap && lastPointer.x >= minimap->left && lastPointer.x <= minimap->right &&
            lastPointer.y >= minimap->top && lastPointer.y <= minimap->bottom) {
          input.handle(
              platform::GamepadButtonChanged{.id = input::touch::TouchPadId,
                                             .button = platform::GamepadButton::LeftShoulder,
                                             .down = true});
          input.handle(
              platform::GamepadButtonChanged{.id = input::touch::TouchPadId,
                                             .button = platform::GamepadButton::LeftShoulder,
                                             .down = false});
        }
      }
      if (std::holds_alternative<platform::QuitRequested>(event)) {
        running = false;
        if (autotest) {
          autotest->fail("the window was closed");
        }
      }
      const auto* key = std::get_if<platform::KeyChanged>(&event);
      if (key != nullptr && key->down && (*debugUi)->capturesKeyboard() &&
          !togglesConsole(input.actionMap(), key->key)) {
        continue;
      }
      const auto* button = std::get_if<platform::MouseButtonChanged>(&event);
      if (button != nullptr && button->down && (*debugUi)->capturesMouse()) {
        continue;
      }
      if ((*ui)->handleEvent(event)) {
        if (button != nullptr) {
          mouse.release();
        }
        // The input still knows where the pointer is, for the textboxes' and the naming box's
        // clicks.
        if (const auto* moved = std::get_if<platform::MouseMoved>(&event)) {
          input.notePointer(*moved);
        }
        continue;
      }
      input.handle(event);
      if (!(*ui)->capturesInput() && flow.playing() != nullptr) {
        mouse.handle(event, flow.playing()->scene(),
                     walkControl.control() == WalkControl::Mouse &&
                         flow.playing()->walksByPointer());
      }
    }

    // A naming box open takes the keyboard's text as well as its keys.
    const bool takesText = (interview && interview->takesText()) ||
                           (flow.playing() != nullptr && flow.playing()->takesText()) ||
                           (flow.playing() == nullptr && versus.takesText()) || coop.takesText() ||
                           online.takesText() || (flow.playing() == nullptr && title.takesText());
    // A naming box open brings up the device's own keyboard (the desktop's typing, Android's IME
    // through SDL). With a real gamepad (the touch controls are hidden then, as on the AYN Thor)
    // the box keeps its own letters' grid and the device's keyboard stays closed;
    // ui.gamepad_family() tells the box's layout the same.
    const bool gamepadPlay = touchDrawer && !touchDrawer->visible();
    textInputWanted = takesText && !gamepadPlay;
    if (reopenKeyboard && textInputWanted) {
      // Stopped and started, the system shows its keyboard again though the game thinks it open.
      static_cast<void>(window->setTextInput(false));
    }
    reopenKeyboard = false;
    // The system's keyboard keeps the field in use clear of it (Android pans the window): the
    // field's place is told to the window, and a changed one starts the input again so the keyboard
    // goes to it.
    if (textInputWanted) {
      const std::optional<ui::Ui::Area> field = (*ui)->editingField();
      if (field != textInputField) {
        textInputField = field;
        if (field) {
          window->setTextInputArea(field->x, field->y, field->width, field->height);
          static_cast<void>(window->setTextInput(false));
        }
      }
    } else {
      textInputField.reset();
    }
    if (auto switched = window->setTextInput(takesText && !gamepadPlay); !switched) {
      core::logDebug("game: {}", switched.error().message);
    }
    if (interview && interview->takesText()) {
      interview->type(typed, typedEnter);
    } else if (flow.playing() != nullptr && flow.playing()->takesText()) {
      flow.playing()->type(typed, typedEnter);
    } else if (flow.playing() == nullptr && versus.takesText()) {
      versus.type(typed, typedEnter);
    } else if (coop.takesText()) {
      coop.type(typed, typedEnter);
    } else if (online.takesText()) {
      online.type(typed, typedEnter, platform->nowSeconds());
    } else if (flow.playing() == nullptr && title.takesText()) {
      title.type(typed, typedEnter);
    }

    const double now = platform->nowSeconds();
    const double frameSeconds = now - previous;
    previous = now;
    fps.frame(now);
    // The first half second warms up (pipelines, the first uploads): it is not the game's steady
    // pace.
    if (constexpr std::uint64_t WarmUpTicks = 30; ticksRun < WarmUpTicks) {
      frameStats.skipNext(1);
    }
    // Frame times are only kept for the autotest's report; a normal session would grow them
    // forever.
    const bool steady = autotest ? frameStats.add(frameSeconds) : true;
    // A slow frame says when it happened, to tell a hitch of the game from a load or a resize. At
    // 60 Hz with vsync about half the frames take a little over one tick, so only one and a half
    // ticks count as slow.
    if (constexpr double SlowFrameSeconds = 1.5 * TickSeconds;
        frameSeconds > SlowFrameSeconds && ticksRun > 0) {
      if (auto left = slowFrames.slow(frameSeconds * 1000.0, ticksRun)) {
        core::logInfo("game: slow frame, {:.1f} ms, at tick {}{} ({}){}", frameSeconds * 1000.0,
                      ticksRun, steady ? "" : " (expected: load, resize or capture)", phases.text(),
                      *left);
      }
    }
    phases.start(now);

    int ticks = step.advance(frameSeconds);
    // What is drawn between ticks (the characters' clips, fades, the scenes' effects) moves on by
    // the logic's time, capped as the ticks are, never by more: a stall, a load or a slow machine
    // would otherwise play the animations ahead of the clock and the field.
    double gameSeconds = step.takenSeconds();
    // A quick battle (battle_speed.hpp) runs each of the clock's ticks as two of the fight's, and
    // what is drawn between them moves on as fast; the sound and the play time keep the clock's.
    const int ticksPerTick = flow.playing() != nullptr
                                 ? battleSpeed.ticksPerTick(flow.playing()->battleSpeedMoment())
                                 : 1;
    ticks *= ticksPerTick;
    gameSeconds *= ticksPerTick;
    // The battle document's x2 plate, while x2 is switched on.
    if (const bool fast = battleSpeed.speed() != BattleSpeed::Normal && battleSpeed.fastSwitched();
        fast != battleFastShown) {
      (*ui)->setSetting(BattleFastSetting, fast);
      battleFastShown = fast;
    }
    // The control channel's pause: only the ticks it advances run, and the frame lasts as long as
    // they do, so what moves with the frame's time moves with them.
    if (control) {
      ticks = control->ticksThisFrame(ticks);
      if (control->paused()) {
        gameSeconds = ticks * TickSeconds;
      }
    }
    if (autotest && !routeOver) {
      if (const int steered = autotest->ticksThisFrame(ticks); steered < ticks) {
        ticks = steered;
        gameSeconds = ticks * TickSeconds;
      }
    }
    sound.update(ticks * TickSeconds / ticksPerTick);
    for (int tick = 0; tick < ticks; ++tick) {
      if (autotest && !routeOver) {
        autotest->feedTick(ticksRun, input);
      }
      if (control) {
        controlKeys.clear();
        control->beforeTick(ticksRun, controlKeys);
        for (const platform::KeyChanged& change : controlKeys) {
          input.handle(change);
        }
      }
      // The developer tools (dev_tools.hpp): while the option is off their keys do nothing, and
      // turning it off closes the console. --tuning asks for the console.
      const bool devTools = userSettings.devTools.value_or(DevToolsDefault) || options.tuning;
      if (!devTools && (*debugUi)->visible()) {
        (*debugUi)->toggle();
      }
      // The hidden developer menu: only Ctrl+Shift+F9 opens it, over a game or the
      // title.
      PlaySession* const devMenuPlay = flow.playing();
      const bool devMenuAsked = devMenuChord.asked(
          input, devMenuPlay != nullptr ? devMenuPlay->devMenuOpen() : titleDevMenu.isOpen());
      if (devMenuPlay != nullptr) {
        if (devMenuAsked) {
          devMenuPlay->toggleDevMenu();
        }
      } else if (devMenuAsked && titleDevMenu.isOpen()) {
        titleDevMenu.close();
      } else if (devMenuAsked && !(*ui)->hasModal()) {
        titleDevMenu.open(DevMenuLists{.items = {}, .species = {}, .maps = {}, .game = false});
      }
      if (devTools && input.wasPressed("debug_console")) {
        (*debugUi)->toggle();
      }
      if (devTools && input.wasPressed("debug_map_overlay")) {
        showMapOverlay(std::nullopt);
      }
      reportAsked = input.wasPressed("report_bug") || reportAsked;
      // The original has no pause menu on the title, over a movie, the opening's questions, a
      // naming box or a gym course: there `menu` skips the movie (Start, mov.c: MOV_playMovie),
      // puts the cursor on OK or ends the session (the American cancel, trn_*.c), and must not
      // open it too.
      const bool menuHeld = flow.playing() == nullptr || (movies && movies->playing()) ||
                            interview || flow.playing()->holdsMenu();
      (*ui)->setMenuDocument(menuHeld ? std::string_view{} : MenuDocument);
      // The walking state's tick (tamer.c:520): the game menu opens only while the player walks
      // freely, with no script, fade or dialogue box running; utils2.c: handlePause: no pause
      // during a fade (FADE_PROTECTION). The pad's Select options open the same menu and follow
      // both.
      const bool menuShut = !menuHeld && !flow.playing()->menuShutBy().empty();
      const bool fadeProtected = !menuHeld && flow.playing()->fadeProtected();
      (*ui)->setMenuShut(menuShut);
      // Select/Back on a pad: the game menu's options page, straight away
      // (docs/modules/apps/game.md, «In-game options»). From Start's pause it ends the pause
      // first; with the menu open it switches it to the options page (or closes it when Select
      // opened it there); over another menu or where the menu is held it does nothing.
      // Select and Start together for a second are the bug report's gesture, not the options and
      // the pause: each press waits a moment for the other (ReportChord). Only on a gamepad or
      // the touch controls, in a game.
      const input::touch::ReportChordStep chord =
          reportChord.tick(!menuHeld && input.lastDevice() == input::DeviceKind::Gamepad,
                           input.wasPressed("settings"), input.wasPressed("pause"),
                           input.isDown("settings"), input.isDown("pause"), TickSeconds);
      if (chord.report) {
        reportAsked = true;
        menuSounds.play(ui::UiCue::Confirm);
      }
      const bool settingsAsked =
          !menuHeld && chord.select &&
          ((*ui)->isVisible(MenuDocument) || (!(*ui)->hasModal() && !menuShut));
      // The menu was closed by another path: the next settings press opens it again, not closes it.
      if (!(*ui)->isVisible(MenuDocument)) {
        optionsDirect = false;
      }
      // Co-op: menus and pause hold only this player's input; the world goes on (shared_pause.hpp).
      const bool coopShared =
          flow.playing() != nullptr && flow.playing()->coopGame() && coop.connected();
      if (PlaySession* shared = flow.playing()) {
        shared->shareWorld(coopShared);
      }
      // Start's pause freezes everything but the box, menus and battle included (handlePause).
      if (const PauseStep pause = pauseBox.tick(chord.start || (settingsAsked && pauseBox.paused()),
                                                !menuHeld && !fadeProtected);
          pause.opened || pause.closed || pause.paused) {
        if (pause.opened) {
          (*ui)->show(PauseBoxDocument);
          menuSounds.play(ui::UiCue::Confirm);
        } else if (pause.closed) {
          (*ui)->hide(PauseBoxDocument);
        }
        if (pause.paused && localScreensHoldWorld({.pauseBox = true}, coopShared)) {
          input.endTick();
          ++ticksRun;
          continue;
        }
        if (pause.paused) {
          input.endTick();
        }
      }
      if (flow.playing() != nullptr && input.wasPressed("menu")) {
        publishPlayerPoint(**ui, flow.playing()->scene());
        flow.playing()->preparePauseMenu();
      }
      if (settingsAsked) {
        const bool open = (*ui)->isVisible(MenuDocument) && optionsDirect;
        if (open) {
          (*ui)->hide(MenuDocument);
          optionsDirect = false;
        } else {
          // A menu another key opened (Tab) is already visible: the setting switches it to its
          // options page in place, without closing and reopening its box.
          publishPlayerPoint(**ui, flow.playing()->scene());
          flow.playing()->preparePauseMenu();
          (*ui)->setSetting(MenuStartPageSetting, std::string{"options"});
          if (!(*ui)->isVisible(MenuDocument)) {
            (*ui)->show(MenuDocument, true);
          }
          (*ui)->setSetting(MenuStartPageSetting, std::string{});
          optionsDirect = true;
        }
        menuSounds.play(open ? ui::UiCue::Cancel : ui::UiCue::Confirm);
      }
      // M: the island map (world_map.hpp), where the game menu could open; M or cancel close it.
      if (PlaySession* play = flow.playing(); play != nullptr && !menuHeld) {
        play->pressWorldMap(input, !menuShut && !fadeProtected && !(*ui)->hasModal());
      }
      (*ui)->tick(input, TickSeconds);
      menuSounds.play((*ui)->takeCues());
      if (movies && movies->playing()) {
        movies->tick(input);
        input.endTick();
        ++ticksRun;
        continue;
      }
      if (interview) {
        interview->tick(input);
        input.endTick();
        ++ticksRun;
        continue;
      }
      if (flow.playing() == nullptr && versus.active()) {
        if (input.wasPressed("extra")) {
          versus.pressFinisher();
        }
        versus.tick(platform->nowSeconds());
        if (const auto won = versus.takeOutcome()) {
          // The online profile's record (settings.yaml).
          online.recordVersus(*won);
          static_cast<void>(online.takeProfileChanged());
          online.profile().store(userSettings);
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
        }
        if (versus.takeClosed()) {
          title.show();
        }
      }
      coop.tick(platform->nowSeconds());
      if (const auto& ticket = coop.seatTicket()) {
        if (std::string text = seatTicketText(*ticket); userSettings.coopSeat != text) {
          userSettings.coopSeat = std::move(text);
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
        }
      }
      if (flow.playing() == nullptr) {
        online.tick(platform->nowSeconds());
        online.setSampleOffered(options.onlineSample ||
                                userSettings.devTools.value_or(DevToolsDefault));
        screens::publish(**ui, online.settings(), "online.revision");
        if (auto networkSave = coop.takeRemoteStartText()) {
          title.hide();
          PlayStart start{.load = std::nullopt,
                          .backup = false,
                          .saveTo = std::nullopt,
                          .choice = std::nullopt,
                          .withoutSaving = false,
                          .rulesetId = std::nullopt,
                          .modeId = std::nullopt,
                          .networkSaveText = std::move(*networkSave)};
          startPlaying(start);
          if (flow.playing() != nullptr) {
            const bool otherVariant = coop.startedInOtherVariant();
            const game::modes::GameMode* ownMode = modeCatalog.find(coop.ownVariant());
            const game::modes::GameMode* hostMode = modeCatalog.find(coop.hostVariant());
            flow.playing()->followOwnVariant(ownMode);
            const bool goesHome =
                !otherVariant || (ownMode != nullptr && hostMode != nullptr &&
                                  game::modes::takesProgressFrom(*ownMode, *hostMode));
            fieldNotice = FieldNotice{.key = !otherVariant ? CoopGuestNotSavedText
                                             : goesHome    ? CoopGuestOtherVariantText
                                                           : CoopGuestOtherVariantKeptText,
                                      .peer = coopPeerLabel(false, coop.remoteName())};
            if (const auto home = coop.broughtHome(); goesHome && home) {
              if (auto begun = guestHome.begin(*home, coop.remoteName(), platform->nowSeconds());
                  !begun) {
                core::logWarning("coop: the partner and the bag will not go home: {}",
                                 begun.error().message);
              }
            }
          }
        }
      }
      if (flow.playing() != nullptr || !title.landing()) {
        titleIdleTicks = 0;
      } else if (movies && replayBootMovie && ++titleIdleTicks >= movieRules->landingIdleFrames) {
        core::logDebug("[port:movie] runLandingScreen (main.c:3604): {} ticks on the \"Press "
                       "Start\" screen without Start, the boot movie again",
                       movieRules->landingIdleFrames);
        titleIdleTicks = 0;
        replayBootMovie = playMovie(MovieMoment::Boot);
        titleAfterMovie = replayBootMovie;
      }
      PlaySession* play = flow.playing();
      // Each bridge borrows a connection link, which is freed when its player leaves, the room
      // closes or another one opens, and serves the game being played. Drop it when either goes
      // (the title screen too) so it never polls a dead link; a new game or link gets a new one
      // below. On the host one guest leaving drops its bridge only: the others play on (#352).
      const std::vector<CoopConnection::Guest> coopGuestsIn =
          coop.isHost() ? coop.guests() : std::vector<CoopConnection::Guest>{};
      const auto coopPeerGone = [&](const CoopPeer& peer) {
        if (play == nullptr || !coop.connected()) {
          return true;
        }
        if (!coop.isHost()) {
          return coop.link() == nullptr || coop.linkGeneration() != peer.link;
        }
        return std::ranges::none_of(coopGuestsIn, [&](const CoopConnection::Guest& guest) {
          return guest.generation == peer.link;
        });
      };
      bool coopDropped = false;
      for (auto peer = coopPeers.begin(); peer != coopPeers.end();) {
        if (!coopPeerGone(*peer)) {
          ++peer;
          continue;
        }
        // The player that went is gone everywhere: its slot, its record, its body and its partner
        // (#355). A player that comes back joins as a new one.
        if (coop.isHost()) {
          players.removeGuest(peer->id);
          if (coopHostWorld) {
            coopHostWorld->leave(peer->id);
          }
        }
        if (play != nullptr) {
          // A battle under way may fight with a partner of theirs: those bodies go when it ends.
          const bool battling = play->battleScreen().active();
          for (const game::field::PlayerId id : play->scene().coopPlayers()) {
            if (coop.isHost() && id != peer->id) {
              continue;
            }
            if (battling) {
              coopLeftBodies.insert(id);
            } else {
              play->scene().removeCoopPlayer(id);
            }
          }
        }
        coop.takeLinkBack(peer->link);
        core::logInfo("coop: player {} went, its gameplay bridge was dropped", peer->id);
        switch (coopLinkLoss(coop.isHost(), play != nullptr)) {
        case CoopLinkLoss::PeerLeft:
          coopBattles.guestLeft(peer->id);
          // A trade with that player closes; a swap the host applied for it is undone.
          coopTrades.playerLeft(peer->id);
          coopDuels.playerLeft(play, peer->id);
          coopTraining.playerLeft(peer->id);
          coopEvents.playerLeft(peer->id);
          coopHud.notice(CoopDisconnectedText, peer->label);
          break;
        case CoopLinkLoss::HostLeft:
          coopBattles.hostLeft(play);
          coopLeadBattles.reset();
          coopTrades.hostLeft();
          coopDuels.hostLeft();
          coopHostLeft = true;
          break;
        case CoopLinkLoss::Quiet:
          break;
        }
        peer = coopPeers.erase(peer);
        coopDropped = true;
      }
      if (coopDropped && coopPeers.empty()) {
        if (play != nullptr) {
          play->scene().field().holdExits(false);
          play->setCoopMapGate({});
          play->gameSession().setRoamsFree(false);
        }
        coopWhereabouts.reset();
        if (coopHostWorld) {
          coopSeatsKept = coopHostWorld->seats();
        }
        coopHostWorld.reset();
        coopGuestWorld.reset();
        coopSync.reset();
        coopTraining.reset();
        coopEvents.reset();
        if (play != nullptr) {
          play->leaveNpcsBe({});
        }
        coop.takeLinkBack();
        core::logInfo("coop: the link or the game ended, the gameplay bridges were dropped");
        // A co-op game that ended (back to the title) ends its room: the others hear it leave
        // instead of waiting on a game that is gone.
        if (play == nullptr && coop.connected()) {
          core::logInfo("coop: the co-op game ended, leaving the room");
          coop.leave();
        }
      }
      if (play == nullptr) {
        coopBattles.reset();
        coopLeadBattles.reset();
        coopTrades.reset();
        coopDuels.reset();
        coopLeftBodies.clear();
      } else if (!coopLeftBodies.empty() && !play->battleScreen().active()) {
        for (const game::field::PlayerId id : coopLeftBodies) {
          play->scene().removeCoopPlayer(id);
        }
        coopLeftBodies.clear();
      }
      // Only a game the room started joins it: a single-player game loaded while a room is still
      // open stays single-player (multiplayer.md, "Saves in co-op").
      const net::Millis joinedAt{static_cast<std::int64_t>(platform->nowSeconds() * 1000.0)};
      if (play != nullptr && play->coopGame() && coop.connected() && coop.isHost()) {
        if (!coopHostWorld) {
          coopHostWorld.emplace(online.profile().name(), std::string{});
          coopHostWorld->setRoam(coop.coopRoam().value_or(game::coop::CoopRoam::Free));
          coopHostWorld->restoreSeats(std::exchange(coopSeatsKept, {}));
          play->gameSession().setRoamsFree(coopHostWorld->roam() == game::coop::CoopRoam::Free);
        }
        coopHostWorld->setGroupMaps([play](std::string_view to) { return play->coopGroupMap(to); });
        // A guest that picked its save while the game is under way gets the host's world as it is
        // now (#356): its game starts there, and it gets its bridge below as the others did.
        for (const game::coop::PlayerId id : coop.guestsWaitingForWorld()) {
          ReportSave saved;
          const auto world = play->reportSave(saved);
          if (!world) {
            // Nothing to save at this moment (a scene, a load): the next frame tries again.
            continue;
          }
          if (auto sent = coop.sendJoinInProgress(id, *world); !sent) {
            core::logWarning("coop: player {} could not join the game under way: {}", id,
                             sent.error().message);
          }
        }
        // Every guest in that was sent the host's world gets its bridge: the session's registry
        // takes the id its link welcomed it with.
        for (const CoopConnection::Guest& guest : coopGuestsIn) {
          if (std::ranges::any_of(
                  coopPeers, [&](const CoopPeer& peer) { return peer.link == guest.generation; }) ||
              !coop.guestStarted(guest.id)) {
            continue;
          }
          const std::string name = guest.link->remoteName();
          const std::string partner{coop.partnerSpeciesOf(guest.id)};
          coopLeftBodies.erase(guest.id);
          const auto joined = coopHostWorld->join(name, partner, joinedAt, guest.id);
          if (joined != guest.id) {
            core::logError("coop: the session could not take player {} as its link welcomed it",
                           guest.id);
            continue;
          }
          auto controller = std::make_unique<NetworkFieldController>();
          NetworkFieldController* raw = controller.get();
          if (!players.addGuest(guest.id, name.empty() ? "Guest" : name, std::move(controller),
                                PlayerLink::Connected)) {
            core::logError("coop: the player registry rejected guest slot {}", guest.id);
            coopHostWorld->leave(guest.id);
            continue;
          }
          CoopPeer peer{.id = guest.id,
                        .link = guest.generation,
                        .name = name,
                        .partner = partner,
                        .controller = raw,
                        .ownController = nullptr,
                        .bridge = std::make_unique<CoopGameplayBridge>(*guest.link, *raw),
                        .label = coopPlayerLabel(guest.id, name),
                        .attachFailed = nullptr};
          // From here the bridge alone reads the link; the lobby draining it too starved the
          // bridge of snapshots and guest commands (remote players drew as bare shadows).
          coop.handLinkToPlay(guest.generation);
          if (const std::string mode = coop.saveModeOf(guest.id);
              !mode.empty() && mode != play->modeId()) {
            coopHud.notice(CoopPlayerOtherVariantText, peer.label);
          } else if (coop.joinedLate(guest.id)) {
            // Joined or back after the game began (#356): the host's players hear it.
            coopHud.notice(CoopJoinedText, peer.label);
          }
          core::logInfo("coop: guest commands now drive player {} in the host field", guest.id);
          coopPeers.push_back(std::move(peer));
        }
        std::ranges::sort(coopPeers, {}, &CoopPeer::id);
        std::vector<game::coop::PlayerId> coopSeats = coop.connection().held();
        for (const CoopConnection::Guest& guest : coopGuestsIn) {
          coopSeats.push_back(guest.id);
        }
        coopHostWorld->keepSeats(coopSeats);
      } else if (play != nullptr && play->coopGame() && coop.connected() && coopPeers.empty() &&
                 coop.link() != nullptr) {
        auto controller = std::make_unique<NetworkFieldController>();
        NetworkFieldController* raw = controller.get();
        CoopPeer peer{.id = game::coop::HostPlayerId,
                      .link = coop.linkGeneration(),
                      .name = coop.remoteName(),
                      .partner = std::string{coop.remotePartnerSpecies()},
                      .controller = raw,
                      .ownController = std::move(controller),
                      .bridge = std::make_unique<CoopGameplayBridge>(*coop.link(), *raw),
                      .label = coopPeerLabel(false, coop.remoteName()),
                      .attachFailed = nullptr};
        coopGuestWorld.emplace(coop.link()->localPlayer());
        // Together the group goes where the host goes: the guest takes no exit of its own. In free
        // roam it goes where it likes, but a group map only while the host is there (#450).
        const bool freeRoam = coop.coopRoam() == game::coop::CoopRoam::Free;
        play->scene().field().holdExits(!freeRoam);
        if (freeRoam) {
          play->setCoopMapGate([&coopGuestWorld, play](std::string_view to) {
            const auto& roster = coopGuestWorld->roster();
            return coopMapOpenToGuest(play->coopGroupMap(to), roster ? &*roster : nullptr, to);
          });
        }
        core::logInfo("coop: joined the host's session as player {}", coop.link()->localPlayer());
        coop.handLinkToPlay();
        coopPeers.push_back(std::move(peer));
      }
      // Each guest and its partner in the host's field, in every game the bridges serve. The field
      // says what is missing (a pointer to the last game could match a new one at its address).
      // One guest a frame: loading its models takes a while on a slow machine, and the links of
      // the others must still hear from the host in between.
      if (play != nullptr && coop.isHost()) {
        for (CoopPeer& peer : coopPeers) {
          if (const game::coop::PlayerRecord* record =
                  coopHostWorld ? coopHostWorld->authority().find(peer.id) : nullptr;
              record != nullptr && !record->partnerSpecies.empty() &&
              record->partnerSpecies != peer.partner) {
            peer.partner = record->partnerSpecies;
            peer.attachFailed = nullptr;
          }
          if (peer.attachFailed == play) {
            continue;
          }
          const game::field::Field& field = play->scene().field();
          // In free roam the host's field holds only the guests on its map (#450).
          if (coopHostWorld && !coopHostWorld->bodyWanted(peer.id, field.mapId())) {
            if (field.player(peer.id) && !play->battleScreen().active()) {
              play->scene().removeCoopPlayer(peer.id);
            }
            continue;
          }
          const bool partnerMissing =
              !peer.partner.empty() && (!field.partner(peer.id) ||
                                        play->scene().coopPartnerSpecies(peer.id) != peer.partner);
          if (!field.player(peer.id) || partnerMissing) {
            if (auto added = play->scene().addCoopGuest(peer.id, peer.partner); !added) {
              core::logError("coop: could not add player {} to the field: {}", peer.id,
                             added.error().message);
              peer.attachFailed = play;
            }
            break;
          }
        }
      }
      const net::Millis coopNow{static_cast<std::int64_t>(platform->nowSeconds() * 1000.0)};
      for (CoopPeer& peer : coopPeers) {
        peer.bridge->poll(coopNow);
        for (const game::coop::Message& message : peer.bridge->takeWorldMessages()) {
          if (coopHostWorld) {
            coopHostWorld->receive(peer.id, message, coopNow);
          } else if (coopGuestWorld) {
            coopGuestWorld->receive(message);
          }
        }
      }
      // A guest whose host went quiet (a long load there) says it waits for it, not a frozen
      // screen.
      if (play != nullptr && !coop.isHost() && !coopPeers.empty() &&
          coopHostWait.due(coopPeers.front().bridge->worldQuietFor(coopNow), coopNow)) {
        coopHud.notice(CoopWaitingHostText, coopPeers.front().label);
      }
      if (play != nullptr && fieldNotice && !play->fadeProtected()) {
        coopHud.noticeNext(fieldNotice->key, fieldNotice->peer, CoopFieldNoticeSeconds);
        fieldNotice.reset();
      }
      if (play != nullptr && guestHome.active() && platform->nowSeconds() >= guestHomeCheckAt) {
        guestHomeCheckAt = platform->nowSeconds() + 1.0;
        bringGuestHome(*play, false);
      }
      // clock.c: tickPlaytime runs every frame the game loop runs, under the menus and in battles
      // (measured: 140 frames in 420 vblanks with the bag's options open, 100 in 307 in a battle)
      // and not under the pause (none in 476 vblanks) or a movie, which return above.
      if (play != nullptr) {
        play->countPlayTime(TickSeconds / ticksPerTick);
      }
      PlayerCommands commands;
      WalkOrder walk;
      input::Vector2 move{0.0F, 0.0F};
      bool clickWalksAway = false;
      // A click walks the player only while the mouse is the walk control and nothing holds him (a
      // talk, a battle, a gym course, a screen). Elsewhere the click belongs to whatever is in
      // front (a page, a menu, an option) and must not start a walk once it closes.
      const bool pointerWalks = play != nullptr && walkControl.control() == WalkControl::Mouse &&
                                !(*ui)->capturesInput() && play->walksByPointer();
      if (!pointerWalks) {
        mouse.release();
      }
      if (play != nullptr && (!(*ui)->capturesInput() || panelWalks) && !pauseBox.paused()) {
        move = input.vector("move_left", "move_right", "move_up", "move_down");
        // Up gives a negative y; the field's y points away from the camera.
        walk = walkOrderOf(
            walkControl.control(),
            {.keys = {move.x, -move.y},
             .clicked = pointerWalks ? mouse.take() : std::nullopt,
             .steered = pointerWalks
                            ? mouse.steer(
                                  play->scene(),
                                  glm::vec2{static_cast<float>((*renderer)->targetExtent().width),
                                            static_cast<float>((*renderer)->targetExtent().height)})
                            : std::nullopt});
        // A route's click on the ground walks there whatever walks the player (Autotest).
        if (autotest && !walk.moveTarget) {
          walk.moveTarget = autotest->takeWalkOrder();
        }
        clickWalksAway = walk.moveTarget &&
                         !MouseSteering::pressesInPlace(*walk.moveTarget,
                                                        play->scene().field().player().position);
        players.localController().sample(input, walk, move, clickWalksAway);
        commands = players.next(HostPlayerId, ticksRun).value_or(PlayerCommands{});
        play->pressStory(commands, input);
      } else {
        mouse.release();
        if (play != nullptr) {
          players.localController().neutral();
          commands = players.next(HostPlayerId, ticksRun).value_or(PlayerCommands{});
        }
      }
      if (play != nullptr) {
        // The battle's document holds the input, but not the finisher's button nor the quick
        // battle's switch.
        if (play->battleSpeedMoment().fighting && input.wasPressed(BattleSpeedAction)) {
          battleSpeed.press();
        }
        play->pressBattle(input);
        coopBattles.press(input);
        coopTrades.press(input, *play);
        coopDuels.press(input, *play);
        play->pressItemKeeper(input);
        play->pressPartnerMenu(input);
        play->pressDestinationChoice(input);
        play->pressCurling(input);
        // Each guest in play moves its own player in the host's field (#352).
        std::vector<GuestFieldIntent> guestIntents;
        if (coop.isHost()) {
          for (const CoopPeer& peer : coopPeers) {
            guestIntents.push_back(
                {.id = peer.id,
                 .input = players.next(peer.id, ticksRun).value_or(PlayerCommands{}).field});
          }
        }
        const bool coopLinked = !coopPeers.empty() && coop.connected();
        if (coopLinked && !coop.isHost()) {
          if (auto sent = coopBridge()->sendLocalField(commands); !sent) {
            core::logWarning("coop: could not send field input: {}", sent.error().message);
          }
        }
        if (coopGuestWorld && coopLinked) {
          applyCoopMove(play->scene(), *coopGuestWorld, play->ownDeathHoldsMap());
          if (coopGuestWorld->takeZoneChange()) {
            coopHud.notice(CoopHostChangedZoneText, coopLabelOf(game::coop::HostPlayerId));
          }
        }
        play->tick(commands, guestIntents);
        if (coopLinked) {
          std::vector<CoopOutgoing> outgoing;
          if (coopHostWorld) {
            coopHostWorld->setPartner(game::coop::HostPlayerId,
                                      std::string{play->partnerSpecies()});
            std::vector<game::coop::PlayerId> fighters = coopBattles.fighting();
            if (play->battleScreen().active()) {
              fighters.push_back(game::coop::HostPlayerId);
            }
            coopHostWorld->setBattle(std::move(fighters));
            outgoing = coopHostWorld->tick(play->scene().field(), play->scene().mapSerial(),
                                           play->scene().mapArrival().exit, coopNow);
            const auto away = coopHostWorld->away(play->scene().field().mapId());
            for (const game::field::PlayerId id : play->scene().coopPlayers()) {
              play->scene().showCoopGuest(id, !std::ranges::contains(away, id));
            }
          } else if (coopGuestWorld) {
            coopGuestWorld->setFighting(play->battleScreen().active());
            if (auto state = coopGuestWorld->report(
                    play->scene().field(), play->scene().movingCoopSelf(), ticksRun,
                    play->ownDeathHoldsMap() || play->scene().stage().sceneryHidden,
                    sceneClipsOf(*play, play->heldForCoopBattle()))) {
              outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*state)});
            }
            if (auto form = coopGuestWorld->partnerForm(play->partnerSpecies(), ticksRun)) {
              outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*form)});
            }
            if (auto npcs = coopGuestWorld->leadNpcs(play->scene().field(), ticksRun)) {
              outgoing.push_back({.to = game::coop::HostPlayerId, .message = std::move(*npcs)});
            }
          }
          // The world's interactions (#357): what this game changed of the shared world, and the
          // others' changes into it, through the host.
          CoopWorldView worldView = play->takeCoopWorld();
          CoopWorldShare worldShare = coopHostWorld    ? coopHostWorld->share(worldView)
                                      : coopGuestWorld ? coopGuestWorld->share(worldView)
                                                       : CoopWorldShare{};
          applyCoopMapEdits(play->scene(), worldShare.mapEdits);
          play->followCoopFacts(worldShare.facts, worldShare.ownFacts);
          outgoing.insert(outgoing.end(), std::make_move_iterator(worldShare.out.begin()),
                          std::make_move_iterator(worldShare.out.end()));
          // Each message goes to the player it is for: a guest's own bridge on the host, the
          // host's on a guest.
          for (const CoopOutgoing& message : outgoing) {
            const auto peer = std::ranges::find_if(coopPeers, [&](const CoopPeer& candidate) {
              return !coop.isHost() || candidate.id == message.to;
            });
            if (peer == coopPeers.end()) {
              continue;
            }
            if (auto sent = peer->bridge->send(message.message); !sent) {
              core::logWarning("coop: could not send to player {}: {}", message.to,
                               sent.error().message);
            }
          }
        }
        if (coopLinked && coop.isHost()) {
          std::vector<CoopSyncPeer> watched;
          for (CoopPeer& peer : coopPeers) {
            watched.push_back({.id = peer.id, .bridge = peer.bridge.get()});
          }
          for (const std::string& line :
               coopSync.hostTick(play->scene().field(), coopWorldTick, watched, coopNow,
                                 coopHostWorld ? &coopHostWorld->authority() : nullptr)) {
            core::logInfo("coop sync: {}", line);
          }
        } else if (coopLinked && coopGuestWorld) {
          const auto presented = coopBridge()->presentedWorld(coopNow);
          coopSync.guestTick(play->scene().field(), presented ? &*presented : nullptr,
                             coopGuestWorld->self(), *coopBridge(), ticksRun);
        }
        // One clock for the world, the host's, with its weather (#455), and who of the players
        // trains (#365).
        if (coopLinked && coop.isHost()) {
          std::vector<CoopTrainingPeer> trainees;
          for (CoopPeer& peer : coopPeers) {
            trainees.push_back({.id = peer.id, .bridge = peer.bridge.get()});
          }
          coopTraining.shareWeather(play->scene().weatherRoll());
          coopTraining.hostTick(play->gameSession(), play->trainingCourse(), trainees, TickSeconds,
                                play->asleep());
        } else if (coopLinked && coopGuestWorld) {
          coopTraining.guestTick(play->gameSession(), play->trainingCourse(),
                                 coopGuestWorld->self(), *coopBridge(), TickSeconds,
                                 play->asleep());
          play->scene().followWeather(coopTraining.hostWeather());
        }
        play->setGymGate(coopLinked && (coop.isHost() || coopGuestWorld) ? &coopTraining : nullptr);
        // An event starts once in the shared world: the NPCs in the others' events are left be.
        if (coopLinked && (coop.isHost() || coopGuestWorld)) {
          const std::string_view eventMap = play->scene().field().mapId();
          const std::optional<CoopEvent> ownEvent =
              play->eventNpc().and_then([&](std::int32_t npc) -> std::optional<CoopEvent> {
                if (!std::in_range<std::uint16_t>(npc)) {
                  return std::nullopt;
                }
                return CoopEvent{.mapId = std::string{eventMap},
                                 .npc = static_cast<std::uint16_t>(npc)};
              });
          game::coop::PlayerId self = game::coop::HostPlayerId;
          if (coop.isHost()) {
            std::vector<CoopEventPeer> others;
            for (CoopPeer& peer : coopPeers) {
              others.push_back({.id = peer.id, .bridge = peer.bridge.get()});
            }
            coopEvents.hostTick(ownEvent, others);
          } else {
            self = coopGuestWorld->self();
            coopEvents.guestTick(ownEvent, self, *coopBridge());
          }
          play->leaveNpcsBe(coopEvents.heldByOthers(self, eventMap));
        }
        if (coopLinked && play->sleepWaitsForWorld() != coopSleepWaitShown) {
          coopSleepWaitShown = !coopSleepWaitShown;
          if (coopSleepWaitShown) {
            coopHud.notice(CoopSleepWaitText, {}, CoopSleepWaitSeconds);
          }
        }
        if (coopLinked && coopTraining.takeClockNotice()) {
          coopHud.notice(CoopTrainingClockText);
        }
        if (const auto notice = coopTraining.takeNotice(); coopLinked && notice) {
          coopHud.notice(notice->text, notice->label);
        }
        // Who stands on this game's map: the host's authority, or a guest's newest snapshot.
        const std::string& coopMap = play->scene().field().mapId();
        std::vector<game::coop::PlayerId> coopHere =
            !coopLinked     ? std::vector<game::coop::PlayerId>{}
            : coopHostWorld ? coopHostWorld->playersOn(coopMap)
                            : coopBridge()->playersOn(coopMap);
        // A map a guest leads, shared with another guest: its battles run on the lead's game.
        CoopLeadBattles::Part leadPart = CoopLeadBattles::Part::None;
        if (coopLinked && coopGuestWorld) {
          const bool changing = play->scene().field().mapChangePending();
          leadPart = coopLeadBattles.update(
              {.self = coopGuestWorld->self(),
               .roamsFree = coop.coopRoam() == game::coop::CoopRoam::Free,
               .map = changing ? std::string_view{} : std::string_view{coopMap},
               .lead = coopGuestWorld->leadOf(coopMap),
               .hostHere = coopGuestWorld->hostOn(coopMap),
               .shared = coopGuestWorld->sharesMap(coopMap),
               .guests = coopGuestWorld->otherGuests(),
               .busy = play->battleScreen().active() || coopBattles.runsBattle() ||
                       coopBattles.followsBattle(),
               .waiting = coopBattles.followsBattle()},
              coopGuestWorld->takeLeadBattles(), coopNow,
              [&](const game::coop::Message& message) { return coopBridge()->send(message); });
          if (coopLeadBattles.takeRunnerLost()) {
            coopBattles.hostLeft(play);
          }
          for (const game::coop::PlayerId gone : coopLeadBattles.takeGone()) {
            coopBattles.guestLeft(gone);
          }
          if (leadPart != CoopLeadBattles::Part::None) {
            coopHere = coopGuestWorld->playersOn(coopMap);
            while (coopBridge()->receiveBattle()) {
            }
          }
        }
        if (const auto fell = std::exchange(coopFell, std::nullopt)) {
          if (!coopLinked || !coop.isHost()) {
            core::logWarning("coop fell: only the host of a co-op game runs its battles");
          } else if (!play->battleScreen().defeatAlly(*fell)) {
            core::logWarning("coop fell: player {} has no partner in a running battle", *fell);
          } else {
            core::logInfo("coop fell: player {}'s partner falls", *fell);
          }
        }
        coopBattles.setEngagements(coopHostWorld &&
                                           coopHostWorld->roam() == game::coop::CoopRoam::Free
                                       ? &coopHostWorld->engagements()
                                       : nullptr);
        const bool roamShared = coopGuestWorld && coop.coopRoam() == game::coop::CoopRoam::Free &&
                                coopGuestWorld->sharesMap(play->scene().field().mapId());
        coopBattles.setRoamShared(roamShared);
        play->battleScreen().setNpcsMirrored(roamShared &&
                                             !coopGuestWorld->leads(play->scene().field().mapId()));
        coopBattles.setSessionLevel(coopGuestWorld && coop.coopDifficulty()
                                        ? std::optional{coopLevelOf(*coop.coopDifficulty())}
                                        : std::nullopt);
        coopBattles.tick(*play,
                         leadPart != CoopLeadBattles::Part::None ? coopLeadBattles.peers()
                         : coopLinked                            ? coopBattlePeers()
                                                                 : std::vector<CoopBattles::Peer>{},
                         !coopLinked ? CoopBattles::Role::None
                         : coop.isHost() || leadPart == CoopLeadBattles::Part::Lead
                             ? CoopBattles::Role::Host
                             : CoopBattles::Role::Guest,
                         coopGuestWorld ? coopGuestWorld->self() : game::coop::HostPlayerId,
                         coopHere, coopLabelOf);
        if (auto notice = coopBattles.takeNotice()) {
          coopHud.notice(*notice);
        }
        if (auto fought = coopBattles.takeEnemiesRunHere(); fought && coopGuestWorld) {
          coopGuestWorld->noteFought(*fought);
        }
        // The trades: on the host, where every player of the session stands; a battle on the
        // host's map keeps everyone there busy (they fight or watch it).
        std::vector<game::coop::TradePlace> tradeWorld;
        if (coopLinked && coopHostWorld) {
          const bool battling = play->battleScreen().active();
          const std::string hostMap =
              play->scene().field().mapChangePending() ? std::string{} : coopMap;
          for (const game::coop::PlayerRecord& record : coopHostWorld->authority().players()) {
            std::string map = record.id == game::coop::HostPlayerId ? hostMap
                              : record.pose                         ? record.pose->mapId
                                                                    : std::string{};
            // A player on a gym course trains on until its session ends (#365).
            const bool busy =
                (battling && !map.empty() && map == hostMap) || coopTraining.training(record.id);
            tradeWorld.push_back({.player = record.id, .map = std::move(map), .busy = busy});
          }
        }
        // The host routes each guest's trade messages through that guest's link (two guests
        // trade through the host); a guest's one link goes to the host.
        std::vector<CoopTradeLink> tradeLinks;
        if (coopLinked) {
          for (const CoopPeer& peer : coopPeers) {
            tradeLinks.push_back({.player = coop.isHost() ? peer.id : game::coop::HostPlayerId,
                                  .bridge = peer.bridge.get()});
          }
        }
        coopTrades.tick(*play, tradeLinks,
                        !coopLinked     ? CoopTrades::Role::None
                        : coop.isHost() ? CoopTrades::Role::Host
                                        : CoopTrades::Role::Guest,
                        coopGuestWorld ? coopGuestWorld->self() : game::coop::HostPlayerId,
                        tradeWorld, coopLabelOf);
        if (auto notice = coopTrades.takeNotice()) {
          coopHud.notice(notice->key, coopLabelOf(notice->player));
        }
        // The duels: on the host, what keeps each player of the session from one. A guest's own
        // game judges its sleep and rebirth; the host sees its battles and gym courses.
        std::vector<game::coop::DuelPlace> duelWorld;
        for (const game::coop::TradePlace& place : tradeWorld) {
          duelWorld.push_back({.player = place.player,
                               .map = place.map,
                               .block = place.player == game::coop::HostPlayerId
                                            ? CoopDuels::localBlock(*play)
                                        : place.busy && coopTraining.training(place.player)
                                            ? game::coop::DuelBlock::Busy
                                        : place.busy ? game::coop::DuelBlock::Battling
                                                     : game::coop::DuelBlock::None});
        }
        coopDuels.tick(*play, tradeLinks,
                       !coopLinked     ? CoopDuels::Role::None
                       : coop.isHost() ? CoopDuels::Role::Host
                                       : CoopDuels::Role::Guest,
                       coopGuestWorld ? coopGuestWorld->self() : game::coop::HostPlayerId,
                       duelWorld, coopLabelOf);
        if (auto notice = coopDuels.takeNotice()) {
          coopHud.notice(notice->key, coopLabelOf(notice->player));
        }
        if (coopLinked && coop.isHost() && ticksRun % 3 == 0) {
          // One capture of the world for every guest, each told the newest of its own commands
          // the host took.
          const std::string& mapId = play->scene().field().mapId();
          auto snapshot = makeCoopSnapshot(play->scene().field(), mapId, ++coopWorldTick, 0,
                                           coopHostWorld ? coopHostWorld->away(mapId)
                                                         : std::vector<game::coop::PlayerId>{},
                                           sceneClipsOf(*play, play->battleScreen().active()));
          if (snapshot) {
            for (CoopPeer& peer : coopPeers) {
              snapshot->acknowledgedCommand = peer.controller->latestSequence().value_or(0);
              if (auto sent = peer.bridge->sendHostSnapshot(*snapshot); !sent) {
                core::logWarning("coop: could not send world snapshot to player {}: {}", peer.id,
                                 sent.error().message);
              }
            }
          } else {
            core::logWarning("coop: could not capture world snapshot: {}",
                             snapshot.error().message);
          }
          if (coopHostWorld) {
            for (const CoopOutgoing& relay : coopHostWorld->mapPlayers(coopNow)) {
              const auto peer = std::ranges::find(coopPeers, relay.to, &CoopPeer::id);
              if (peer == coopPeers.end()) {
                continue;
              }
              if (auto sent = peer->bridge->send(relay.message); !sent) {
                core::logWarning("coop: could not send map players to player {}: {}", relay.to,
                                 sent.error().message);
              }
            }
          }
        }
        if (trace) {
          trace->write(play->traceFrame(ticksRun, input));
        }
      }
      input.endTick();
      ++ticksRun;
    }
    phases.mark(FramePhases::Ticks, platform->nowSeconds());
    step.logicTook(phases.seconds(FramePhases::Ticks), ticks / ticksPerTick);
    if (control) {
      control->afterFrame(ticksRun);
      for (const ControlReply& reply : control->takeReplies()) {
        controlSocket->send(reply.client, reply.line);
      }
    }

    for (const ui::UiCommand& command : (*ui)->takeCommands()) {
      // The settings' Select entry (Android's DS panel): the same press as Select on a gamepad (the
      // options page).
      if (command.name == "ds_select") {
        (*ui)->hide("ds_settings");
        input.handle(platform::GamepadButtonChanged{
            .id = input::touch::TouchPadId, .button = platform::GamepadButton::Back, .down = true});
        input.handle(platform::GamepadButtonChanged{.id = input::touch::TouchPadId,
                                                    .button = platform::GamepadButton::Back,
                                                    .down = false});
        continue;
      }
      // The DS panel's debug entry opens the developer menu, as its chord does (Ctrl+Shift+F9; a
      // phone has no keyboard).
      if (command.name == "open_dev_menu") {
        // Pressed on purpose from the settings: the same toggle the chord makes.
        if (PlaySession* play = flow.playing(); play != nullptr && !play->devMenuOpen()) {
          (*ui)->hide("ds_settings");
          play->toggleDevMenu();
        }
        continue;
      }
      // The rooms screens' steps (the UI API's online namespace), first: the room steps the co-op
      // lobby also takes (coop_host, coop_join with a code, coop_ready, coop_start) reach it
      // through the rooms' backend, or the sample rooms. Readying as a guest or starting as the
      // host picks a save first, over the room (it shows again when the save is chosen or the slots
      // are left).
      if (const std::string* text = std::get_if<std::string>(&command.value); online.handle(
              command.name, text != nullptr ? *text : std::string{},
              std::holds_alternative<bool>(command.value) && std::get<bool>(command.value),
              platform->nowSeconds())) {
        if (coop.takeGuestProfileRequest() || coop.takeStartRequested()) {
          (*ui)->hide(OnlineRoomDocument);
          static_cast<void>(title.handle(ui::UiCommand{.name = "continue", .value = {}}));
        }
        if (command.name == "online_close" && flow.playing() == nullptr) {
          // Back from the online screens to the title's menu, on its multiplayer entry.
          for (const std::string_view document : OnlineDocuments) {
            (*ui)->hide(document);
          }
          title.show();
        }
        if (const std::optional<bool> open = coop.takeOpenToJoinChange()) {
          userSettings.coopOpenToJoin = *open;
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          (*ui)->setSetting(CoopOpenToJoinSetting, *open);
        }
        if (const std::optional<game::coop::CoopRoam> roam = coop.takeRoamChange()) {
          userSettings.coopRoam = std::string{coopRoamName(*roam)};
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          (*ui)->setSetting(CoopRoamSetting, *userSettings.coopRoam);
        }
        if (online.takeProfileChanged()) {
          online.profile().store(userSettings);
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          applyOnlineProfile();
        }
        screens::publish(**ui, online.settings(), "online.revision");
        continue;
      }
      // The title menu's cooperative room actions belong to CoopScreen. Dispatch them before
      // generic UI add-ons and option handlers so they cannot be consumed or reported as unknown.
      // coop_open_to_join is the pause menu's option too: its handler below saves it.
      if ((command.name == CoopOpenCommand || command.name == CoopHostCommand ||
           command.name == CoopJoinCommand || command.name == CoopConnectCommand ||
           command.name == CoopCloseCommand || command.name == CoopReadyCommand ||
           command.name == CoopStartCommand) &&
          coop.handle(command)) {
        if (coop.takeGuestProfileRequest() || coop.takeStartRequested()) {
          static_cast<void>(title.handle(ui::UiCommand{.name = "continue", .value = {}}));
        }
        continue;
      }
      if (uiAddons.handle(command)) {
        continue;
      }
      if (PlaySession* play = flow.playing();
          play != nullptr && play->refusesFixedOption(command)) {
        continue;
      }
      // The options the documents apply by themselves: shop extras, art fixes, widescreen pictures
      // (the movies read it as each starts), developer tools.
      if (changeUiToggle(command, **ui, userSettings, settingsFile)) {
        continue;
      }
      if (command.name == DevMenuRunCommand) {
        // The developer menu's console line, only while that menu is open over a game and only the
        // commands the menu offers.
        const std::string* line = std::get_if<std::string>(&command.value);
        const PlaySession* play = flow.playing();
        if (line == nullptr || play == nullptr || !play->devMenuOpen() ||
            !devMenuLineAllowed(*line)) {
          core::logWarning("game: developer menu: refused {}",
                           line != nullptr ? *line : std::string{"?"});
        } else if (auto ran = (*scripts)->runString(*line, "dev_menu"); !ran) {
          core::logWarning("game: developer menu: {}", ran.error().message);
        } else {
          core::logInfo("game: developer menu: {}", *line);
        }
        continue;
      }
      // The opening's questions and naming take the UI API's story commands.
      if (interview && interview->handle(command)) {
        continue;
      }
      if (flow.playing() != nullptr && coopBattles.handle(command)) {
        continue;
      }
      if (flow.playing() != nullptr && coopTrades.handle(command)) {
        continue;
      }
      if (flow.playing() != nullptr && coopDuels.handle(command)) {
        continue;
      }
      if (flow.playing() != nullptr && flow.playing()->handle(command)) {
        continue;
      }
      if (command.name == ChibiStyleSetting) {
        // The chibi style, from the title's options or the game's (chibi_style.hpp).
        const ChibiMode mode = chibiMode.change(command.value);
        if (PlaySession* play = flow.playing()) {
          play->scene().setChibiMode(mode);
        }
        (*ui)->setSetting(ChibiStyleSetting, std::string{chibiModeName(mode)});
        continue;
      }
      if (graphics.handle(command, **ui)) {
        continue;
      }
      if (volumes.handle(command, **ui)) {
        continue;
      }
      if (command.name == HdScenerySetting) {
        const bool on = hdScenery.change(command.value);
        if (PlaySession* play = flow.playing()) {
          play->scene().setHdScenery(on);
        }
        (*ui)->setSetting(HdScenerySetting, on);
        continue;
      }
      if (command.name == AutosaveSetting) {
        // The autosave option from the title's options; the game's own are PlaySession's.
        changeAutosave(command.value, **ui, userSettings, settingsFile);
        continue;
      }
      if (command.name == BattleSpeedSetting) {
        battleSpeed.change(command.value);
        (*ui)->setSetting(BattleSpeedSetting, std::string{battleSpeedName(battleSpeed.speed())});
        continue;
      }
      if (command.name == GymSessionsSetting) {
        // Batch training, from the title's options or the game's.
        if (const double* number = std::get_if<double>(&command.value)) {
          userSettings.gymSessions =
              static_cast<int>(std::clamp(std::round(*number), static_cast<double>(GymSessionsMin),
                                          static_cast<double>(GymSessionsMax)));
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing()) {
            play->setGymSessions(gymSessions());
          }
        }
        (*ui)->setSetting(GymSessionsSetting, static_cast<double>(gymSessions()));
        continue;
      }
      if (command.name == DifficultySetting) {
        // The difficulty (rule_options.hpp), from the title's options or the game's: normal, easy
        // or hard; anything else changes nothing.
        if (const std::string* level = std::get_if<std::string>(&command.value);
            level != nullptr &&
            (*level == DifficultyNormal || *level == DifficultyEasy || *level == DifficultyHard)) {
          userSettings.difficulty = *level;
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing()) {
            play->applyPlayOptions();
          }
        }
        (*ui)->setSetting(DifficultySetting,
                          userSettings.difficulty.value_or(std::string{DifficultyNormal}));
        continue;
      }
      if (command.name == ShopJobModeSetting) {
        if (const std::string* mode = std::get_if<std::string>(&command.value)) {
          changeShopJobMode(*mode);
        }
        continue;
      }
      if (command.name == BattleSystemSetting) {
        const std::string* name = std::get_if<std::string>(&command.value);
        if (PlaySession* play = flow.playing(); play != nullptr && name != nullptr) {
          play->changeBattleSystem(*name);
        }
        continue;
      }
      if (command.name == CoopOpenToJoinSetting) {
        if (const bool* open = std::get_if<bool>(&command.value)) {
          userSettings.coopOpenToJoin = *open;
          coop.setOpenToJoin(*open);
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
        }
        (*ui)->setSetting(CoopOpenToJoinSetting, userSettings.coopOpenToJoin.value_or(true));
        continue;
      }
      if (command.name == CoopRoamSetting) {
        if (const std::string* name = std::get_if<std::string>(&command.value);
            name != nullptr && (*name == CoopRoamTogether || *name == CoopRoamFree)) {
          userSettings.coopRoam = *name;
          coop.setCoopRoam(coopRoamOf(*name));
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
        }
        (*ui)->setSetting(
            CoopRoamSetting,
            std::string{coopRoamName(coopRoamOf(userSettings.coopRoam.value_or(std::string{})))});
        continue;
      }
      if (command.name == CoopDifficultySetting) {
        // The co-op difficulty (play_session.hpp): off, standard or hard; anything else changes
        // nothing.
        if (const std::string* level = std::get_if<std::string>(&command.value);
            level != nullptr && (*level == CoopDifficultyOff || *level == CoopDifficultyStandard ||
                                 *level == CoopDifficultyHard)) {
          userSettings.coopDifficulty = *level;
          coop.setCoopDifficulty(coopDifficultyOf(coopLevelOf(userSettings.coopDifficulty)));
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing()) {
            play->applyPlayOptions();
          }
        }
        (*ui)->setSetting(CoopDifficultySetting,
                          std::string{coopLevelName(coopLevelOf(userSettings.coopDifficulty))});
        continue;
      }
      if (command.name == RoamingRareChanceSetting) {
        if (const std::string* chance = std::get_if<std::string>(&command.value);
            chance != nullptr && roamingRareStep(*chance) == *chance) {
          userSettings.roamingRareChance = *chance;
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing()) {
            play->applyPlayOptions();
          }
        }
        (*ui)->setSetting(RoamingRareChanceSetting,
                          std::string{roamingRareStep(userSettings.roamingRareChance)});
        continue;
      }
      if (command.name == BattleStartStanceSetting) {
        if (const std::string* stance = std::get_if<std::string>(&command.value);
            stance != nullptr && screens::stanceName(startStanceOf(*stance)) == *stance) {
          userSettings.battleStartStance = *stance;
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing()) {
            play->applyPlayOptions();
          }
        }
        (*ui)->setSetting(
            BattleStartStanceSetting,
            std::string{screens::stanceName(startStanceOf(userSettings.battleStartStance))});
        continue;
      }
      if (command.name == WalkControlSetting) {
        PlaySession* play = flow.playing();
        walkControl.change(command.value, play != nullptr ? &play->scene().field() : nullptr);
        (*ui)->setSetting(WalkControlSetting, std::string{walkControlName(walkControl.control())});
        mouse.release();
        continue;
      }
      if (command.name == WeatherSetting) {
        // The weather (an engine improvement): shown or hidden at once, on the title screen too.
        if (const bool* shown = std::get_if<bool>(&command.value)) {
          userSettings.weather = *shown;
          graphics.release(GraphicsKnob::Weather);
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing(); play != nullptr) {
            play->scene().setWeatherEnabled(*shown);
          }
        }
        (*ui)->setSetting(WeatherSetting,
                          userSettings.weather.value_or(userSettings.weatherDefault));
        continue;
      }
      if (command.name == SeasonsSetting) {
        // The seasons (an engine improvement): shown or hidden at once, on the title screen too.
        if (const bool* shown = std::get_if<bool>(&command.value)) {
          userSettings.seasons = *shown;
          if (settingsFile) {
            saveUserSettings(*settingsFile, userSettings);
          }
          if (PlaySession* play = flow.playing(); play != nullptr) {
            play->scene().setSeasonsEnabled(*shown);
          }
        }
        (*ui)->setSetting(SeasonsSetting, userSettings.seasons.value_or(true));
        continue;
      }
      if (flow.playing() == nullptr && titleDevMenu.handle(command)) {
        continue;
      }
      // With no game the options page's rows that only a game applies are kept for the next one.
      if (flow.playing() == nullptr &&
          changeGameToggle(command, **ui, userSettings, settingsFile)) {
        continue;
      }
      if (flow.playing() == nullptr && command.name == VersusCommand) {
        // The arena draws with the smooth motion setting, as a game does (PlaySession).
        versus.setSmoothMotion(userSettings.smoothMotion.value_or(true));
        versus.setBoostedMoves(userSettings.boostedTechniques.value_or(true));
        if (versus.open()) {
          title.hide();
        }
        continue;
      }
      if (flow.playing() == nullptr && versus.handle(command)) {
        continue;
      }
      if (flow.playing() == nullptr && title.handle(command)) {
        if (const auto start = title.takeStart()) {
          // The host's own save, picked for the room's start: that game is the co-op one.
          bool hostsCoop = false;
          if (coop.selectingGuestProfile() || coop.selectingHostStart()) {
            if (!start->load) {
              coop.reportError("choose_saved_game");
              title.show();
              continue;
            }
            auto save = readSaveSlot(files, options, *start->load, start->backup);
            if (!save) {
              coop.reportError(save.error().message);
              title.show();
              continue;
            }
            auto saveText = game::save::writeSaveFile(*save);
            if (!saveText) {
              coop.reportError(saveText.error().message);
              title.show();
              continue;
            }
            if (coop.selectingGuestProfile()) {
              if (auto provided = coop.provideGuestSave(*saveText, *start->load, start->backup);
                  !provided) {
                coop.reportError(provided.error().message);
                title.show();
              }
              continue;
            }
            if (auto sent = coop.sendHostStart(*saveText); !sent) {
              coop.reportError(sent.error().message);
              title.show();
              continue;
            }
            hostsCoop = true;
          }
          if (start->load) {
            // Give the shared save indicator time to render and animate before the synchronous
            // save read starts blocking this loop.
            loadAfterIndicator = *start;
            loadAfterIndicator->coopHost = hostsCoop;
            loadingIndicatorSeconds = 0.0;
            (*ui)->setSetting(SaveIndicatorTextSetting, std::string{LoadingText});
            (*ui)->setSetting(SaveIndicatorOpacitySetting, 1.0);
            (*ui)->setSetting(SaveIndicatorLiftSetting, 0.0);
            (*ui)->setSetting(SaveIndicatorFigureSetting, saveFigure && (*saveFigure)->loaded());
            (*ui)->setSetting(SaveIndicatorShownSetting, true);
            (*ui)->show(SaveIndicatorDocument);
          } else {
            askNewGame(*start);
          }
        }
        continue;
      }
      running = apply(command, **ui, *window, **device, settings, displayChanger, languageChanger,
                      textFontChanger, uiSkinChanger, minimapChanger) &&
                running;
    }
    if (flow.playing() != nullptr && flow.playing()->takeToTitle()) {
      // As the original after its ending (main.c: main): the game is torn down whole and the title
      // screen comes back.
      core::logDebug("[port:save] main (main.c:3522-3527): back to the title screen");
      flow.toTitle();
      screenFade->setDarkness(0.0F);
      screenFade->setWhiteness(0.0F);
      title.showBoot();
    }
    if (std::exchange(coopHostLeft, false) && flow.playing() != nullptr) {
      // The guest's game was the host's world: with the room gone it ends, and the main menu says
      // why (coop_hud.hpp). A link that only dropped (the host did not end the game) goes back to
      // the room at once: its seat waits for it (#356).
      const std::string droppedFrom = coop.droppedFrom();
      core::logInfo("coop: {}", droppedFrom.empty()
                                    ? "the host closed the room, back to the title screen"
                                    : "the link to the host dropped, back to the room");
      coop.leave();
      flow.toTitle();
      screenFade->setDarkness(0.0F);
      screenFade->setWhiteness(0.0F);
      title.show();
      if (droppedFrom.empty()) {
        coopHud.notice(CoopHostLeftText);
      } else {
        coopHud.notice(CoopRejoiningText);
        title.hide();
        online.rejoin(droppedFrom, platform->nowSeconds());
        (*ui)->show(OnlineRoomsDocument, true);
        screens::publish(**ui, online.settings(), "online.revision");
      }
    }
    if (flow.playing() != nullptr && flow.playing()->takeQuitGame()) {
      // The pause menu's quit, confirmed: the game is saved (quickSave, in its handler) and this
      // closes the window, as the title screen's quit does.
      core::logInfo("game: the player saved and quit from the pause menu");
      if (launcherRun) {
        // Android: the app starts again at the launcher instead of closing (android_bridge.hpp).
        if (auto restarted = android::restartToLauncher(); !restarted) {
          core::logWarning("game: back to the launcher: {}", restarted.error().message);
        }
      }
      running = false;
    }
    if (interview) {
      interview->update(gameSeconds, (*renderer)->targetExtent());
      screenFade->setDarkness(interview->fadeLevel());
      if (interview->finished()) {
        PlayStart start = *std::exchange(startAfterInterview, std::nullopt);
        start.choice = interview->choice();
        // The scene's models leave the GPU before the game starts (main.c: unloadNewGameScene).
        (*device)->waitIdle();
        interview.reset();
        beginNewGame(start);
      }
    }
    // Where between the last two ticks the frame is drawn: the clock's, or the control channel's
    // while it holds the logic paused at one (captures of smooth motion).
    const auto drawAlpha =
        static_cast<float>(control && control->drawAlpha() ? *control->drawAlpha() : step.alpha());
    if (flow.playing() == nullptr) {
      versus.update(gameSeconds, drawAlpha, graphics.options());
    }
    if (PlaySession* play = flow.playing()) {
      if (!coopPeers.empty() && coop.connected() && coopGuestWorld) {
        const net::Millis drawnAt{static_cast<std::int64_t>(platform->nowSeconds() * 1000.0)};
        auto presented = coopBridge()->presentedWorld(drawnAt);
        // A duel this guest does not watch takes both partners into the host's battle.
        if (const auto hidden = coopBattles.hiddenPartners(); presented && !hidden.empty()) {
          std::erase_if(presented->entities, [&](const PresentedCoopEntity& entity) {
            return entity.role == game::coop::EntityRole::Partner &&
                   std::ranges::contains(hidden, entity.owner);
          });
        }
        // Free roam: on a map the host is not on, the others there as the host relays them.
        std::optional<PresentedCoopWorld> mapPlayers;
        if (const std::string& here = play->scene().field().mapId();
            (!presented || presented->mapId != here) && coopBridge()->mapPlayersMap() == here) {
          mapPlayers = coopBridge()->presentedMapPlayers(drawnAt);
        }
        const PresentedCoopWorld* shown = mapPlayers  ? &*mapPlayers
                                          : presented ? &*presented
                                                      : nullptr;
        presentCoopPlayers(play->scene(), shown, *coopGuestWorld, coop.remotePartnerSpecies(),
                           coopBattles.fighting());
        // On a map the host is not on, the NPCs as the map's lead simulates them (none for the
        // lead itself: they are its own).
        std::optional<PresentedCoopWorld> leadNpcs;
        if (const std::string& here = play->scene().field().mapId();
            (!presented || presented->mapId != here) && !coopGuestWorld->leads(here)) {
          leadNpcs = coopBridge()->presentedLeadNpcs(drawnAt);
        }
        play->mirrorCoopNpcs(leadNpcs ? &*leadNpcs : presented ? &*presented : nullptr, drawnAt);
      } else {
        play->mirrorCoopNpcs(nullptr, {});
      }
      play->update(sessionCommands, autotest.get(), frameStats, gameSeconds, drawAlpha);
      // A tag over each other player: the host's guests; on a guest the host and the other
      // guests of its roster (#352).
      std::vector<std::pair<game::coop::PlayerId, CoopPeerLabel>> coopOthers;
      if (coop.isHost()) {
        for (const CoopPeer& peer : coopPeers) {
          coopOthers.emplace_back(peer.id, peer.label);
        }
      } else if (!coopPeers.empty()) {
        coopOthers.emplace_back(game::coop::HostPlayerId, coopPeers.front().label);
        if (coopGuestWorld && coopGuestWorld->roster()) {
          for (const game::coop::RosterEntry& entry : coopGuestWorld->roster()->players) {
            if (entry.id != game::coop::HostPlayerId && entry.id != coopGuestWorld->self()) {
              coopOthers.emplace_back(entry.id, coopPlayerLabel(entry.id, entry.name));
            }
          }
        }
      }
      std::vector<CoopTagView> coopTags;
      for (const auto& [id, label] : coopOthers) {
        const std::optional<glm::vec2> head = play->scene().coopHeadInWindow(id);
        coopTags.push_back(
            coopTagViewOf(label,
                          head ? std::optional{screens::WindowFraction{.x = head->x, .y = head->y}}
                               : std::nullopt,
                          play->fieldRunning() && !play->localMenusOpen(),
                          coopTrades.askNearest(*play, id) && !coopTraining.training(id),
                          coopTraining.training(id)));
      }
      coopHud.showTags(coopTags);
      std::vector<CoopAwayView> coopAway;
      std::vector<WorldMapPlayer> coopOnMap;
      const bool coopFreeRoam =
          coopHostWorld ? coopHostWorld->roam() == game::coop::CoopRoam::Free
                        : coopGuestWorld && coop.coopRoam() == game::coop::CoopRoam::Free;
      std::optional<game::coop::Roster> coopRoster;
      // A guest goes into a group map only with the host there; the host goes anywhere.
      std::function<bool(std::string_view)> coopGroupMapOf;
      if (coopFreeRoam && !coopPeers.empty() && coop.connected()) {
        std::vector<CoopWhere> others;
        if (coopHostWorld) {
          coopRoster = coopHostWorld->authority().roster();
          others = coopWhereOf(*coopRoster, game::coop::HostPlayerId);
        } else if (coopGuestWorld->roster()) {
          coopRoster = *coopGuestWorld->roster();
          others = coopWhereOf(*coopRoster, coopGuestWorld->self());
          coopGroupMapOf = [play](std::string_view to) { return play->coopGroupMap(to); };
        }
        const std::string& selfMap = play->scene().field().mapId();
        const bool selfFree = !play->battleScreen().active() &&
                              !play->scene().field().mapChangePending() &&
                              !play->scene().movingCoopSelf() && !play->ownDeathHoldsMap();
        for (const CoopZoneNotice& notice :
             coopWhereabouts.update(others, selfMap, platform->nowSeconds())) {
          coopHud.noticeNext(notice.zoneKey.empty() ? CoopCameHereText : CoopEnteredZoneText,
                             coopLabelOf(notice.id), CoopHud::NoticeSeconds, notice.zoneKey);
        }
        if (play->fieldRunning() && !play->localMenusOpen()) {
          for (const CoopElsewhere& away : coopWhereabouts.elsewhere(others, selfMap)) {
            coopAway.push_back({.peer = coopLabelOf(away.id), .zoneKey = away.zoneKey});
          }
        }
        for (const CoopWhere& where : others) {
          coopOnMap.push_back({.label = coopLabelOf(where.id),
                               .mapId = where.mapId,
                               .fighting = where.fighting,
                               .id = where.id,
                               .canGo = selfFree && coopTravelOpen(coopGroupMapOf, *coopRoster,
                                                                   where.id, selfMap)});
        }
        // «Go to» (#450): the host goes there itself; a guest asks the host, which moves it.
        if (const auto goTo = play->takeCoopGoTo(); goTo && coopRoster) {
          const game::coop::PlayerRecord* target =
              coopHostWorld ? coopHostWorld->authority().find(*goTo) : nullptr;
          if (!selfFree || !coopTravelOpen(coopGroupMapOf, *coopRoster, *goTo, selfMap) ||
              (coopHostWorld && (target == nullptr || !target->pose))) {
            coopHud.notice(CoopGoToClosedText, coopLabelOf(*goTo));
          } else if (coopHostWorld) {
            core::logInfo("coop: the host goes to player {} on {}", *goTo, target->pose->mapId);
            play->scene().moveCoopSelf(target->pose->mapId, std::nullopt,
                                       coopSpawnOf(*target->pose), false, true);
          } else if (auto sent = coopPeers.front().bridge->send(
                         game::coop::Message{game::coop::TravelAsk{.to = *goTo}});
                     !sent) {
            core::logWarning("coop: could not ask the host to go to player {}: {}", *goTo,
                             sent.error().message);
          } else if (const auto there = std::ranges::find(coopRoster->players, *goTo,
                                                          &game::coop::RosterEntry::id);
                     there != coopRoster->players.end()) {
            coopGuestWorld->askedToGo(there->mapId);
          }
        }
      }
      coopHud.showAway(coopAway);
      play->showCoopOnWorldMap(std::move(coopOnMap));
      screenFade->setDarkness(play->fadeLevel());
      screenFade->setWhiteness(play->whiteLevel());
      mapChangeView.show(play->scene(), play->fadeLevel());
      if (const auto moment = play->takeMovieRequest()) {
        // The ending closes the game before its movie, then the title (main.c: main, MAIN_STATE 3).
        if (*moment == MovieMoment::Ending) {
          flow.toTitle();
          titleAfterMovie = true;
          nextMovie = movieAfter(*moment);
        }
        if (!playMovie(*moment)) {
          afterMovie();
        }
      }
    } else {
      sessionCommands.drop(autotest.get());
      coopHud.showTag({});
      coopHud.showAway({});
    }
    // Its notices last the game's time, the ticks that ran: a stall or the control channel's
    // pause does not eat them.
    coopHud.advance(coopHudSeconds(ticks, ticksPerTick, TickSeconds));
    phases.mark(FramePhases::Update, platform->nowSeconds());
    if (consoleUiSkin) {
      uiSkinChanger.change(*std::exchange(consoleUiSkin, std::nullopt));
    }
    if (consoleUiAddon) {
      uiAddons.handle(ui::UiCommand{.name = std::string{UiAddonSetting},
                                    .value = *std::exchange(consoleUiAddon, std::nullopt)});
    }
    if (consoleTextFont) {
      textFontChanger.change(*std::exchange(consoleTextFont, std::nullopt));
    }
    for (const ui::UiCommand& command : std::exchange(consoleGraphics, {})) {
      graphics.handle(command, **ui);
    }
    if (consoleShopJobMode) {
      changeShopJobMode(*std::exchange(consoleShopJobMode, std::nullopt));
    }
    if (const auto name = std::exchange(consoleBattleSystem, std::nullopt)) {
      if (PlaySession* play = flow.playing()) {
        play->changeBattleSystem(*name);
      }
    }
    if (consoleBattleSpeed) {
      battleSpeed.change(ui::UiValue{*std::exchange(consoleBattleSpeed, std::nullopt)});
      (*ui)->setSetting(BattleSpeedSetting, std::string{battleSpeedName(battleSpeed.speed())});
    }
    if (consoleHdScenery) {
      const bool on = hdScenery.change(ui::UiValue{*std::exchange(consoleHdScenery, std::nullopt)});
      if (PlaySession* play = flow.playing()) {
        play->scene().setHdScenery(on);
      }
      (*ui)->setSetting(HdScenerySetting, on);
    }
    if (movies) {
      movies->update(gameSeconds);
      if (moviePlayed && !movies->playing()) {
        moviePlayed = false;
        afterMovie();
      }
    }
    if (std::exchange(reportAsked, false)) {
      if (const PlaySession* play = flow.playing()) {
        bugReporter.report(*play, **renderer);
      } else {
        core::logInfo("bug report: only during a game");
      }
    }
    bugReporter.update(**ui, frameSeconds);
    uiAddons.update(frameSeconds);
    // From the last frame's layout: the minimap hides under any window over it.
    minimapCover.update(**ui, frameSeconds);
    if (options.tuning) {
      (*ui)->reloadChanged();
    }
    // The UI covers the whole window; in the DS format its menus go to the lower half and the rest
    // to the upper. With the touch buttons the stick keeps walking the partner while a menu is open
    // there: the menu is touched, and leaves a band under it for the stick and the buttons.
    const bool panelPlay =
        ds.active && ds.progress >= 0.5F && touchDrawer && touchDrawer->visible();
    (*ui)->setSplit(ds.gameHeight, ds.panelTop, ds.panelHeight);
    (*ui)->setDirectionsFree(panelPlay);
    (*ui)->setTouchFan(!ds.active && touchControls.fanOpen());
    touchControls.setPanelMenu(panelPlay && (*ui)->capturesInput());
    // With no menu open the panel shows the DigiBuddy home (the entries); the stick lives under it.
    PlaySession* const homePlay = flow.playing();
    const bool home = panelPlay && homePlay != nullptr && touchControls.careShown();
    touchControls.setPanelHome(home);
    (*ui)->setPanelHome(DigiBuddyDocument);
    if (home) {
      if (!(*ui)->isVisible(DigiBuddyDocument)) {
        (*ui)->show(DigiBuddyDocument);
      }
    } else {
      if (homeShown && (*ui)->isVisible(DigiBuddyDocument)) {
        (*ui)->hide(DigiBuddyDocument);
      }
    }
    homeShown = home;
    panelWalks = panelPlay && (*ui)->capturesInput();
    if (PlaySession* playing = flow.playing()) {
      playing->setPanelPlay(panelWalks);
    }
    (*ui)->update();
    // Keep the skin's mouse cursor on top: re-assert it after the UI updates (RmlUi processes hover
    // and cursor state during update), so a window event between the title and the field, or any
    // cursor change RmlUi asks for, can't leave the system arrow where the player expects the
    // skin's cursor.
    platform->reapplyColorCursor();
    phases.mark(FramePhases::Ui, platform->nowSeconds());

    overlayStats = {
        .framesPerSecond = fps.framesPerSecond,
        .frameMilliseconds = frameSeconds * 1000.0,
        .ticksThisFrame = ticks,
    };
    // The fade goes over the scene and under the UI: the HUD fades its panels itself and keeps the
    // map's name on top, as the original draws it in front of the fade (map.c: renderMapName, layer
    // 0).
    const std::array<render::Drawer*, 1> uiDrawers{&*screenFade};
    // The UI (laid out for the whole window), the buttons and the DS panel cover the whole window:
    // over the game's fade, and over a movie.
    render::Drawer* const frameDrawer = dsFrameDrawer ? &*dsFrameDrawer : nullptr;
    const std::array<render::Drawer*, 3> screenDrawers{frameDrawer, uiRenderer->get(),
                                                       touchDrawer ? &*touchDrawer : nullptr};
    const std::span<render::Drawer* const> uiSpan{uiDrawers};
    const std::span<render::Drawer* const> movieSpan{};
    // A movie covers the UI but not the panel and the buttons that skip it.
    const std::array<render::Drawer*, 2> movieScreenDrawers{frameDrawer,
                                                            touchDrawer ? &*touchDrawer : nullptr};
    const std::span<render::Drawer* const> movieScreenSpan =
        touchDrawer
            ? std::span<render::Drawer* const>{movieScreenDrawers}.subspan(frameDrawer ? 0 : 1)
            : std::span<render::Drawer* const>{};
    const std::span<render::Drawer* const> screenSpan =
        touchDrawer ? std::span<render::Drawer* const>{screenDrawers}.subspan(frameDrawer ? 0 : 1)
                    : std::span<render::Drawer* const>{screenDrawers}.subspan(1, 1);
    // A movie covers the game and the UI.
    const bool showingMovie = movies && movies->playing();
    // Antialiasing (graphics_options.hpp) for every scene: the field, the interview, the figures.
    (*renderer)->setMultisampling(graphics.options().antialiasing);
    // The models' texture filter for the menus' figures and the new game's host (the field's own
    // takes it in setGraphics); each uploads its textures again only when the filter changes.
    for (auto* figure : {portrait ? &(*portrait)->models() : nullptr,
                         playerPortrait ? &(*playerPortrait)->models() : nullptr,
                         saveFigure ? &(*saveFigure)->models() : nullptr,
                         medalFigure ? &(*medalFigure)->models() : nullptr,
                         interview ? &interview->models() : nullptr}) {
      if (figure != nullptr) {
        applyTextureFilter(*figure, graphics.options());
      }
    }
    std::span<render::Drawer* const> sceneDrawers;
    // The field's light and colour pass, over the field only (never a movie or the UI).
    render::Drawer* postDrawer = nullptr;
    if (showingMovie) {
      sceneDrawers = movieDrawers;
      // The texture filter «upscaled» upscales the movie too, with a sharpen pass after it.
      movies->setUpscaled(graphics.options().textureFilter == TextureFilter::Upscaled);
      postDrawer = movies->postDrawer();
    } else if (flow.playing() != nullptr) {
      FieldScene& field = flow.playing()->scene();
      field.setGraphics(graphics.options());
      sceneDrawers = field.drawers();
      postDrawer = field.postDrawer();
    } else if (interview) {
      sceneDrawers = interview->drawers();
    } else if (FieldScene* arena = versus.arenaScene()) {
      // The versus' battle on its arena, under the versus document.
      sceneDrawers = arena->drawers();
      postDrawer = arena->postDrawer();
    }
    std::vector<render::TextureScene> portraitScenes;
    // HD scenery's background pass: what the scroll uncovered, before the scene pass reads it.
    if (!showingMovie && flow.playing() != nullptr) {
      if (const auto hdPass = flow.playing()->scene().hdSceneryScene()) {
        portraitScenes.push_back(*hdPass);
      }
    }
    if (!showingMovie && portrait && flow.playing() != nullptr) {
      // The portrait follows the partner's form ahead of the status page: loaded on that page's
      // first frame, its model and textures stalled the menu (#221). A new form comes in as the
      // game starts (under its fade in) or evolves.
      const std::string species = flow.playing()->drawnPartnerSpecies();
      if (species != portraitSpecies) {
        portraitSpecies = species;
        (*portrait)->clear();
        const auto* raise = portraitRaise ? portraitRaise->find(species) : nullptr;
        // A form the ruleset's species patches add (the hidden content) is only in its table.
        std::optional<assets::RaiseTable> patched;
        if (raise == nullptr) {
          if (auto table = flow.playing()->raiseTable(files); table) {
            patched = std::move(*table);
            raise = patched->find(species);
          }
        }
        if (raise) {
          const double loadStart = platform->nowSeconds();
          if (auto loaded =
                  (*portrait)->load(files, species, *raise, flow.playing()->speciesScale(species));
              !loaded)
            core::logWarning("Status portrait {}: {}", species, loaded.error().message);
          else
            core::logInfo("Status portrait {}: loaded in {:.1f} ms", species,
                          (platform->nowSeconds() - loadStart) * 1000.0);
        } else {
          core::logWarning("Status portrait {}: no raise-table placement", species);
        }
      }
    }
    // The portraits the menus ask for (menu_portraits.hpp).
    const MenuPortraits menuPortraits = MenuPortraits::read(**ui, MedalCount);
    if (!showingMovie && portrait && flow.playing() != nullptr &&
        (*ui)->isVisible("partner_menu") && menuPortraits.partner) {
      // An addition: the model plays its idle, or the gesture of its first need, as on the field.
      const auto animation = game::partner::statusAnimation(flow.playing()->partnerConditions());
      const auto clip =
          portraitClips ? portraitClips->clipOf(game::partner::nameOf(animation)) : std::nullopt;
      (*portrait)->play(clip.value_or(0));
      portraitScenes.push_back((*portrait)->scene(frameSeconds));
    }
    if (!showingMovie && playerPortrait && (*ui)->isVisible("pause_menu") && menuPortraits.player)
      portraitScenes.push_back((*playerPortrait)->scene());
    // game_menu.c: renderMedalView draws the medal (renderDigiviceMedals) while the selected medal
    // is held: the page says which (pause_menu.medal).
    if (!showingMovie && medalFigure && (*medalFigure)->loaded() &&
        (*ui)->isVisible("pause_menu") && menuPortraits.medal) {
      (*medalFigure)->show(*menuPortraits.medal);
      portraitScenes.push_back((*medalFigure)->scene(frameSeconds));
    }
    if (!showingMovie && saveFigure && (*saveFigure)->loaded() &&
        (loadAfterIndicator || (flow.playing() != nullptr && flow.playing()->saveIndicatorShown())))
      portraitScenes.push_back((*saveFigure)->scene(frameSeconds));
    mapOverlayShapes.clear();
    if (mapOverlay && !showingMovie) {
      if (const PlaySession* play = flow.playing(); play != nullptr && play->scene().camera()) {
        const FieldScene& scene = play->scene();
        buildMapOverlay(
            scene.map(), scene.field().collision(), scene.field().rules().triggers,
            [&scene](glm::vec3 world) { return scene.worldToWindowFraction(world); },
            mapOverlayShapes);
      }
    }
    (*debugUi)->setShapes(mapOverlayShapes);
    const bool drawn = (*renderer)->renderFrame({
        .clearColor = {0.0F, 0.0F, 0.0F, 1.0F},
        .scene = sceneDrawers,
        .ui = showingMovie ? movieSpan : uiSpan,
        .overlay = std::ref(drawOverlay),
        .textureScenes = portraitScenes,
        .post = postDrawer,
        .region = ds.active ? std::optional<rhi::Extent>{rhi::Extent{
                                  static_cast<std::uint32_t>(windowPixels.width),
                                  static_cast<std::uint32_t>(ds.gameHeight)}}
                            : std::nullopt,
        .screen = showingMovie ? movieScreenSpan : screenSpan,
        .sceneScale =
            showingMovie ? 1.0F : static_cast<float>(graphics.options().renderScale) / 100.0F,
    });
    phases.mark(FramePhases::Render, platform->nowSeconds());
    if (pipelineCacheSaveLeft > 0.0) {
      pipelineCacheSaveLeft -= std::clamp(frameSeconds, 0.0, MaxFrameSeconds);
      if (pipelineCacheSaveLeft <= 0.0) {
        (*device)->savePipelineCache();
      }
    }
    if (softwareNoticeLeft > 0.0 && !showingMovie) {
      softwareNoticeLeft -= std::clamp(frameSeconds, 0.0, MaxFrameSeconds);
      if (softwareNoticeLeft <= 0.0) {
        (*ui)->hide(SoftwareNoticeDocument);
      }
    }
    if (qualityTuner && graphics.options().autoQuality && drawn && !showingMovie &&
        flow.playing() != nullptr && !loadAfterIndicator) {
      qualityTuner->setTargetFps(graphics.options().frameLimit > 0 ? graphics.options().frameLimit
                                                                   : SoftwareFrameLimit);
      if (const auto level = qualityTuner->frame(frameSeconds, frameSeconds - limiterWaited)) {
        graphics.applyAutomatic(withQuality(graphics.options(), *level, graphics.automatic()),
                                **ui);
        if (graphics.automatic().test(knobIndex(GraphicsKnob::Weather))) {
          userSettings.weatherDefault = qualityStep(*level).weather;
          flow.playing()->scene().setWeatherEnabled(userSettings.weatherDefault);
          (*ui)->setSetting(WeatherSetting, userSettings.weatherDefault);
        }
        core::logInfo("game: automatic quality {} (ceiling {}), scale {}%", *level,
                      qualityTuner->ceiling(), graphics.options().renderScale);
      }
    } else if (qualityTuner) {
      qualityTuner->pause();
    }
    if (weakGpuWatch && graphics.options().autoQuality && graphics.automaticPreset() && drawn &&
        !showingMovie && flow.playing() != nullptr && !loadAfterIndicator) {
      if (const auto lighter = lighterPreset(*graphics.automaticPreset());
          lighter && weakGpuWatch->frame(frameSeconds - limiterWaited)) {
        graphics.setAutomaticPreset(*lighter);
        graphics.applyAutomatic(withPreset(graphics.options(), *lighter, graphics.automatic()),
                                **ui);
        (*ui)->setSetting(GraphicsAutoReasonSetting, std::string{"slow"});
        core::logInfo("game: slow frames on {}: automatic quality {}", gpu.name,
                      graphicsPresetName(*lighter));
      }
    } else if (weakGpuWatch) {
      weakGpuWatch->pause();
    }
    if (loadAfterIndicator) {
      loadingIndicatorSeconds += std::max(0.0, frameSeconds);
      if (loadingIndicatorSeconds >= 0.3) {
        PlayStart start = std::move(*loadAfterIndicator);
        loadAfterIndicator.reset();
        (*ui)->setSetting(SaveIndicatorShownSetting, false);
        (*ui)->hide(SaveIndicatorDocument);
        startPlaying(start);
      }
    }
    if (fpsLimit > 0) {
      if (const double wait = frameWaitSeconds(fpsLimit, platform->nowSeconds() - now);
          wait > 0.0) {
        std::this_thread::sleep_for(std::chrono::duration<double>(wait));
      }
    }
    if (!drawn || (control && control->idle())) {
      platform->waitForEvents(IdleWait);
    }
    limiterWaited = frameLimiter.wait(platform->nowSeconds(), graphics.options().frameLimit);
    if (limiterWaited > 0.0) {
      std::this_thread::sleep_for(std::chrono::duration<double>(limiterWaited));
    }
  }
  (*device)->waitIdle();
  if (PlaySession* play = flow.playing()) {
    bringGuestHome(*play, true);
  }
  // Leaves the room at once: the others do not wait on the transport's keep-alive.
  coop.shutDown([&] { return platform->nowSeconds(); }, CoopShutdownSeconds);
  if (!autotest) {
    // The locals go in reverse order: the scene and the UI release their textures into the renderer
    // before it.
    exitCode = EXIT_SUCCESS;
    return exitCode;
  }
  autotest->summarize(host);
  // Shut down before judging the run, so that what teardown reports (leaks, objects destroyed in
  // use) counts: the scene and the UI release their textures into the renderer before it, and the
  // device goes last.
  const bool validationActive = (*device)->validationEnabled();
  sessionCommands.drop(autotest.get());
  // A route that ends during the opening's questions leaves their scene up: its models go before
  // the renderer like the session's.
  interview.reset();
  startAfterInterview.reset();
  // The versus arena's models too (a local declared after the renderer).
  versus.shutDown();
  flow.toTitle();
  scripts->reset();
  ui->reset();
  if (portrait)
    portrait->reset();
  if (playerPortrait)
    playerPortrait->reset();
  if (saveFigure)
    saveFigure->reset();
  if (medalFigure)
    medalFigure->reset();
  uiRenderer->reset();
  screenFade.reset();
  movies.reset();
  renderer->reset();
  debugUi->reset();
  device->reset();
  exitCode = autotest->verdict(validationActive);
  if (routeSaves) {
    std::error_code ignored;
    std::filesystem::remove_all(*routeSaves, ignored);
  }
  return exitCode;
}

} // namespace dwe::app
