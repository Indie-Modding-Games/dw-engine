#include <AssetsImage.hpp>
#include <BitmapFont.hpp>
#include <TestSupportUiPacks.hpp>
#include <UiTextFont.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bitmap_font_fixture.hpp"
#include "source_files.hpp"

namespace dwe::ui {
namespace {

BitmapFont fixtureFont() {
  auto font = BitmapFont::parse(fixture::Meta, fixture::atlas(), fixture::Baseline);
  REQUIRE_MESSAGE(font.has_value(), font.error().message);
  return std::move(*font);
}

struct FontRun {
  std::string text;
  bool bitmap = false;

  friend bool operator==(const FontRun&, const FontRun&) = default;
  friend std::ostream& operator<<(std::ostream& stream, const FontRun& run) {
    return stream << (run.bitmap ? "bitmap '" : "fallback '") << run.text << "'";
  }
};

std::vector<FontRun> runsOf(const BitmapFont& font, std::string_view text) {
  std::vector<FontRun> runs;
  for (const TextRun& run : font.splitRuns(text)) {
    runs.push_back({.text = std::string{run.text}, .bitmap = run.bitmap});
  }
  return runs;
}

std::string replaced(std::string_view text, std::string_view from, std::string_view to) {
  std::string result{text};
  result.replace(result.find(from), from.size(), to);
  return result;
}

using dwe::ui::fixture::readFile;

} // namespace

TEST_CASE("the glyphs answer to their character and to their ASCII equivalent") {
  const BitmapFont font = fixtureFont();
  CHECK(font.cellWidth() == fixture::CellWidth);
  CHECK(font.cellHeight() == fixture::CellHeight);
  CHECK(font.baseline() == fixture::Baseline);
  // Ａ, A, Ｂ, B and ○, which has no ASCII equivalent; then what is composed from them: Á, À, Â, Ä
  // and Ã from A, the fifteen other languages' (Ą Å Ă Ạ Ả Ấ Ầ Ẩ Ẫ Ậ Ắ Ằ Ẳ Ẵ Ặ), and the eleven
  // signs drawn whole (« » º ª … · ß „ ‚ ‹ ›).
  CHECK(font.characterCount() == 36);

  const BitmapGlyph* fullWidth = font.glyph(U'Ａ');
  const BitmapGlyph* ascii = font.glyph(U'A');
  REQUIRE(fullWidth != nullptr);
  REQUIRE(ascii != nullptr);
  CHECK(fullWidth->x == 0);
  CHECK(ascii->x == 0);
  CHECK(ascii->advance == 3);

  const BitmapGlyph* letterB = font.glyph(U'B');
  REQUIRE(letterB != nullptr);
  CHECK(letterB->x == fixture::CellWidth);
  CHECK(letterB->y == 0);
  CHECK(letterB->advance == 4);

  const BitmapGlyph* circle = font.glyph(U'○');
  REQUIRE(circle != nullptr);
  CHECK(circle->x == 2 * fixture::CellWidth);
  CHECK(font.inkTop(*circle) == 4);
}

TEST_CASE("characters the font lacks are missing, not drawn as the original's fallback glyph") {
  const BitmapFont font = fixtureFont();
  for (char32_t missing : {U'C', U'ñ', U'á', U'¿', U'¡', U' '}) {
    CAPTURE(static_cast<std::uint32_t>(missing));
    CHECK(font.glyph(missing) == nullptr);
  }
}

TEST_CASE("text splits into runs the bitmap font draws and runs that fall back") {
  const BitmapFont font = fixtureFont();
  CHECK(runsOf(font, "") == std::vector<FontRun>{});
  CHECK(runsOf(font, "AB") == std::vector<FontRun>{{.text = "AB", .bitmap = true}});
  CHECK(runsOf(font, "ñ") == std::vector<FontRun>{{.text = "ñ", .bitmap = false}});
  CHECK(runsOf(font, "A¿ñB○") == std::vector<FontRun>{{.text = "A", .bitmap = true},
                                                      {.text = "¿ñ", .bitmap = false},
                                                      {.text = "B○", .bitmap = true}});
  // Á is composed from the font's A; ¡ needs a ! the fixture lacks.
  CHECK(runsOf(font, "¡AÁ") ==
        std::vector<FontRun>{{.text = "¡", .bitmap = false}, {.text = "AÁ", .bitmap = true}});
  // A byte that is not UTF-8 is not a glyph: it goes to the fallback, which shows what it shows for
  // such bytes.
  CHECK(runsOf(font, "A\xFF"
                     "B") == std::vector<FontRun>{{.text = "A", .bitmap = true},
                                                  {.text = "\xFF", .bitmap = false},
                                                  {.text = "B", .bitmap = true}});
}

TEST_CASE("the ink atlas is white ink over transparency, each pixel repeated by the scale") {
  const BitmapFont font = fixtureFont();
  const assets::Image ink = font.inkAtlas(3);
  const auto gaps = [](int cells) { return cells * InkGap; };
  CHECK(ink.width == (fixture::CellWidth * fixture::Cells * 3) + gaps(fixture::Cells));
  // The thirty-one composed cells in rows of three under the font's own.
  CHECK(ink.height == (fixture::CellHeight * 12 * 3) + gaps(12));
  REQUIRE(ink.pixels.size() == std::size_t{ink.width} * ink.height * 4);
  const auto pixel = [&](std::size_t x, std::size_t y) {
    return ink.pixels[(((y * ink.width) + x) * 4) + 3];
  };
  // Glyph 0 has ink in column 0 from row 2: atlas rows 6 to 8 are row 2 three times over.
  CHECK(pixel(0, 5) == std::byte{0});
  CHECK(pixel(0, 6) == std::byte{0xFF});
  CHECK(pixel(2, 8) == std::byte{0xFF});
  CHECK(pixel(3, 8) == std::byte{0});
  CHECK(pixel(0, std::size_t{fixture::Baseline} * 3) == std::byte{0});
  CHECK(font.inkAtlas(0).width == (fixture::CellWidth * fixture::Cells) + gaps(fixture::Cells));
  CHECK(font.inkAtlas(0).height == (fixture::CellHeight * 12) + gaps(12));
}

TEST_CASE("the ink atlas keeps clear pixels between a cell and the next") {
  const BitmapFont font = fixtureFont();
  for (const int scale : {1, 2, 3}) {
    const assets::Image ink = font.inkAtlas(scale);
    const int next = inkPlace(fixture::CellWidth, fixture::CellWidth, scale);
    CHECK(next == (fixture::CellWidth * scale) + InkGap);
    for (std::size_t y = 0; y < ink.height; ++y) {
      for (int x = next - InkGap; x < next; ++x) {
        const std::size_t at = ((y * ink.width) + static_cast<std::size_t>(x)) * 4;
        REQUIRE(ink.pixels[at + 3] == std::byte{0});
      }
    }
  }
}

TEST_CASE("a bitmap font that does not fit its atlas or its baseline is refused") {
  CHECK_FALSE(BitmapFont::parse(replaced(fixture::Meta, "x: 12", "x: 13"), fixture::atlas(),
                                fixture::Baseline));
  CHECK_FALSE(BitmapFont::parse(replaced(fixture::Meta, "ascii: \"A\"", "ascii: \"AB\""),
                                fixture::atlas(), fixture::Baseline));
  CHECK_FALSE(BitmapFont::parse(replaced(fixture::Meta, "cell_height: 11", "cell_height: 0"),
                                fixture::atlas(), fixture::Baseline));
  CHECK_FALSE(BitmapFont::parse(fixture::Meta, fixture::atlas(), 0));
  CHECK_FALSE(BitmapFont::parse(fixture::Meta, fixture::atlas(), fixture::CellHeight + 1));
  assets::Image truncated = fixture::atlas();
  truncated.pixels.pop_back();
  CHECK_FALSE(BitmapFont::parse(fixture::Meta, truncated, fixture::Baseline));
  CHECK_FALSE(BitmapFont::parse("glyphs: []", fixture::atlas(), fixture::Baseline));
}

TEST_CASE("the text font setting's names") {
  CHECK(textFontName(TextFont::Modern) == "modern");
  CHECK(textFontName(TextFont::Original) == "original");
  CHECK(textFontName(TextFont::Classic) == "classic");
  CHECK(textFontNamed("modern") == TextFont::Modern);
  CHECK(textFontNamed("original") == TextFont::Original);
  CHECK(textFontNamed("classic") == TextFont::Classic);
  CHECK_FALSE(textFontNamed("Original").has_value());
  CHECK_FALSE(textFontNamed("").has_value());
}

TEST_CASE("the game pack's original look reads the extracted font and defaults to it") {
  const std::string yaml = readFile(test_support::gamePack() / "ui/fonts/original_look.yaml");
  auto look = parseOriginalLook(yaml);
  REQUIRE_MESSAGE(look.has_value(), look.error().message);
  CHECK(look->family == "original-look");
  CHECK(look->defaultFont == TextFont::Original);
  CHECK(look->modernFamily == "Noto Sans");
  CHECK(look->atlas == "font/main");
  CHECK(look->meta == "font/main_meta");
  CHECK(look->baseline == 10);
  CHECK(look->fallbackSize > 0.0F);
  CHECK(look->proportionalAtlas == "font/proportional");
  CHECK(look->proportionalMeta == "font/proportional_meta");
  CHECK(look->proportionalBaseline == 9);
  CHECK(look->condensedFamily == "original-look-condensed");
  CHECK(parseOriginalLook(replaced(yaml, "default: original", "default: classic")).has_value());
  CHECK_FALSE(
      parseOriginalLook(replaced(yaml, "atlas: font/proportional", "atlas: texture/proportional")));

  CHECK_FALSE(parseOriginalLook(replaced(yaml, "default: original", "default: retro")));
  CHECK_FALSE(parseOriginalLook(replaced(yaml, "fallback_size: ", "fallback_size: -")));
  CHECK_FALSE(parseOriginalLook(replaced(yaml, "family:", "familia:")));
  // dwx cook keeps only the images under font/ as PNG, and the bitmap font reads their exact
  // pixels.
  const auto elsewhere =
      parseOriginalLook(replaced(yaml, "atlas: font/main", "atlas: texture/font"));
  REQUIRE_FALSE(elsewhere.has_value());
  CHECK(elsewhere.error().message.contains("it must live under font/"));
  CHECK(parseOriginalLook(replaced(yaml, "atlas: font/main", "atlas: font/large")).has_value());
}

TEST_CASE("the game pack's proportional font places its glyphs with their kerning") {
  const std::filesystem::path pack = test_support::gamePack();
  const std::string png = readFile(pack / "font/proportional.png");
  auto atlas = assets::decodePng(std::as_bytes(std::span{png.data(), png.size()}));
  REQUIRE_MESSAGE(atlas.has_value(), atlas.error().message);
  auto font =
      BitmapFont::parse(readFile(pack / "font/proportional_meta.yaml"), std::move(*atlas), 9);
  REQUIRE_MESSAGE(font.has_value(), font.error().message);
  CHECK(font->extras().fixedSpace);
  REQUIRE(font->glyph(U' ') != nullptr);
  CHECK(font->glyph(U' ')->advance == 4);
  REQUIRE(font->glyph(U'A') != nullptr);
  CHECK(font->glyph(U'A')->advance == 7);
  CHECK(font->glyph(U'1')->advance == font->glyph(U'8')->advance);
  CHECK(font->glyph(U'\u2019') != nullptr);
  for (const char32_t extra :
       std::u32string_view{U"\u0153\u0152\u201E\u00B0\u00BA\u2192\u2190|<>"}) {
    CHECK(font->glyph(extra) != nullptr);
  }
  CHECK(font->extras().kern(U'T', U'a') == -1);
  CHECK(font->extras().kern(U'r', U'.') == -1);
  CHECK(font->extras().kern(U'W', U'a') == 0);
  CHECK(font->extras().kern(U'a', U'T') == 0);
  REQUIRE(font->glyph(U'm', true) != nullptr);
  CHECK(font->glyph(U'm', true)->advance < font->glyph(U'm')->advance);
  CHECK(font->glyph(U'A', true) == font->glyph(U'A'));
}

TEST_CASE("a font takes the glyphs it lacks from another of the same cell size") {
  constexpr std::string_view OneLetter = R"yaml(cell_width: 2
cell_height: 2
glyphs:
  - {character: "%", x: 0, y: 0, width: 3}
)yaml";
  const auto image = [](std::byte ink) {
    return assets::Image{.width = 2, .height = 2, .pixels = std::vector<std::byte>(16, ink)};
  };
  auto own = BitmapFont::parse(replaced(OneLetter, "%", "A"), image(std::byte{0}), 2);
  auto other = BitmapFont::parse(replaced(OneLetter, "%", "B"), image(std::byte{0xFF}), 2);
  REQUIRE(own.has_value());
  REQUIRE(other.has_value());
  own->addMissingFrom(*other);
  const BitmapGlyph* letterB = own->glyph(U'B');
  REQUIRE(letterB != nullptr);
  CHECK(letterB->advance == 3);
  CHECK(own->inkRight(*letterB) == 1);
  CHECK(own->inkRight(*own->glyph(U'A')) == -1);
}

} // namespace dwe::ui
