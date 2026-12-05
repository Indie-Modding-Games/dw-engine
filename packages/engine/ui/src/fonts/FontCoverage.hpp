#pragma once

#include <RmlUi/Core/Types.h>

#include <bitset>
#include <map>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The characters the faces of a family have. A chained family asks for every character it measures
// or draws: the basic multilingual plane answers from a bit each, the rest from a sorted list.
struct FontCoverage {
  static constexpr char32_t BasicPlane = 0x10000;
  std::bitset<BasicPlane> basic;
  std::vector<char32_t> beyond;

  void add(char32_t character);
  // Sorts what add left beyond the basic plane.
  void finish();
  [[nodiscard]] bool has(char32_t character) const;
};

// Spaces and controls: they draw with the face of the run they are in.
[[nodiscard]] bool staysInRun(char32_t character);
[[nodiscard]] bool hasCharacter(const FontCoverage* coverage, char32_t character);

// The characters of every face loaded, by family, as FreeType reads them from the font files.
class FaceCoverages {
public:
  void record(Rml::Span<const Rml::byte> data, int faceIndex, const Rml::String& family);
  void recordFile(const Rml::String& fileName, int faceIndex, const Rml::String& family);
  [[nodiscard]] const FontCoverage* of(const Rml::String& family) const;
  // True when some family has every character of the text.
  [[nodiscard]] bool covers(std::string_view text) const;

private:
  std::map<Rml::String, FontCoverage> families_;
};

} // namespace dwe::ui
