#pragma once

#include <dwe/screens/screen_settings.hpp>
#include <dwe/ui/ui.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::app {

// The letters of the name in the naming box, at most `length` of them.
class NamingLetters {
public:
  enum class Write : std::uint8_t { Refused, Written, Full };

  NamingLetters(ui::Ui& ui, bool fullDeleteTakesTwo)
      : ui_(&ui), fullDeleteTakesTwo_(fullDeleteTakesTwo) {}

  // The name so far (initializeNamingBuffer copies the current name), cut to `length` letters.
  void open(std::string_view name, std::size_t length);
  // Writes a letter; the last one is written again once the name is full. Korean letters join the
  // last syllable while `joinsHangul`. Full once the letter filled the name.
  Write write(const std::string& letter, bool joinsHangul);
  // Takes the last letter back; false with no letters.
  bool deleteLast(bool joinsHangul);
  void clear() { letters_.clear(); }
  [[nodiscard]] std::size_t count() const { return letters_.size(); }
  [[nodiscard]] std::size_t length() const { return length_; }
  // The name as one text, without the spaces at its end (terminateNamingBuffer).
  [[nodiscard]] std::string text() const;
  // naming_box.name.N for every place of the name.
  void addSettings(screens::ScreenSettings& settings) const;

private:
  [[nodiscard]] Write joinLast(const std::string& jamo);

  ui::Ui* ui_;
  std::vector<std::string> letters_;
  std::size_t length_ = 0;
  bool fullDeleteTakesTwo_ = false;
};

} // namespace dwe::app
