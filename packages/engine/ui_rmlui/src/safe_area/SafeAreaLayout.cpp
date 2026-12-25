#include "safe_area/SafeAreaLayout.hpp"

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/ID.h>
#include <RmlUi/Core/Property.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "document/UiSettings.hpp"

namespace dwe::ui {

namespace {

struct Side {
  std::string_view name;
  const char* setting;
  Rml::PropertyId anchor;
  Rml::PropertyId margin;
  Rml::PropertyId size;

  [[nodiscard]] constexpr char flag() const { return name.front(); }
};

constexpr std::array Sides{Side{"left", "safe_area.left", Rml::PropertyId::Left,
                                Rml::PropertyId::MarginLeft, Rml::PropertyId::Width},
                           Side{"top", "safe_area.top", Rml::PropertyId::Top,
                                Rml::PropertyId::MarginTop, Rml::PropertyId::Height},
                           Side{"right", "safe_area.right", Rml::PropertyId::Right,
                                Rml::PropertyId::MarginRight, Rml::PropertyId::Width},
                           Side{"bottom", "safe_area.bottom", Rml::PropertyId::Bottom,
                                Rml::PropertyId::MarginBottom, Rml::PropertyId::Height}};

// On a piece moved in: the sides whose margin is this layout's, not its script's, each with the
// pixels it was given ("l90 b84 ").
constexpr const char* InsetAttribute = "data-inset";
// On a document's body: the sides it keeps its pieces off.
constexpr const char* SidesAttribute = "safe-area";
constexpr float WholePercent = 100.0F;

bool isLength(const Rml::Property& property) {
  return Rml::Any(property.unit & (Rml::Unit::LENGTH | Rml::Unit::NUMBER));
}

bool isWhole(Rml::Element& element, Rml::PropertyId side) {
  const Rml::Property* size = element.GetProperty(side);
  return size != nullptr && size->unit == Rml::Unit::PERCENT && size->Get<float>() >= WholePercent;
}

bool isPinned(Rml::Element& element, Rml::PropertyId side) {
  const Rml::Property* anchor = element.GetProperty(side);
  return anchor != nullptr && isLength(*anchor) && anchor->Get<float>() == 0.0F;
}

// Whether the element is as large as the window: a layer, and no piece.
bool isLayer(Rml::Element& element) {
  using enum Rml::PropertyId;
  const bool wide =
      isWhole(element, Width) || (isPinned(element, Left) && isPinned(element, Right));
  const bool tall =
      isWhole(element, Height) || (isPinned(element, Top) && isPinned(element, Bottom));
  return wide && tall;
}

// What a script set on the element itself; GetLocalProperty gives the style sheet's too.
const Rml::Property* inlineProperty(Rml::Element& piece, Rml::PropertyId id) {
  const Rml::PropertyMap& set = piece.GetLocalStyleProperties();
  const auto found = set.find(id);
  return found == set.end() ? nullptr : &found->second;
}

bool isMargin(const Rml::Property* margin, float pixels) {
  return margin != nullptr && margin->unit == Rml::Unit::PX && margin->Get<float>() == pixels;
}

// The margin this layout gave the piece on that side, from its attribute.
std::optional<float> givenMargin(const std::string& flags, const Side& side) {
  const std::size_t at = flags.find(side.flag());
  if (at == std::string::npos) {
    return std::nullopt;
  }
  return std::strtof(flags.c_str() + at + 1, nullptr);
}

// Whether the inset can be added to the piece's margin on that side: a length of its sheet's. One a
// script sets is the script's business; its 0 is none.
bool canAddTo(Rml::Element& piece, const Side& side) {
  const Rml::Property* margin = piece.GetProperty(side.margin);
  const Rml::Property* script = inlineProperty(piece, side.margin);
  return margin != nullptr && isLength(*margin) &&
         (script == nullptr || script->Get<float>() == 0.0F);
}

// Whether the piece hangs from that side's half of the window: one past the middle is not near it.
bool isNear(Rml::Element& piece, const Side& side, const Rml::Property& anchor) {
  const Rml::Vector2i window = piece.GetContext()->GetDimensions();
  const int length = side.size == Rml::PropertyId::Width ? window.x : window.y;
  return piece.ResolveLength(anchor.GetNumericValue()) < static_cast<float>(length) / 2.0F;
}

// Whether the sheet has slid the piece out of the window by that side, as the original does with
// its clock and its bars under a menu.
bool isAway(Rml::Element& piece, const Side& side) {
  const Rml::Property* anchor = piece.GetProperty(side.anchor);
  if (anchor == nullptr || !isLength(*anchor)) {
    return false;
  }
  const float size =
      side.size == Rml::PropertyId::Width ? piece.GetOffsetWidth() : piece.GetOffsetHeight();
  const float place = piece.ResolveLength(anchor->GetNumericValue());
  return place < 0.0F && place <= -size;
}

// Whether the style sheet, not the script, puts the piece at a length from that side. A row as wide
// as the window has no side to move away from.
bool anchoredTo(Rml::Element& piece, const Side& side) {
  const Rml::Property* anchor = piece.GetProperty(side.anchor);
  return !isWhole(piece, side.size) && inlineProperty(piece, side.anchor) == nullptr &&
         anchor != nullptr && isLength(*anchor) && canAddTo(piece, side) &&
         isNear(piece, side, *anchor) && !isAway(piece, side);
}

bool setFlags(Rml::Element& piece, const std::string& before, const std::string& flags) {
  if (flags == before) {
    return false;
  }
  if (flags.empty()) {
    piece.RemoveAttribute(InsetAttribute);
  } else {
    piece.SetAttribute(InsetAttribute, flags);
  }
  return true;
}

bool isGiven(Rml::Element& piece, const Side& side, const std::string& flags) {
  const std::optional<float> given = givenMargin(flags, side);
  return given.has_value() && isMargin(inlineProperty(piece, side.margin), *given);
}

bool moveIn(Rml::Element& piece, const SafeAreaInsets& insets) {
  const std::string before = piece.GetAttribute<Rml::String>(InsetAttribute, "");
  std::string flags;
  bool moved = false;
  for (std::size_t index = 0; index < Sides.size(); ++index) {
    const Side& side = Sides.at(index);
    const float inset = insets.at(index);
    if (isGiven(piece, side, before)) {
      if (isAway(piece, side)) {
        piece.RemoveProperty(side.margin);
        moved = true;
      } else {
        flags += std::format("{}{} ", side.flag(), *givenMargin(before, side));
      }
    } else if (inset > 0.0F && anchoredTo(piece, side)) {
      const float own = piece.ResolveLength(piece.GetProperty(side.margin)->GetNumericValue());
      piece.SetProperty(side.margin, Rml::Property{own + inset, Rml::Unit::PX});
      flags += std::format("{}{} ", side.flag(), own + inset);
      moved = true;
    }
  }
  return setFlags(piece, before, flags) || moved;
}

void moveBack(Rml::Element& piece) {
  const std::string before = piece.GetAttribute<Rml::String>(InsetAttribute, "");
  for (const Side& side : Sides) {
    if (isGiven(piece, side, before)) {
      piece.RemoveProperty(side.margin);
    }
  }
  setFlags(piece, before, {});
}

// The moved pieces carry the attribute; a new sheet may have changed where they hang from.
bool moveAllBack(Rml::ElementDocument& document) {
  Rml::ElementList pieces;
  document.QuerySelectorAll(pieces, "[" + Rml::String{InsetAttribute} + "]");
  for (Rml::Element* piece : pieces) {
    moveBack(*piece);
  }
  return !pieces.empty();
}

// Every piece of the document: its absolute children, and those inside a layer as big as the window
// or a wrapper with no place of its own, which are themselves no pieces.
template <typename Move>
bool forEachPiece(Rml::Element& parent, const Move& move) {
  bool moved = false;
  for (int index = 0; index < parent.GetNumChildren(); ++index) {
    Rml::Element& child = *parent.GetChild(index);
    const Rml::Style::Position position = child.GetComputedValues().position();
    if (position == Rml::Style::Position::Static) {
      moved |= forEachPiece(child, move);
    } else if (position == Rml::Style::Position::Absolute) {
      moved |= isLayer(child) ? forEachPiece(child, move) : move(child);
    }
  }
  return moved;
}

} // namespace

SafeAreaInsets safeAreaOf(const UiSettings& settings) {
  SafeAreaInsets insets{};
  std::ranges::transform(Sides, insets.begin(), [&](const Side& side) {
    const UiValue value = settings.value(side.setting);
    const double* pixels = std::get_if<double>(&value);
    return pixels == nullptr ? 0.0F : static_cast<float>(*pixels);
  });
  return insets;
}

SafeAreaInsets insetsFor(const Rml::ElementDocument& document, bool modal,
                         const SafeAreaInsets& insets) {
  const bool named = document.HasAttribute(SidesAttribute);
  const auto sides = document.GetAttribute<Rml::String>(SidesAttribute, "");
  SafeAreaInsets kept{};
  for (std::size_t index = 0; index < Sides.size(); ++index) {
    if (named ? sides.contains(Sides.at(index).name) : !modal) {
      kept.at(index) = insets.at(index);
    }
  }
  return kept;
}

bool keepInSafeArea(Rml::ElementDocument& document, const SafeAreaInsets& insets,
                    SafeAreaPlacement& placed) {
  const SafeAreaPlacement now{.insets = insets,
                              .sheet = document.GetStyleSheetContainer(),
                              .scale = document.GetContext()->GetDensityIndependentPixelRatio()};
  bool moved = false;
  if (placed != now) {
    moved = moveAllBack(document);
    placed = now;
  }
  if (std::ranges::any_of(insets, [](float inset) { return inset > 0.0F; })) {
    moved |= forEachPiece(document, [&](Rml::Element& piece) { return moveIn(piece, insets); });
  }
  return moved;
}

} // namespace dwe::ui
