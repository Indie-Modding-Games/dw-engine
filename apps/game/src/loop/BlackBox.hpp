#pragma once

#include <condition_variable>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>

namespace dwe::app {

// The file the launcher names in this variable to know where the game was when the computer went
// off with it.
inline constexpr std::string_view BlackBoxVariable = "DWE_BLACK_BOX";

// A line every few seconds of what the game is doing, on the disk before the next one: the log's
// last lines are lost when the computer goes off. The file begins again with each run.
class BlackBox {
public:
  explicit BlackBox(std::filesystem::path path);
  ~BlackBox();
  BlackBox(const BlackBox&) = delete;
  BlackBox& operator=(const BlackBox&) = delete;
  BlackBox(BlackBox&&) = delete;
  BlackBox& operator=(BlackBox&&) = delete;

  // The one BlackBoxVariable asks for; null without it.
  [[nodiscard]] static std::unique_ptr<BlackBox> asked();

  // Whether it is time for a line, at `now` in seconds.
  [[nodiscard]] bool due(double now);
  // Hands the line to the thread that writes it, with the time in front.
  void note(std::string line);

private:
  void work(const std::stop_token& stop);

  std::filesystem::path path_;
  double next_ = 0.0;
  std::mutex mutex_;
  std::condition_variable_any wake_;
  std::string pending_;
  std::jthread worker_;
};

} // namespace dwe::app
