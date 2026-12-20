#include "fonts/FontCoverage.hpp"

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/StringUtilities.h>
#include <ft2build.h>
#include FT_FREETYPE_H

#include <algorithm>
#include <string>

namespace dwe::ui {

void FontCoverage::add(char32_t character) {
  if (character < BasicPlane) {
    basic.set(character);
  } else {
    beyond.push_back(character);
  }
}

void FontCoverage::finish() {
  std::ranges::sort(beyond);
  const auto repeated = std::ranges::unique(beyond);
  beyond.erase(repeated.begin(), repeated.end());
}

bool FontCoverage::has(char32_t character) const {
  return character < BasicPlane ? basic.test(character)
                                : std::ranges::binary_search(beyond, character);
}

bool staysInRun(char32_t character) {
  constexpr char32_t FirstPrintable = 0x20;
  constexpr char32_t ZeroWidthSpace = 0x200B;
  return character <= FirstPrintable || character == ZeroWidthSpace || character == U' ' ||
         character == U'　';
}

bool hasCharacter(const FontCoverage* coverage, char32_t character) {
  return coverage != nullptr && coverage->has(character);
}

void FaceCoverages::recordFile(const Rml::String& fileName, int faceIndex,
                               const Rml::String& family) {
  Rml::FileInterface* files = Rml::GetFileInterface();
  if (files == nullptr) {
    return;
  }
  const Rml::FileHandle file = files->Open(fileName);
  if (file == 0) {
    return;
  }
  // Not zeroed first: Read writes it, and a font is megabytes.
  std::string bytes;
  bytes.resize_and_overwrite(files->Length(file), [&](char* into, std::size_t length) {
    return files->Read(into, length, file);
  });
  files->Close(file);
  record({reinterpret_cast<const Rml::byte*>(bytes.data()), bytes.size()}, faceIndex, family);
}

void FaceCoverages::record(Rml::Span<const Rml::byte> data, int faceIndex,
                           const Rml::String& family) {
  FT_Library library = nullptr;
  if (FT_Init_FreeType(&library) != 0) {
    return;
  }
  FT_Face face = nullptr;
  if (FT_New_Memory_Face(library, data.data(), static_cast<FT_Long>(data.size()), faceIndex,
                         &face) == 0) {
    const Rml::String name = Rml::StringUtilities::ToLower(
        !family.empty() ? family
                        : Rml::String{face->family_name != nullptr ? face->family_name : ""});
    FontCoverage& coverage = families_[name];
    FT_UInt glyph = 0;
    for (FT_ULong code = FT_Get_First_Char(face, &glyph); glyph != 0;
         code = FT_Get_Next_Char(face, code, &glyph)) {
      coverage.add(static_cast<char32_t>(code));
    }
    coverage.finish();
    FT_Done_Face(face);
  }
  FT_Done_FreeType(library);
}

const FontCoverage* FaceCoverages::of(const Rml::String& family) const {
  const auto found = families_.find(family);
  return found != families_.end() ? &found->second : nullptr;
}

bool FaceCoverages::covers(std::string_view text) const {
  for (Rml::StringIteratorU8 it{Rml::StringView{text.data(), text.data() + text.size()}}; it;
       ++it) {
    const auto character = static_cast<char32_t>(*it);
    if (staysInRun(character)) {
      continue;
    }
    const bool found = std::ranges::any_of(families_, [character](const auto& family) {
      return hasCharacter(&family.second, character);
    });
    if (!found) {
      return false;
    }
  }
  return true;
}

} // namespace dwe::ui
