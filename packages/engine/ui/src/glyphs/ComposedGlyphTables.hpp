#pragma once

#include <array>
#include <string_view>

#include "glyphs/GlyphShapes.hpp"

// The letters and signs the original's bitmap font lacks, as compositions of its own glyphs or
// small drawings of our own. Nothing here comes from the game's data.
namespace dwe::ui::glyph_tables {

// The marks, drawn one pixel thick like the font's strokes.
constexpr std::array<std::string_view, 2> Acute{".#", "#."};
constexpr std::array<std::string_view, 2> Grave{"#.", ".#"};
constexpr std::array<std::string_view, 2> Circumflex{".#.", "#.#"};
constexpr std::array<std::string_view, 1> Diaeresis{"#.#"};
constexpr std::array<std::string_view, 2> Tilde{".#.#", "#.#."};
constexpr std::array<std::string_view, 2> Cedilla{".#", "#."};

constexpr Mark AcuteMark{.drawing = Acute};
constexpr Mark GraveMark{.drawing = Grave};
constexpr Mark CircumflexMark{.drawing = Circumflex};
constexpr Mark DiaeresisMark{.drawing = Diaeresis};
constexpr Mark TildeMark{.drawing = Tilde};
constexpr Mark CedillaMark{.drawing = Cedilla, .place = MarkPlace::Below};

// A letter and the base letter and mark it is composed of, and a second mark over the first one's
// result (Vietnamese ặ, ớ).
struct Accented {
  char32_t character;
  char32_t base;
  const Mark* mark;
  const Mark* second = nullptr;
};

constexpr std::array AccentedLetters{
    Accented{.character = U'á', .base = U'a', .mark = &AcuteMark},
    Accented{.character = U'à', .base = U'a', .mark = &GraveMark},
    Accented{.character = U'â', .base = U'a', .mark = &CircumflexMark},
    Accented{.character = U'ä', .base = U'a', .mark = &DiaeresisMark},
    Accented{.character = U'ã', .base = U'a', .mark = &TildeMark},
    Accented{.character = U'é', .base = U'e', .mark = &AcuteMark},
    Accented{.character = U'è', .base = U'e', .mark = &GraveMark},
    Accented{.character = U'ê', .base = U'e', .mark = &CircumflexMark},
    Accented{.character = U'ë', .base = U'e', .mark = &DiaeresisMark},
    Accented{.character = U'í', .base = U'i', .mark = &AcuteMark},
    Accented{.character = U'ì', .base = U'i', .mark = &GraveMark},
    Accented{.character = U'î', .base = U'i', .mark = &CircumflexMark},
    Accented{.character = U'ï', .base = U'i', .mark = &DiaeresisMark},
    Accented{.character = U'ó', .base = U'o', .mark = &AcuteMark},
    Accented{.character = U'ò', .base = U'o', .mark = &GraveMark},
    Accented{.character = U'ô', .base = U'o', .mark = &CircumflexMark},
    Accented{.character = U'ö', .base = U'o', .mark = &DiaeresisMark},
    Accented{.character = U'õ', .base = U'o', .mark = &TildeMark},
    Accented{.character = U'ú', .base = U'u', .mark = &AcuteMark},
    Accented{.character = U'ù', .base = U'u', .mark = &GraveMark},
    Accented{.character = U'û', .base = U'u', .mark = &CircumflexMark},
    Accented{.character = U'ü', .base = U'u', .mark = &DiaeresisMark},
    Accented{.character = U'ñ', .base = U'n', .mark = &TildeMark},
    Accented{.character = U'ç', .base = U'c', .mark = &CedillaMark},
    Accented{.character = U'ý', .base = U'y', .mark = &AcuteMark},
    Accented{.character = U'ÿ', .base = U'y', .mark = &DiaeresisMark},
    Accented{.character = U'Á', .base = U'A', .mark = &AcuteMark},
    Accented{.character = U'À', .base = U'A', .mark = &GraveMark},
    Accented{.character = U'Â', .base = U'A', .mark = &CircumflexMark},
    Accented{.character = U'Ä', .base = U'A', .mark = &DiaeresisMark},
    Accented{.character = U'Ã', .base = U'A', .mark = &TildeMark},
    Accented{.character = U'É', .base = U'E', .mark = &AcuteMark},
    Accented{.character = U'È', .base = U'E', .mark = &GraveMark},
    Accented{.character = U'Ê', .base = U'E', .mark = &CircumflexMark},
    Accented{.character = U'Ë', .base = U'E', .mark = &DiaeresisMark},
    Accented{.character = U'Í', .base = U'I', .mark = &AcuteMark},
    Accented{.character = U'Ì', .base = U'I', .mark = &GraveMark},
    Accented{.character = U'Î', .base = U'I', .mark = &CircumflexMark},
    Accented{.character = U'Ï', .base = U'I', .mark = &DiaeresisMark},
    Accented{.character = U'Ó', .base = U'O', .mark = &AcuteMark},
    Accented{.character = U'Ò', .base = U'O', .mark = &GraveMark},
    Accented{.character = U'Ô', .base = U'O', .mark = &CircumflexMark},
    Accented{.character = U'Ö', .base = U'O', .mark = &DiaeresisMark},
    Accented{.character = U'Õ', .base = U'O', .mark = &TildeMark},
    Accented{.character = U'Ú', .base = U'U', .mark = &AcuteMark},
    Accented{.character = U'Ù', .base = U'U', .mark = &GraveMark},
    Accented{.character = U'Û', .base = U'U', .mark = &CircumflexMark},
    Accented{.character = U'Ü', .base = U'U', .mark = &DiaeresisMark},
    Accented{.character = U'Ñ', .base = U'N', .mark = &TildeMark},
    Accented{.character = U'Ç', .base = U'C', .mark = &CedillaMark},
    Accented{.character = U'Ý', .base = U'Y', .mark = &AcuteMark},
};

// A sign turned over from one of the font's: upside down (¡ from !), or also mirrored (¿ from ?).
struct Turned {
  char32_t character;
  char32_t base;
  bool mirrored;
};

constexpr std::array TurnedSigns{
    Turned{.character = U'¡', .base = U'!', .mirrored = false},
    Turned{.character = U'¿', .base = U'?', .mirrored = true},
};

// The signs drawn whole: rows of the drawing from `top`, and the advance.
struct Drawn {
  char32_t character;
  Drawing drawing;
  int top;
  int advance;
};

constexpr std::array<std::string_view, 5> LeftGuillemet{"..#..#", ".#..#.", "#..#..", ".#..#.",
                                                        "..#..#"};
constexpr std::array<std::string_view, 5> RightGuillemet{"#..#..", ".#..#.", "..#..#", ".#..#.",
                                                         "#..#.."};
constexpr std::array<std::string_view, 6> MasculineOrdinal{".##.", "#..#", "#..#",
                                                           ".##.", "....", "####"};
constexpr std::array<std::string_view, 6> FeminineOrdinal{".##.", "#..#", "#.##",
                                                          ".#.#", "....", "####"};
constexpr std::array<std::string_view, 2> Ellipsis{".##..##..##", ".##..##..##"};
constexpr std::array<std::string_view, 2> MiddleDot{"..##", "..##"};
// The German sharp s, as tall as the font's b and h (rows 0 to 8) and as wide as their bowls.
constexpr std::array<std::string_view, 9> SharpS{".####.", "#....#", "#....#", "#...#.", "#.##..",
                                                 "#...#.", "#....#", "#....#", "#.###."};
// The low quotes (German and others) sit where the comma does; the single guillemets are the
// double ones' halves.
constexpr std::array<std::string_view, 3> LowDoubleQuote{"..#.#", "..#.#", ".#.#."};
constexpr std::array<std::string_view, 3> LowSingleQuote{"..#", "..#", ".#."};
constexpr std::array<std::string_view, 5> LeftSingleGuillemet{"..#", ".#.", "#..", ".#.", "..#"};
constexpr std::array<std::string_view, 5> RightSingleGuillemet{"#..", ".#.", "..#", ".#.", "#.."};

// In rows of the original's 11-row cells: the guillemets sit on the small letters' middle, the
// ordinals at the capitals' top, the dots where the font's full stop has its own.
constexpr int GuillemetTop = 3;
constexpr int OrdinalTop = 0;
constexpr int StopTop = 7;
constexpr int MiddleDotTop = 4;
constexpr int TallTop = 0;
constexpr int LowQuoteTop = 7;
constexpr int LetterAdvance = 8;
constexpr int SingleGuillemetAdvance = 5;
constexpr int SmallAdvance = 8;
constexpr int OrdinalAdvance = 6;
constexpr int EllipsisAdvance = 12;
constexpr int DotAdvance = 5;

constexpr std::array DrawnSigns{
    Drawn{
        .character = U'«', .drawing = LeftGuillemet, .top = GuillemetTop, .advance = SmallAdvance},
    Drawn{
        .character = U'»', .drawing = RightGuillemet, .top = GuillemetTop, .advance = SmallAdvance},
    Drawn{.character = U'º',
          .drawing = MasculineOrdinal,
          .top = OrdinalTop,
          .advance = OrdinalAdvance},
    Drawn{.character = U'ª',
          .drawing = FeminineOrdinal,
          .top = OrdinalTop,
          .advance = OrdinalAdvance},
    Drawn{.character = U'…', .drawing = Ellipsis, .top = StopTop, .advance = EllipsisAdvance},
    Drawn{.character = U'·', .drawing = MiddleDot, .top = MiddleDotTop, .advance = DotAdvance},
    Drawn{.character = U'ß', .drawing = SharpS, .top = TallTop, .advance = LetterAdvance},
    Drawn{
        .character = U'„', .drawing = LowDoubleQuote, .top = LowQuoteTop, .advance = LetterAdvance},
    Drawn{.character = U'‚', .drawing = LowSingleQuote, .top = LowQuoteTop, .advance = DotAdvance},
    Drawn{.character = U'‹',
          .drawing = LeftSingleGuillemet,
          .top = GuillemetTop,
          .advance = SingleGuillemetAdvance},
    Drawn{.character = U'›',
          .drawing = RightSingleGuillemet,
          .top = GuillemetTop,
          .advance = SingleGuillemetAdvance},
};

// The ligatures made of two of the font's letters, the second drawn from the first's last inked
// column on, so the two share that stroke. One wider than the cell is left to the fallback font
// (the capitals Æ and Œ in the original's cells).
struct Joined {
  char32_t character;
  char32_t first;
  char32_t second;
};

constexpr std::array JoinedLetters{
    Joined{.character = U'æ', .first = U'a', .second = U'e'},
    Joined{.character = U'œ', .first = U'o', .second = U'e'},
    Joined{.character = U'Æ', .first = U'A', .second = U'E'},
    Joined{.character = U'Œ', .first = U'O', .second = U'E'},
};

} // namespace dwe::ui::glyph_tables
