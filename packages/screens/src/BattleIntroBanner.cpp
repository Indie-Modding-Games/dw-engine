#include <BattleIntroBanner.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string_view>
#include <utility>
#include <vector>

#include "intro/BannerGeometry.hpp"

namespace dwe::screens {
namespace {

using intro::PieceHeight;
using intro::PieceWidth;

// Where each piece of the banner ends on its plane (battle_effect.c:
// BTL_BATTLE_START_TEXT_POSITIONS): the top-left corner of an 8 x 12 cell.
constexpr std::array<std::array<std::int32_t, 2>, BannerPieceCount> PiecePlaces{{
    {-172, -48}, {-164, -48}, {-156, -48}, {-148, -48}, {-140, -48}, {-172, -36}, {-164, -36},
    {-140, -36}, {-132, -36}, {-172, -24}, {-164, -24}, {-140, -24}, {-132, -24}, {-172, -12},
    {-164, -12}, {-156, -12}, {-148, -12}, {-140, -12}, {-172, 0},   {-164, 0},   {-140, 0},
    {-132, 0},   {-172, 12},  {-164, 12},  {-140, 12},  {-132, 12},  {-172, 24},  {-164, 24},
    {-140, 24},  {-132, 24},  {-172, 36},  {-164, 36},  {-156, 36},  {-148, 36},  {-140, 36},
    {-92, -48},  {-84, -48},  {-92, -36},  {-84, -36},  {-100, -24}, {-92, -24},  {-84, -24},
    {-76, -24},  {-108, -12}, {-100, -12}, {-76, -12},  {-68, -12},  {-108, 0},   {-100, 0},
    {-76, 0},    {-68, 0},    {-116, 12},  {-108, 12},  {-100, 12},  {-92, 12},   {-84, 12},
    {-76, 12},   {-68, 12},   {-60, 12},   {-116, 24},  {-108, 24},  {-68, 24},   {-60, 24},
    {-116, 36},  {-108, 36},  {-68, 36},   {-60, 36},   {-44, -48},  {-36, -48},  {-28, -48},
    {-20, -48},  {-12, -48},  {-4, -48},   {-28, -36},  {-20, -36},  {-28, -24},  {-20, -24},
    {-28, -12},  {-20, -12},  {-28, 0},    {-20, 0},    {-28, 12},   {-20, 12},   {-28, 24},
    {-20, 24},   {-28, 36},   {-20, 36},   {20, -48},   {28, -48},   {36, -48},   {44, -48},
    {52, -48},   {60, -48},   {36, -36},   {44, -36},   {36, -24},   {44, -24},   {36, -12},
    {44, -12},   {36, 0},     {44, 0},     {36, 12},    {44, 12},    {36, 24},    {44, 24},
    {36, 36},    {44, 36},    {76, -48},   {84, -48},   {76, -36},   {84, -36},   {76, -24},
    {84, -24},   {76, -12},   {84, -12},   {76, 0},     {84, 0},     {76, 12},    {84, 12},
    {76, 24},    {84, 24},    {76, 36},    {84, 36},    {92, 36},    {100, 36},   {108, 36},
    {116, 36},   {132, -48},  {140, -48},  {148, -48},  {156, -48},  {164, -48},  {172, -48},
    {132, -36},  {140, -36},  {132, -24},  {140, -24},  {132, -12},  {140, -12},  {148, -12},
    {156, -12},  {164, -12},  {172, -12},  {132, 0},    {140, 0},    {132, 12},   {140, 12},
    {132, 24},   {140, 24},   {132, 36},   {140, 36},   {148, 36},   {156, 36},   {164, 36},
    {172, 36},
}};

// BTL_initializeBattleStartText: each trail starts 24 long and, once its piece is in place, shrinks
// by 4 a frame.
constexpr std::int32_t TrailLength = 24;
constexpr std::int32_t TrailShrink = 4;
// The pieces start 500, 600 or 700 to one side by thirds of the table, give or take 50, and fly at
// 32, 64 or 96 a frame.
constexpr std::array<std::int32_t, 3> StartDistances{500, 600, 700};
constexpr std::array<std::size_t, 2> ThirdsFrom{0x33, 0x65};
// A banner in another language has its thirds at the same share of its pieces.
constexpr char ShapePiece = '#';
constexpr char ShapeRowEnd = '\n';
constexpr std::int32_t StartSpread = 100;
constexpr std::int32_t SpeedStep = 32;
constexpr std::int32_t Textures = 3;
// BTL_renderBattleStartTextBurst: each piece drifts away at 8/8 to 12/8 of its place a frame and
// turns 0x100 (of 0x1000) a frame on two of its axes, which its texture picks.
constexpr std::int32_t DriftEighths = 8;
constexpr std::int32_t DriftSpread = 5;
constexpr std::int32_t TurnStep = 0x100;
// A piece whose corner leaves these bounds, from the screen's centre, stops and counts as gone.
constexpr float BurstBoundX = 180.0F;
constexpr float BurstBoundY = 140.0F;
// The flash cycles three palettes, two frames each.
constexpr std::int32_t FlashFrames = 6;
constexpr std::int32_t FlashStep = 2;

// The banner's drawing as rows of cells, without the rows after its last piece.
class ShapeGrid {
public:
  explicit ShapeGrid(std::string_view shape) {
    for (std::size_t start = 0; start <= shape.size();) {
      const std::size_t end = std::min(shape.find(ShapeRowEnd, start), shape.size());
      rows_.push_back(shape.substr(start, end - start));
      start = end + 1;
    }
    while (!rows_.empty() && rows_.back().find(ShapePiece) == std::string_view::npos) {
      rows_.pop_back();
    }
    for (const std::string_view row : rows_) {
      columns_ = std::max(columns_, row.size());
    }
  }

  [[nodiscard]] std::size_t rows() const { return rows_.size(); }
  [[nodiscard]] std::size_t columns() const { return columns_; }
  [[nodiscard]] bool filled(std::size_t row, std::size_t column) const {
    return column < rows_.at(row).size() && rows_.at(row).at(column) == ShapePiece;
  }
  // A column with no piece ends a letter; so does the edge after the last column.
  [[nodiscard]] bool emptyColumn(std::size_t column) const {
    for (std::size_t row = 0; row < rows_.size() && column < columns_; ++row) {
      if (filled(row, column)) {
        return false;
      }
    }
    return true;
  }

private:
  std::vector<std::string_view> rows_;
  std::size_t columns_ = 0;
};

// The pieces of the letter between two columns, row by row; `origin` is the plane's top-left cell.
void addLetter(std::vector<BannerPlace>& places, const ShapeGrid& grid, std::size_t from,
               std::size_t to, BannerPlace origin) {
  for (std::size_t row = 0; row < grid.rows(); ++row) {
    for (std::size_t column = from; column < to; ++column) {
      if (grid.filled(row, column)) {
        places.push_back({.x = origin.x + (static_cast<std::int32_t>(column) * PieceWidth),
                          .y = origin.y + (static_cast<std::int32_t>(row) * PieceHeight)});
      }
    }
  }
}

void turn(intro::Angles& angles, std::uint8_t texture) {
  switch (texture) {
  case 0:
    angles[0] += TurnStep;
    angles[1] += TurnStep;
    break;
  case 1:
    angles[1] += TurnStep;
    angles[2] += TurnStep;
    break;
  default:
    angles[0] += TurnStep;
    angles[2] += TurnStep;
    break;
  }
}

} // namespace

std::vector<BannerPlace> bannerPlacesOf(std::string_view shape) {
  const ShapeGrid grid{shape};
  // Centred as the original's columns are: every x a multiple of 8 plus 4, so no piece sits on the
  // plane's centre (which would never drift off in the burst).
  const BannerPlace origin{.x = (static_cast<std::int32_t>(grid.columns()) / 2) * -PieceWidth +
                                (PieceWidth / 2),
                           .y = (static_cast<std::int32_t>(grid.rows()) / 2) * -PieceHeight};
  std::vector<BannerPlace> places;
  std::size_t letterStart = 0;
  for (std::size_t column = 0; column <= grid.columns(); ++column) {
    if (grid.emptyColumn(column)) {
      addLetter(places, grid, letterStart, column, origin);
      letterStart = column + 1;
    }
  }
  if (places.size() > BannerPieceSlots) {
    places.clear();
  }
  return places;
}

BattleIntroBanner::BattleIntroBanner(std::uint32_t seed, std::vector<BannerPlace> places)
    : random_(seed), places_{std::move(places)} {
  if (places_.empty()) {
    for (const auto& [x, y] : PiecePlaces) {
      places_.push_back({.x = x, .y = y});
    }
  }
  pieces_.resize(places_.size());
}

std::int32_t BattleIntroBanner::randomLimit(std::int32_t limit) {
  return std::uniform_int_distribution<std::int32_t>{0, limit - 1}(random_);
}

// battle_hud.c: BTL_initializeBattleStartText. Every piece first takes its trail and a texture,
// the order list is shuffled, then each piece takes a side and a speed and starts far off that side
// on its own row: the rolls go in that order.
void BattleIntroBanner::start() {
  finished_ = false;
  for (std::size_t index = 0; index < pieces_.size(); ++index) {
    Piece& piece = pieces_.at(index);
    piece.order = static_cast<std::int32_t>(index);
    piece.trail = TrailLength;
    piece.texture = static_cast<std::uint8_t>(randomLimit(Textures));
  }
  shufflePieces();
  for (std::size_t index = 0; index < pieces_.size(); ++index) {
    Piece& piece = pieces_.at(index);
    const BannerPlace& place = places_.at(index);
    const std::int32_t side = randomLimit(2) == 1 ? 1 : -1;
    piece.y = place.y;
    piece.targetX = place.x;
    piece.speed = -side * ((randomLimit(Textures) + 1) * SpeedStep);
    // The original's thirds of its 155 pieces, at the same share of another banner's.
    const std::size_t scaled = index * BannerPieceCount / pieces_.size();
    const auto third = static_cast<std::size_t>(
        std::ranges::count_if(ThirdsFrom, [scaled](std::size_t from) { return scaled >= from; }));
    piece.x = (side * StartDistances.at(third)) + randomLimit(StartSpread) - (StartSpread / 2);
    const std::int32_t drift = randomLimit(DriftSpread) + DriftEighths;
    piece.driftX = drift * place.x / DriftEighths;
    piece.driftY = drift * place.y / DriftEighths;
    piece.angles = {};
  }
}

// battle_hud.c: BTL_shuffleBattleStartTextPieces: each piece swaps its order with a random one,
// one randomLimit over the whole banner each. Nothing reads the order afterwards (the pieces are
// drawn and flown in table order), so what it leaves is its rolls.
void BattleIntroBanner::shufflePieces() {
  const auto count = static_cast<std::int32_t>(pieces_.size());
  for (Piece& piece : pieces_) {
    std::swap(piece.order, pieces_.at(static_cast<std::size_t>(randomLimit(count))).order);
  }
}

void BattleIntroBanner::startBurst() {
  bursting_ = true;
  flash_ = 0;
  finished_ = false;
}

// BTL_renderBattleStartText: the pieces fly to their places, then their trails shrink; a frame
// that starts with every trail gone flashes and raises BTL_BATTLE_TEXT_FINISHED.
void BattleIntroBanner::gather() {
  if (gathered_) {
    flash_ = (flashFrames_++ % FlashFrames) / FlashStep;
    finished_ = true;
  }
  for (Piece& piece : pieces_) {
    if (piece.x != piece.targetX) {
      piece.x += piece.speed;
      piece.x =
          piece.speed > 0 ? std::min(piece.x, piece.targetX) : std::max(piece.x, piece.targetX);
    } else if (piece.trail != 0) {
      piece.trail -= TrailShrink;
    }
  }
  gathered_ = std::ranges::all_of(pieces_, [](const Piece& piece) { return piece.trail == 0; });
}

// BTL_renderBattleStartTextBurst: every piece turns and drifts away until it leaves the screen. A
// piece stops once the first corner it is drawn with this frame (turned by its angles before this
// frame's turn) is off a 360 x 280 box round the screen's centre; the burst is finished
// (BTL_BATTLE_TEXT_FINISHED) on the first frame with every piece stopped.
bool BattleIntroBanner::stepBurst() {
  bool anyLeft = false;
  for (Piece& piece : pieces_) {
    if (piece.driftX == 0 && piece.driftY == 0) {
      continue;
    }
    anyLeft = true;
    const intro::ScreenPoint corner = intro::burstCorner(piece.x, piece.y, piece.angles);
    turn(piece.angles, piece.texture);
    // The GTE's screen coordinates are whole pixels.
    const float x = std::floor(corner.x - intro::ScreenCentreX);
    const float y = std::floor(corner.y - intro::ScreenCentreY);
    if (x < -BurstBoundX || x > BurstBoundX || y < -BurstBoundY || y > BurstBoundY) {
      piece.driftX = 0;
      piece.driftY = 0;
    }
    piece.x += piece.driftX;
    piece.y += piece.driftY;
  }
  if (!anyLeft) {
    finished_ = true;
  }
  return anyLeft;
}

BannerPiece BattleIntroBanner::shownPiece(const Piece& piece) const {
  if (bursting_) {
    BannerPiece shown = intro::burstBounds(piece.x, piece.y, piece.angles);
    shown.texture = piece.texture;
    return shown;
  }
  const auto x = static_cast<float>(piece.x);
  const auto y = static_cast<float>(piece.y);
  constexpr auto Width = static_cast<float>(PieceWidth);
  BannerPiece shown = intro::placedBounds(x, y, Width);
  shown.texture = piece.texture;
  if (!gathered_ && piece.trail > 0) {
    // The trail runs behind the piece, on the side it comes from.
    const auto trail = static_cast<float>(piece.trail);
    const bool left = piece.speed > 0;
    shown.trail = intro::placedBounds(left ? x - trail : x + Width, y, trail).width;
    shown.trailLeft = left;
  }
  return shown;
}

std::vector<BannerPiece> BattleIntroBanner::pieces() const {
  std::vector<BannerPiece> shown;
  for (const Piece& piece : pieces_) {
    if (bursting_ && piece.driftX == 0 && piece.driftY == 0) {
      continue;
    }
    shown.push_back(shownPiece(piece));
  }
  return shown;
}

} // namespace dwe::screens
