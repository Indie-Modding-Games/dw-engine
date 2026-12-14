#pragma once

#include <array>
#include <string_view>

#include "glyphs/ComposedGlyphTables.hpp"
#include "glyphs/GlyphShapes.hpp"

// The Central European, Nordic, Turkish and Vietnamese letters the original's bitmap font lacks,
// composed of its own glyphs and small marks of our own like ComposedGlyphTables.hpp's.
namespace dwe::ui::glyph_tables {

constexpr std::array<std::string_view, 1> Dot{"#"};
constexpr std::array<std::string_view, 2> Breve{"#.#", ".#."};
constexpr std::array<std::string_view, 3> Ring{".#.", "#.#", ".#."};
constexpr std::array<std::string_view, 2> Ogonek{"#.", ".#"};
constexpr std::array<std::string_view, 3> Stroke{"..#", ".#.", "#.."};
constexpr std::array<std::string_view, 1> Bar{"###"};
constexpr std::array<std::string_view, 2> Horn{".#", "#."};
constexpr std::array<std::string_view, 3> HookAbove{"##", ".#", "#."};
constexpr std::array<std::string_view, 2> DotBelow{".", "#"};
// Vietnamese's paired marks: the tone beside the circumflex, over the breve.
constexpr std::array<std::string_view, 3> CircumflexAcute{"....#", ".#.#.", "#.#.."};
constexpr std::array<std::string_view, 3> CircumflexGrave{"#....", ".#.#.", "..#.#"};
constexpr std::array<std::string_view, 3> CircumflexHook{"....##", ".#...#", "#.#.#."};
constexpr std::array<std::string_view, 4> CircumflexTilde{".#.#", "#.#.", ".#..", "#.#."};
constexpr std::array<std::string_view, 4> BreveAcute{"..#", ".#.", "#.#", ".#."};
constexpr std::array<std::string_view, 4> BreveGrave{"#..", ".#.", "#.#", ".#."};
constexpr std::array<std::string_view, 4> BreveHook{"##.", ".#.", "#.#", ".#."};
constexpr std::array<std::string_view, 4> BreveTilde{".#.#", "#.#.", "#..#", ".##."};

constexpr Mark NoDotMark{.drawing = {}};
constexpr Mark DotAboveMark{.drawing = Dot};
constexpr Mark BreveMark{.drawing = Breve};
constexpr Mark RingMark{.drawing = Ring};
constexpr Mark OgonekMark{.drawing = Ogonek, .place = MarkPlace::BelowRight};
constexpr Mark StrokeMark{.drawing = Stroke, .place = MarkPlace::Through};
constexpr Mark StrokeLeftMark{.drawing = Stroke, .place = MarkPlace::ThroughLeft};
constexpr Mark BarRightTopMark{.drawing = Bar, .place = MarkPlace::ThroughRightTop};
constexpr Mark BarLeftMark{.drawing = Bar, .place = MarkPlace::ThroughLeft};
constexpr Mark SlashMark{.drawing = Dot, .place = MarkPlace::Slash};
constexpr Mark HornMark{.drawing = Horn, .place = MarkPlace::Horn};
constexpr Mark HookAboveMark{.drawing = HookAbove};
constexpr Mark DotBelowMark{.drawing = DotBelow, .place = MarkPlace::Below};
constexpr Mark CircumflexAcuteMark{.drawing = CircumflexAcute};
constexpr Mark CircumflexGraveMark{.drawing = CircumflexGrave};
constexpr Mark CircumflexHookMark{.drawing = CircumflexHook};
constexpr Mark CircumflexTildeMark{.drawing = CircumflexTilde};
constexpr Mark BreveAcuteMark{.drawing = BreveAcute};
constexpr Mark BreveGraveMark{.drawing = BreveGrave};
constexpr Mark BreveHookMark{.drawing = BreveHook};
constexpr Mark BreveTildeMark{.drawing = BreveTilde};

constexpr std::array CentralEuropeanLetters{
    Accented{.character = U'ą', .base = U'a', .mark = &OgonekMark},
    Accented{.character = U'Ą', .base = U'A', .mark = &OgonekMark},
    Accented{.character = U'ę', .base = U'e', .mark = &OgonekMark},
    Accented{.character = U'Ę', .base = U'E', .mark = &OgonekMark},
    Accented{.character = U'ć', .base = U'c', .mark = &AcuteMark},
    Accented{.character = U'Ć', .base = U'C', .mark = &AcuteMark},
    Accented{.character = U'ń', .base = U'n', .mark = &AcuteMark},
    Accented{.character = U'Ń', .base = U'N', .mark = &AcuteMark},
    Accented{.character = U'ś', .base = U's', .mark = &AcuteMark},
    Accented{.character = U'Ś', .base = U'S', .mark = &AcuteMark},
    Accented{.character = U'ź', .base = U'z', .mark = &AcuteMark},
    Accented{.character = U'Ź', .base = U'Z', .mark = &AcuteMark},
    Accented{.character = U'ż', .base = U'z', .mark = &DotAboveMark},
    Accented{.character = U'Ż', .base = U'Z', .mark = &DotAboveMark},
    Accented{.character = U'ł', .base = U'l', .mark = &StrokeMark},
    Accented{.character = U'Ł', .base = U'L', .mark = &StrokeLeftMark},
    Accented{.character = U'ğ', .base = U'g', .mark = &BreveMark},
    Accented{.character = U'Ğ', .base = U'G', .mark = &BreveMark},
    Accented{.character = U'ş', .base = U's', .mark = &CedillaMark},
    Accented{.character = U'Ş', .base = U'S', .mark = &CedillaMark},
    Accented{.character = U'å', .base = U'a', .mark = &RingMark},
    Accented{.character = U'Å', .base = U'A', .mark = &RingMark},
    Accented{.character = U'ø', .base = U'o', .mark = &SlashMark},
    Accented{.character = U'Ø', .base = U'O', .mark = &SlashMark},
    Accented{.character = U'đ', .base = U'd', .mark = &BarRightTopMark},
    Accented{.character = U'Đ', .base = U'D', .mark = &BarLeftMark},
    Accented{.character = U'ı', .base = U'i', .mark = &NoDotMark},
    Accented{.character = U'İ', .base = U'I', .mark = &DotAboveMark},
};

constexpr std::array VietnameseLetters{
    Accented{.character = U'ă', .base = U'a', .mark = &BreveMark},
    Accented{.character = U'ơ', .base = U'o', .mark = &HornMark},
    Accented{.character = U'ư', .base = U'u', .mark = &HornMark},
    Accented{.character = U'ả', .base = U'a', .mark = &HookAboveMark},
    Accented{.character = U'ạ', .base = U'a', .mark = &DotBelowMark},
    Accented{.character = U'ẻ', .base = U'e', .mark = &HookAboveMark},
    Accented{.character = U'ẽ', .base = U'e', .mark = &TildeMark},
    Accented{.character = U'ẹ', .base = U'e', .mark = &DotBelowMark},
    Accented{.character = U'ỉ', .base = U'i', .mark = &HookAboveMark},
    Accented{.character = U'ĩ', .base = U'i', .mark = &TildeMark},
    Accented{.character = U'ị', .base = U'i', .mark = &DotBelowMark},
    Accented{.character = U'ỏ', .base = U'o', .mark = &HookAboveMark},
    Accented{.character = U'ọ', .base = U'o', .mark = &DotBelowMark},
    Accented{.character = U'ủ', .base = U'u', .mark = &HookAboveMark},
    Accented{.character = U'ũ', .base = U'u', .mark = &TildeMark},
    Accented{.character = U'ụ', .base = U'u', .mark = &DotBelowMark},
    Accented{.character = U'ỳ', .base = U'y', .mark = &GraveMark},
    Accented{.character = U'ỷ', .base = U'y', .mark = &HookAboveMark},
    Accented{.character = U'ỹ', .base = U'y', .mark = &TildeMark},
    Accented{.character = U'ỵ', .base = U'y', .mark = &DotBelowMark},
    Accented{.character = U'ắ', .base = U'a', .mark = &BreveAcuteMark},
    Accented{.character = U'ằ', .base = U'a', .mark = &BreveGraveMark},
    Accented{.character = U'ẳ', .base = U'a', .mark = &BreveHookMark},
    Accented{.character = U'ẵ', .base = U'a', .mark = &BreveTildeMark},
    Accented{.character = U'ặ', .base = U'a', .mark = &BreveMark, .second = &DotBelowMark},
    Accented{.character = U'ấ', .base = U'a', .mark = &CircumflexAcuteMark},
    Accented{.character = U'ầ', .base = U'a', .mark = &CircumflexGraveMark},
    Accented{.character = U'ẩ', .base = U'a', .mark = &CircumflexHookMark},
    Accented{.character = U'ẫ', .base = U'a', .mark = &CircumflexTildeMark},
    Accented{.character = U'ậ', .base = U'a', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'ế', .base = U'e', .mark = &CircumflexAcuteMark},
    Accented{.character = U'ề', .base = U'e', .mark = &CircumflexGraveMark},
    Accented{.character = U'ể', .base = U'e', .mark = &CircumflexHookMark},
    Accented{.character = U'ễ', .base = U'e', .mark = &CircumflexTildeMark},
    Accented{.character = U'ệ', .base = U'e', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'ố', .base = U'o', .mark = &CircumflexAcuteMark},
    Accented{.character = U'ồ', .base = U'o', .mark = &CircumflexGraveMark},
    Accented{.character = U'ổ', .base = U'o', .mark = &CircumflexHookMark},
    Accented{.character = U'ỗ', .base = U'o', .mark = &CircumflexTildeMark},
    Accented{.character = U'ộ', .base = U'o', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'ớ', .base = U'o', .mark = &HornMark, .second = &AcuteMark},
    Accented{.character = U'ờ', .base = U'o', .mark = &HornMark, .second = &GraveMark},
    Accented{.character = U'ở', .base = U'o', .mark = &HornMark, .second = &HookAboveMark},
    Accented{.character = U'ỡ', .base = U'o', .mark = &HornMark, .second = &TildeMark},
    Accented{.character = U'ợ', .base = U'o', .mark = &HornMark, .second = &DotBelowMark},
    Accented{.character = U'ứ', .base = U'u', .mark = &HornMark, .second = &AcuteMark},
    Accented{.character = U'ừ', .base = U'u', .mark = &HornMark, .second = &GraveMark},
    Accented{.character = U'ử', .base = U'u', .mark = &HornMark, .second = &HookAboveMark},
    Accented{.character = U'ữ', .base = U'u', .mark = &HornMark, .second = &TildeMark},
    Accented{.character = U'ự', .base = U'u', .mark = &HornMark, .second = &DotBelowMark},
    Accented{.character = U'Ă', .base = U'A', .mark = &BreveMark},
    Accented{.character = U'Ơ', .base = U'O', .mark = &HornMark},
    Accented{.character = U'Ư', .base = U'U', .mark = &HornMark},
    Accented{.character = U'Ả', .base = U'A', .mark = &HookAboveMark},
    Accented{.character = U'Ạ', .base = U'A', .mark = &DotBelowMark},
    Accented{.character = U'Ẻ', .base = U'E', .mark = &HookAboveMark},
    Accented{.character = U'Ẽ', .base = U'E', .mark = &TildeMark},
    Accented{.character = U'Ẹ', .base = U'E', .mark = &DotBelowMark},
    Accented{.character = U'Ỉ', .base = U'I', .mark = &HookAboveMark},
    Accented{.character = U'Ĩ', .base = U'I', .mark = &TildeMark},
    Accented{.character = U'Ị', .base = U'I', .mark = &DotBelowMark},
    Accented{.character = U'Ỏ', .base = U'O', .mark = &HookAboveMark},
    Accented{.character = U'Ọ', .base = U'O', .mark = &DotBelowMark},
    Accented{.character = U'Ủ', .base = U'U', .mark = &HookAboveMark},
    Accented{.character = U'Ũ', .base = U'U', .mark = &TildeMark},
    Accented{.character = U'Ụ', .base = U'U', .mark = &DotBelowMark},
    Accented{.character = U'Ỳ', .base = U'Y', .mark = &GraveMark},
    Accented{.character = U'Ỷ', .base = U'Y', .mark = &HookAboveMark},
    Accented{.character = U'Ỹ', .base = U'Y', .mark = &TildeMark},
    Accented{.character = U'Ỵ', .base = U'Y', .mark = &DotBelowMark},
    Accented{.character = U'Ắ', .base = U'A', .mark = &BreveAcuteMark},
    Accented{.character = U'Ằ', .base = U'A', .mark = &BreveGraveMark},
    Accented{.character = U'Ẳ', .base = U'A', .mark = &BreveHookMark},
    Accented{.character = U'Ẵ', .base = U'A', .mark = &BreveTildeMark},
    Accented{.character = U'Ặ', .base = U'A', .mark = &BreveMark, .second = &DotBelowMark},
    Accented{.character = U'Ấ', .base = U'A', .mark = &CircumflexAcuteMark},
    Accented{.character = U'Ầ', .base = U'A', .mark = &CircumflexGraveMark},
    Accented{.character = U'Ẩ', .base = U'A', .mark = &CircumflexHookMark},
    Accented{.character = U'Ẫ', .base = U'A', .mark = &CircumflexTildeMark},
    Accented{.character = U'Ậ', .base = U'A', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'Ế', .base = U'E', .mark = &CircumflexAcuteMark},
    Accented{.character = U'Ề', .base = U'E', .mark = &CircumflexGraveMark},
    Accented{.character = U'Ể', .base = U'E', .mark = &CircumflexHookMark},
    Accented{.character = U'Ễ', .base = U'E', .mark = &CircumflexTildeMark},
    Accented{.character = U'Ệ', .base = U'E', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'Ố', .base = U'O', .mark = &CircumflexAcuteMark},
    Accented{.character = U'Ồ', .base = U'O', .mark = &CircumflexGraveMark},
    Accented{.character = U'Ổ', .base = U'O', .mark = &CircumflexHookMark},
    Accented{.character = U'Ỗ', .base = U'O', .mark = &CircumflexTildeMark},
    Accented{.character = U'Ộ', .base = U'O', .mark = &CircumflexMark, .second = &DotBelowMark},
    Accented{.character = U'Ớ', .base = U'O', .mark = &HornMark, .second = &AcuteMark},
    Accented{.character = U'Ờ', .base = U'O', .mark = &HornMark, .second = &GraveMark},
    Accented{.character = U'Ở', .base = U'O', .mark = &HornMark, .second = &HookAboveMark},
    Accented{.character = U'Ỡ', .base = U'O', .mark = &HornMark, .second = &TildeMark},
    Accented{.character = U'Ợ', .base = U'O', .mark = &HornMark, .second = &DotBelowMark},
    Accented{.character = U'Ứ', .base = U'U', .mark = &HornMark, .second = &AcuteMark},
    Accented{.character = U'Ừ', .base = U'U', .mark = &HornMark, .second = &GraveMark},
    Accented{.character = U'Ử', .base = U'U', .mark = &HornMark, .second = &HookAboveMark},
    Accented{.character = U'Ữ', .base = U'U', .mark = &HornMark, .second = &TildeMark},
    Accented{.character = U'Ự', .base = U'U', .mark = &HornMark, .second = &DotBelowMark},
};

} // namespace dwe::ui::glyph_tables
