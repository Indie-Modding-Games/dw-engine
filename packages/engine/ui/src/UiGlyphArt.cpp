#include <GamepadSymbols.hpp>
#include <UiGlyphArt.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "glyphs/ModernGlyphs.hpp"

namespace dwe::ui {
namespace {

// --- Pixel drawings: rows of '#' (ink) and '.' (clear), and for the positions '+' (the button
// meant, in the light ink) and 'o' (the other three, in the dark one).

struct Bitmap {
  std::string_view name;
  std::array<std::string_view, 5> rows;
};

// The glyphs' own 3 x 5 capitals.
constexpr std::array SmallFont{
    Bitmap{"A", {".#.", "#.#", "###", "#.#", "#.#"}},
    Bitmap{"B", {"##.", "#.#", "##.", "#.#", "##."}},
    Bitmap{"C", {".##", "#..", "#..", "#..", ".##"}},
    Bitmap{"D", {"##.", "#.#", "#.#", "#.#", "##."}},
    Bitmap{"E", {"###", "#..", "##.", "#..", "###"}},
    Bitmap{"F", {"###", "#..", "##.", "#..", "#.."}},
    Bitmap{"G", {".##", "#..", "#.#", "#.#", ".##"}},
    Bitmap{"H", {"#.#", "#.#", "###", "#.#", "#.#"}},
    Bitmap{"I", {"###", ".#.", ".#.", ".#.", "###"}},
    Bitmap{"J", {"..#", "..#", "..#", "#.#", ".#."}},
    Bitmap{"K", {"#.#", "#.#", "##.", "#.#", "#.#"}},
    Bitmap{"L", {"#..", "#..", "#..", "#..", "###"}},
    Bitmap{"M", {"#.#", "###", "###", "#.#", "#.#"}},
    Bitmap{"N", {"##.", "#.#", "#.#", "#.#", "#.#"}},
    Bitmap{"O", {"###", "#.#", "#.#", "#.#", "###"}},
    Bitmap{"P", {"##.", "#.#", "##.", "#..", "#.."}},
    Bitmap{"Q", {".#.", "#.#", "#.#", "##.", ".##"}},
    Bitmap{"R", {"##.", "#.#", "##.", "#.#", "#.#"}},
    Bitmap{"S", {".##", "#..", ".#.", "..#", "##."}},
    Bitmap{"T", {"###", ".#.", ".#.", ".#.", ".#."}},
    Bitmap{"U", {"#.#", "#.#", "#.#", "#.#", "###"}},
    Bitmap{"V", {"#.#", "#.#", "#.#", "#.#", ".#."}},
    Bitmap{"W", {"#.#", "#.#", "###", "###", "#.#"}},
    Bitmap{"X", {"#.#", "#.#", ".#.", "#.#", "#.#"}},
    Bitmap{"Y", {"#.#", "#.#", ".#.", ".#.", ".#."}},
    Bitmap{"Z", {"###", "..#", ".#.", "#..", "###"}},
    Bitmap{"0", {".#.", "#.#", "#.#", "#.#", ".#."}},
    Bitmap{"1", {".#.", "##.", ".#.", ".#.", "###"}},
    Bitmap{"2", {"##.", "..#", ".#.", "#..", "###"}},
    Bitmap{"3", {"##.", "..#", ".#.", "..#", "##."}},
    Bitmap{"4", {"#.#", "#.#", "###", "..#", "..#"}},
    Bitmap{"5", {"###", "#..", "##.", "..#", "##."}},
    Bitmap{"6", {".##", "#..", "###", "#.#", "###"}},
    Bitmap{"7", {"###", "..#", ".#.", ".#.", ".#."}},
    Bitmap{"8", {"###", "#.#", "###", "#.#", "###"}},
    Bitmap{"9", {"###", "#.#", "###", "..#", "##."}},
    Bitmap{"+", {"...", ".#.", "###", ".#.", "..."}},
    Bitmap{"-", {"...", "...", "###", "...", "..."}},
    Bitmap{"=", {"...", "###", "...", "###", "..."}},
    Bitmap{",", {"...", "...", "...", ".#.", "#.."}},
    Bitmap{".", {"...", "...", "...", "...", ".#."}},
    Bitmap{"?", {"##.", "..#", ".#.", "...", ".#."}},
};

// Larger letters for a face button that shows one (its family's letters), and the named symbols.
constexpr std::array Symbols{
    Bitmap{"A", {"..#..", ".#.#.", "#...#", "#####", "#...#"}},
    Bitmap{"B", {"####.", "#...#", "####.", "#...#", "####."}},
    Bitmap{"X", {"#...#", ".#.#.", "..#..", ".#.#.", "#...#"}},
    Bitmap{"Y", {"#...#", ".#.#.", "..#..", "..#..", "..#.."}},
    Bitmap{"@cross", {"##...##", "..#.#..", "...#...", "..#.#..", "##...##"}},
    Bitmap{"@circle", {".#####.", "#.....#", "#.....#", "#.....#", ".#####."}},
    Bitmap{"@square", {"#####", "#...#", "#...#", "#...#", "#####"}},
    Bitmap{"@triangle", {"...#...", "..#.#..", ".#...#.", "#.....#", "#######"}},
    Bitmap{input::gamepad::symbols::Accept, {"....#", "...##", "#.##.", ".##..", "..#.."}},
    Bitmap{input::gamepad::symbols::Back, {"..#..", ".#...", "#####", ".#...", "..#.."}},
    Bitmap{"@south", {"...o...", ".......", "o.....o", "..+++..", "..+++.."}},
    Bitmap{"@east", {"...o...", "....+++", "o...+++", ".......", "...o..."}},
    Bitmap{"@west", {"...o...", "+++....", "+++...o", ".......", "...o..."}},
    Bitmap{"@north", {"..+++..", "..+++..", "o.....o", ".......", "...o..."}},
    Bitmap{"@space", {"...........", "...........", "...........", "#.........#", "###########"}},
    Bitmap{"@enter", {"....#", "....#", ".#..#", "#####", ".#..."}},
    Bitmap{"@backspace", {"..#..", ".#...", "#####", ".#...", "..#.."}},
    Bitmap{"@slash", {"..#", "..#", ".#.", "#..", "#.."}},
    Bitmap{"@up", {"..#..", ".###.", "#.#.#", "..#..", "..#.."}},
    Bitmap{"@down", {"..#..", "..#..", "#.#.#", ".###.", "..#.."}},
    Bitmap{"@left", {"..#..", ".#...", "#####", ".#...", "..#.."}},
    Bitmap{"@right", {"..#..", "...#.", "#####", "...#.", "..#.."}},
    Bitmap{"@dpad_up", {".+++.", "o.+.o", "ooooo", "o.o.o", ".ooo."}},
    Bitmap{"@dpad_down", {".ooo.", "o.o.o", "ooooo", "o.+.o", ".+++."}},
    Bitmap{"@dpad_left", {".ooo.", "+.o.o", "++ooo", "+.o.o", ".ooo."}},
    Bitmap{"@dpad_right", {".ooo.", "o.o.+", "ooo++", "o.o.+", ".ooo."}},
    Bitmap{"@left_bracket", {"##", "#.", "#.", "#.", "##"}},
    Bitmap{"@right_bracket", {"##", ".#", ".#", ".#", "##"}},
    Bitmap{"@backslash", {"#..", "#..", ".#.", "..#", "..#"}},
    Bitmap{"@semicolon", {"..", ".#", "..", ".#", "#."}},
    Bitmap{"@apostrophe", {"#", "#", ".", ".", "."}},
    Bitmap{"@grave", {"#.", ".#", "..", "..", ".."}},
    Bitmap{"@angle_bracket", {"..#", ".#.", "#..", ".#.", "..#"}},
    Bitmap{"@tab", {"...#.#", "....##", "######", "....##", "...#.#"}},
    Bitmap{"@shift", {"..#..", ".#.#.", "##.##", ".#.#.", ".###."}},
    Bitmap{"@caps_lock", {"..#..", ".###.", "#####", ".....", "#####"}},
    Bitmap{input::gamepad::symbols::Menu, {"#####", ".....", "#####", ".....", "#####"}},
    Bitmap{input::gamepad::symbols::View, {"###..", "#.###", "###.#", "..#.#", "..###"}},
    Bitmap{"@home", {"..#..", ".###.", "#####", ".#.#.", ".###."}},
    Bitmap{"@mouse_left", {".#oo.", "##o.o", "ooooo", "o...o", ".ooo."}},
    Bitmap{"@mouse_right", {".oo#.", "o.o##", "ooooo", "o...o", ".ooo."}},
    Bitmap{"@mouse_middle", {".o#o.", "o.#.o", "ooooo", "o...o", ".ooo."}},
};

const Bitmap* findBitmap(std::span<const Bitmap> set, std::string_view name) {
  const auto found = std::ranges::find(set, name, &Bitmap::name);
  return found == set.end() ? nullptr : &*found;
}

int bitmapWidth(const Bitmap& bitmap) {
  return static_cast<int>(bitmap.rows.front().size());
}

// The bitmaps a symbol is drawn with, left to right, one clear column apart for a text.
std::vector<const Bitmap*> symbolBitmaps(std::string_view symbol) {
  if (const Bitmap* named = findBitmap(Symbols, symbol); named != nullptr) {
    return {named};
  }
  std::vector<const Bitmap*> letters;
  for (const char c : symbol) {
    const Bitmap* letter = findBitmap(SmallFont, std::string_view{&c, 1});
    letters.push_back(letter != nullptr ? letter : findBitmap(SmallFont, "?"));
  }
  if (letters.empty()) {
    letters.push_back(findBitmap(SmallFont, "?"));
  }
  return letters;
}

int symbolWidth(std::string_view symbol) {
  int width = 0;
  for (const Bitmap* bitmap : symbolBitmaps(symbol)) {
    width += bitmapWidth(*bitmap) + (width > 0 ? 1 : 0);
  }
  return width;
}

// --- The classic drawings: the original's greys and the light blue of its confirm button's mark.

struct Rgba {
  std::uint8_t r = 0;
  std::uint8_t g = 0;
  std::uint8_t b = 0;
  std::uint8_t a = 0;
};

constexpr Rgba ArtOutline{24, 24, 24, 255};
constexpr Rgba Base{49, 49, 49, 255};
constexpr Rgba BaseLight{65, 65, 65, 255};
constexpr Rgba Cap{106, 106, 106, 255};
constexpr Rgba CapLight{139, 139, 139, 255};
constexpr Rgba CapEdge{90, 90, 90, 255};
constexpr Rgba ArtInk{98, 180, 246, 255};
constexpr Rgba InkShadow{74, 98, 139, 255};

constexpr int ClassicHeight = 12;
constexpr int ButtonWidth = 16;
constexpr int CapMargin = 3; // clear columns of cap on each side of the symbol
constexpr int Frames = 3;

class Canvas {
public:
  Canvas(int width, int height)
      : width_{width}, height_{height},
        pixels_(static_cast<std::size_t>(width) * static_cast<std::size_t>(height)) {}

  void set(int x, int y, Rgba color) {
    if (x >= 0 && y >= 0 && x < width_ && y < height_) {
      pixels_[(static_cast<std::size_t>(y) * static_cast<std::size_t>(width_)) +
              static_cast<std::size_t>(x)] = color;
    }
  }

  [[nodiscard]] assets::Image image() const {
    assets::Image image{.width = static_cast<std::uint32_t>(width_),
                        .height = static_cast<std::uint32_t>(height_),
                        .pixels = {}};
    image.pixels.reserve(pixels_.size() * 4);
    for (const Rgba& pixel : pixels_) {
      for (const std::uint8_t channel : {pixel.r, pixel.g, pixel.b, pixel.a}) {
        image.pixels.push_back(static_cast<std::byte>(channel));
      }
    }
    return image;
  }

  [[nodiscard]] int width() const { return width_; }

private:
  int width_;
  int height_;
  std::vector<Rgba> pixels_;
};

// An ellipse through pixel centres, filled with `fill` and ringed with `edge`.
void ellipse(Canvas& canvas, double cx, double cy, double rx, double ry, Rgba fill, Rgba edge) {
  const auto inside = [&](int x, int y) {
    const double dx = (x + 0.5 - cx) / rx;
    const double dy = (y + 0.5 - cy) / ry;
    return (dx * dx) + (dy * dy) <= 1.0;
  };
  for (int y = 0; y < ClassicHeight; ++y) {
    for (int x = 0; x < canvas.width(); ++x) {
      if (!inside(x, y)) {
        continue;
      }
      const bool rim =
          !inside(x - 1, y) || !inside(x + 1, y) || !inside(x, y - 1) || !inside(x, y + 1);
      canvas.set(x, y, rim ? edge : fill);
    }
  }
}

// A rectangle with its corner pixels cut, filled with `fill` and ringed with `edge`.
void roundRect(Canvas& canvas, int left, int top, int right, int bottom, Rgba fill, Rgba edge) {
  for (int y = top; y <= bottom; ++y) {
    for (int x = left; x <= right; ++x) {
      const bool corner = (x == left || x == right) && (y == top || y == bottom);
      if (corner) {
        continue;
      }
      const bool rim = x == left || x == right || y == top || y == bottom;
      canvas.set(x, y, rim ? edge : fill);
    }
  }
}

// One pass of a bitmap at (left, top): its shadow, a pixel below, of every ink but the dark one,
// or its ink.
void stampPass(Canvas& canvas, const Bitmap& bitmap, int left, int top, bool shadow) {
  for (int row = 0; row < static_cast<int>(bitmap.rows.size()); ++row) {
    const std::string_view line = bitmap.rows.at(static_cast<std::size_t>(row));
    for (int column = 0; column < static_cast<int>(line.size()); ++column) {
      const char cell = line[static_cast<std::size_t>(column)];
      if (cell == '.' || (shadow && cell == 'o')) {
        continue;
      }
      const Rgba color = shadow || cell == 'o' ? InkShadow : ArtInk;
      canvas.set(left + column, top + row + (shadow ? 1 : 0), color);
    }
  }
}

// The symbol's bitmaps at (left, top), in the ink with its shadow a pixel below.
void stamp(Canvas& canvas, std::string_view symbol, int left, int top) {
  int x = left;
  for (const Bitmap* bitmap : symbolBitmaps(symbol)) {
    stampPass(canvas, *bitmap, x, top, true);
    stampPass(canvas, *bitmap, x, top, false);
    x += bitmapWidth(*bitmap) + 1;
  }
}

assets::Image classicButton(std::string_view symbol, int frame) {
  Canvas canvas{ButtonWidth, ClassicHeight};
  // The base the button sits in, then its top, a pixel lower each frame.
  ellipse(canvas, 8.0, 7.5, 7.5, 4.5, Base, ArtOutline);
  for (int x = 3; x < 13; ++x) {
    canvas.set(x, 10, BaseLight);
  }
  const double top = 4.5 + frame;
  ellipse(canvas, 8.0, top, 6.5, 3.5, Cap, CapEdge);
  for (int x = 4; x < 12; ++x) {
    canvas.set(x, static_cast<int>(top) - 2, CapLight);
  }
  const int width = symbolWidth(symbol);
  stamp(canvas, symbol, (ButtonWidth - width) / 2, static_cast<int>(top) - 2);
  return canvas.image();
}

assets::Image classicCap(std::string_view symbol, int frame) {
  const int width = classicCapWidth(symbol);
  Canvas canvas{width, ClassicHeight};
  roundRect(canvas, 0, 3, width - 1, ClassicHeight - 1, Base, ArtOutline);
  for (int x = 2; x < width - 2; ++x) {
    canvas.set(x, ClassicHeight - 2, BaseLight);
  }
  const int top = frame;
  roundRect(canvas, 1, top, width - 2, top + 8, Cap, CapEdge);
  for (int x = 2; x < width - 2; ++x) {
    canvas.set(x, top + 1, CapLight);
  }
  stamp(canvas, symbol, (width - symbolWidth(symbol)) / 2, top + 2);
  return canvas.image();
}

} // namespace

bool classicDraws(std::string_view symbol) {
  if (findBitmap(Symbols, symbol) != nullptr) {
    return true;
  }
  return !symbol.empty() && std::ranges::all_of(symbol, [](char c) {
    return c != '?' && findBitmap(SmallFont, std::string_view{&c, 1}) != nullptr;
  });
}

int classicCapWidth(std::string_view symbol) {
  return std::max(ButtonWidth, symbolWidth(symbol) + (2 * CapMargin));
}

core::Result<assets::Image> drawGlyph(std::string_view path) {
  // modern/<symbol>, or classic/<button|cap>/<symbol>/<frame>.
  constexpr std::string_view ModernPrefix = "modern/";
  constexpr std::string_view ClassicPrefix = "classic/";
  if (path.starts_with(ModernPrefix)) {
    return modernGlyph(path.substr(ModernPrefix.size()));
  }
  if (!path.starts_with(ClassicPrefix)) {
    return core::fail(std::format("no glyph '{}'", path));
  }
  std::string_view rest = path.substr(ClassicPrefix.size());
  const std::size_t shapeEnd = rest.find('/');
  const std::size_t frameStart = rest.rfind('/');
  if (shapeEnd == std::string_view::npos || frameStart == shapeEnd) {
    return core::fail(std::format("no glyph '{}'", path));
  }
  const std::string_view shape = rest.substr(0, shapeEnd);
  const std::string_view symbol = rest.substr(shapeEnd + 1, frameStart - shapeEnd - 1);
  const std::string_view frameText = rest.substr(frameStart + 1);
  int frame = -1;
  const auto parsed = std::from_chars(frameText.data(), frameText.data() + frameText.size(), frame);
  if (parsed.ec != std::errc{} || parsed.ptr != frameText.data() + frameText.size() || frame < 0 ||
      frame >= Frames || symbol.empty()) {
    return core::fail(std::format("no glyph '{}'", path));
  }
  if (shape == "button") {
    return classicButton(symbol, frame);
  }
  if (shape == "cap") {
    return classicCap(symbol, frame);
  }
  return core::fail(std::format("no glyph '{}'", path));
}

} // namespace dwe::ui
