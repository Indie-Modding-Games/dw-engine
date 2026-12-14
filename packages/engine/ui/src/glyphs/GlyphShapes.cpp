#include "glyphs/GlyphShapes.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace dwe::ui {
namespace {

// A dot over the body (i, j) that a mark replaces: ink rows at the top no taller than this, with an
// empty row between them and the rest.
constexpr int MaxDotRows = 2;

void removeDot(GlyphCell& cell, const InkBox& box) {
  int gap = box.top;
  while (gap <= box.bottom && cell.rowHasInk(gap)) {
    ++gap;
  }
  if (gap > box.bottom || gap - box.top > MaxDotRows) {
    return;
  }
  for (int y = box.top; y < gap; ++y) {
    cell.setRow(y, std::vector<bool>(static_cast<std::size_t>(cell.width()), false));
  }
}

// How much merging two neighbouring rows costs: nothing for a row repeated three times or more
// (a long stroke), a little for a repeated pair (a short one), else the pixels that differ. Merging
// keeps the row with more ink.
constexpr double PairCost = 2.5;
// Of two equal costs, the merge nearer the letter's middle wins.
constexpr double MiddleWeight = 0.01;

int runLength(const std::vector<std::vector<bool>>& rows, std::size_t at) {
  std::size_t first = at;
  while (first > 0 && rows[first - 1] == rows[at]) {
    --first;
  }
  std::size_t last = at;
  while (last + 1 < rows.size() && rows[last + 1] == rows[at]) {
    ++last;
  }
  return static_cast<int>(last - first + 1);
}

double mergeCost(const std::vector<std::vector<bool>>& rows, std::size_t at) {
  const std::vector<bool>& upper = rows[at];
  const std::vector<bool>& lower = rows[at + 1];
  double cost = 0.0;
  if (upper == lower) {
    constexpr int LongStroke = 3;
    cost = runLength(rows, at) >= LongStroke ? 0.0 : PairCost;
  } else {
    for (std::size_t x = 0; x < upper.size(); ++x) {
      cost += upper[x] != lower[x] ? 1.0 : 0.0;
    }
  }
  const double middle = static_cast<double>(rows.size() - 1) / 2.0;
  return cost + (std::abs((static_cast<double>(at) + 0.5) - middle) * MiddleWeight);
}

// Squeezes the ink rows from `top` to `bottom` into `newTop` to `newBottom` by merging the
// neighbouring rows that cost least, so a capital makes room for its mark inside the line.
void squeeze(GlyphCell& cell, int top, int bottom, int newTop, int newBottom) {
  std::vector<std::vector<bool>> rows;
  for (int y = top; y <= bottom; ++y) {
    rows.push_back(cell.row(y));
  }
  const auto target = static_cast<std::size_t>(std::max(1, newBottom - newTop + 1));
  while (rows.size() > target) {
    std::size_t best = 0;
    for (std::size_t at = 1; at + 1 < rows.size(); ++at) {
      if (mergeCost(rows, at) < mergeCost(rows, best)) {
        best = at;
      }
    }
    const auto inkOf = [](const std::vector<bool>& row) { return std::ranges::count(row, true); };
    if (inkOf(rows[best + 1]) > inkOf(rows[best])) {
      rows[best] = rows[best + 1];
    }
    rows.erase(rows.begin() + static_cast<std::ptrdiff_t>(best) + 1);
  }
  const std::vector<bool> empty(static_cast<std::size_t>(cell.width()), false);
  for (int y = top; y <= bottom; ++y) {
    cell.setRow(y, empty);
  }
  for (std::size_t at = 0; at < rows.size(); ++at) {
    cell.setRow(newTop + static_cast<int>(at), rows[at]);
  }
}

// The marks that are not centred over or under the letter.
GlyphCell marked(GlyphCell cell, InkBox box, const Mark& mark) {
  const auto height = static_cast<int>(mark.drawing.size());
  const auto width = static_cast<int>(mark.drawing.front().size());
  const int middle = (box.top + box.bottom) / 2;
  switch (mark.place) {
  case MarkPlace::BelowRight: {
    const int lastRow = cell.height() - 1 - height;
    if (box.bottom > lastRow) {
      squeeze(cell, box.top, box.bottom, box.top, lastRow);
      box.bottom = lastRow;
    }
    draw(cell, mark.drawing, box.right - width + 1, box.bottom + 1);
    break;
  }
  case MarkPlace::Through:
    draw(cell, mark.drawing, ((box.left + box.right) / 2) - (width / 2), middle - (height / 2));
    break;
  case MarkPlace::ThroughLeft:
    draw(cell, mark.drawing, box.left - (width / 2), middle - (height / 2));
    break;
  case MarkPlace::ThroughRightTop:
    draw(cell, mark.drawing, box.right - (width / 2), box.top + 1);
    break;
  case MarkPlace::Horn:
    if (box.top < height - 1) {
      squeeze(cell, box.top, box.bottom, height - 1, box.bottom);
      box.top = height - 1;
    }
    draw(cell, mark.drawing, box.right, box.top - height + 1);
    break;
  case MarkPlace::Slash: {
    const int rows = box.bottom - box.top;
    for (int step = 0; step <= rows; ++step) {
      const int x =
          box.left + static_cast<int>(std::lround(static_cast<double>(step) *
                                                  (box.right - box.left) / std::max(1, rows)));
      cell.set(x, box.bottom - step);
    }
    break;
  }
  case MarkPlace::Above:
  case MarkPlace::Below:
    break;
  }
  return cell;
}

} // namespace

GlyphCell accented(GlyphCell cell, const Mark& mark, int advance) {
  if (mark.place == MarkPlace::Above) {
    if (const auto dotted = inkBox(cell)) {
      removeDot(cell, *dotted);
    }
    if (mark.drawing.empty()) {
      return cell;
    }
  }
  const auto found = inkBox(cell);
  if (!found || mark.drawing.empty()) {
    return cell;
  }
  const InkBox box = *found;
  if (mark.place != MarkPlace::Above && mark.place != MarkPlace::Below) {
    return marked(std::move(cell), box, mark);
  }
  const auto height = static_cast<int>(mark.drawing.size());
  const auto width = static_cast<int>(mark.drawing.front().size());
  const double centre = static_cast<double>(box.left + box.right) / 2.0;
  int left = static_cast<int>(std::floor(centre - (static_cast<double>(width - 1) / 2.0) + 0.5));
  left = advance >= width ? std::clamp(left, 0, advance - width) : 0;
  if (mark.place == MarkPlace::Below) {
    const int lastRow = cell.height() - 1 - height;
    const int bottom = std::min(box.bottom, lastRow);
    if (box.bottom > lastRow) {
      squeeze(cell, box.top, box.bottom, box.top, lastRow);
    }
    draw(cell, mark.drawing, left, bottom + 1);
    return cell;
  }
  if (box.top < height + 1) {
    squeeze(cell, box.top, box.bottom, height + 1, box.bottom);
    draw(cell, mark.drawing, left, 0);
    return cell;
  }
  draw(cell, mark.drawing, left, box.top - 1 - height);
  return cell;
}

std::optional<std::pair<GlyphCell, int>> joined(const GlyphCell& first, int firstAdvance,
                                                const GlyphCell& second) {
  const auto left = inkBox(first);
  const auto right = inkBox(second);
  if (!left || !right) {
    return std::nullopt;
  }
  const int shift = left->right - right->left;
  const int inkRight = right->right + shift;
  if (inkRight >= first.width()) {
    return std::nullopt;
  }
  GlyphCell result = first;
  for (int y = 0; y < second.height(); ++y) {
    for (int x = right->left; x <= right->right; ++x) {
      if (second.at(x, y)) {
        result.set(x + shift, y);
      }
    }
  }
  const int gap = std::max(1, firstAdvance - 1 - left->right);
  return std::pair{std::move(result), std::min(first.width(), inkRight + 1 + gap)};
}

GlyphCell turned(const GlyphCell& cell, bool mirrored) {
  GlyphCell result{cell.width(), cell.height()};
  const auto box = inkBox(cell);
  if (!box) {
    return result;
  }
  for (int y = box->top; y <= box->bottom; ++y) {
    for (int x = box->left; x <= box->right; ++x) {
      const int toX = mirrored ? box->left + box->right - x : x;
      result.set(toX, box->top + box->bottom - y, cell.at(x, y));
    }
  }
  return result;
}

} // namespace dwe::ui
