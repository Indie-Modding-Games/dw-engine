#pragma once

#include <ScriptVm.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "stream/StreamEffects.hpp"
#include "stream/StreamInbox.hpp"

namespace dwe::app::stream {

inline constexpr std::string_view StreamNoticeDocument = "stream_notice";
inline constexpr std::string_view StreamChoicesSetting = "stream.choices";
inline constexpr std::string_view StreamTalliesSetting = "stream.tallies";
inline constexpr std::string_view StreamSecondsSetting = "stream.seconds";
inline constexpr std::string_view StreamFiredSetting = "stream.fired";
inline constexpr std::string_view StreamFolderName = "stream";
inline constexpr std::string_view StreamInboxFile = "inbox.txt";
inline constexpr std::string_view StreamOverlayPage = "overlay.html";
inline constexpr std::string_view StreamOverlayState = "overlay.json";
inline constexpr std::string_view StreamOverlayText = "overlay.txt";

[[nodiscard]] std::optional<std::filesystem::path> streamFolder();

// The overlay's state as JSON and as plain text, for a browser source or a text source.
[[nodiscard]] std::string overlayJson(const StreamRound& round, std::string_view fired);
[[nodiscard]] std::string overlayText(const StreamRound& round, std::string_view fired);
[[nodiscard]] std::string_view overlayPage();

// Drives the stream effects while the option is on: reads the inbox, runs the round, fires the
// winners' console lines (and their undo lines when they end), writes the overlay files and feeds
// the in-game strip. A shared co-op world and the menus outside a game hold the round.
class StreamDirector {
public:
  struct Frame {
    ui::Ui& ui;
    script::ScriptVm& scripts;
    const assets::VirtualFileSystem& files;
    bool enabled = false;
    bool playing = false;
    bool sharedWorld = false;
    // A pause, a menu, a movie or a question holds the frame: the round and the inbox wait.
    bool held = false;
    double seconds = 0.0;
  };

  explicit StreamDirector(std::optional<std::filesystem::path> folder);

  void update(const Frame& frame);

private:
  struct Running {
    std::vector<std::string> undo;
    double left = 0.0;
  };

  bool start(const Frame& frame);
  void stop(const Frame& frame);
  void fire(const Frame& frame, const StreamFired& fired);
  void run(script::ScriptVm& scripts, const std::vector<std::string>& lines);
  void publish(ui::Ui& ui);
  void writeOverlay(bool force);

  std::optional<std::filesystem::path> folder_;
  std::optional<StreamRound> round_;
  std::optional<StreamInbox> inbox_;
  std::vector<Running> running_;
  std::string fired_;
  double writeWait_ = 0.0;
  bool failed_ = false;
};

} // namespace dwe::app::stream
