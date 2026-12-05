#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The banner's pieces of the original (battle_effect.c: BTL_BATTLE_START_TEXT_POSITIONS): 8 x 12
// cells of a plane that spell "BATTLE".
inline constexpr std::size_t BannerPieceCount = 155;
// The pieces the battle document has room for: a banner in another language may have more.
inline constexpr std::size_t BannerPieceSlots = 200;

// Where a piece of the banner ends on its plane: the top-left corner of its 8 x 12 cell.
struct BannerPlace {
  std::int32_t x = 0;
  std::int32_t y = 0;

  friend bool operator==(const BannerPlace&, const BannerPlace&) = default;
};

// The banner's word as the language draws it (battle.banner_shape): rows of cells, '#' a piece and
// any other character a gap, centred on the plane as the original's word is. The pieces go letter
// by letter (a letter ends at a column with no piece), each letter row by row, as the original
// lists them, so the first third of them flies in from farthest. Nothing when the drawing has no
// piece or more than BannerPieceSlots.
[[nodiscard]] std::vector<BannerPlace> bannerPlacesOf(std::string_view shape);

// A piece of the banner as it shows: a rectangle on the original's 320 x 240 screen, which of the
// three textures it wears, and the trail behind it while it flies, on its left or its right.
struct BannerPiece {
  float x = 0.0F;
  float y = 0.0F;
  float width = 0.0F;
  float height = 0.0F;
  std::uint8_t texture = 0;
  float trail = 0.0F;
  bool trailLeft = false;

  friend bool operator==(const BannerPiece&, const BannerPiece&) = default;
};

// The "BATTLE" banner of a battle's opening (battle_hud.c: BTL_renderBattleStartText and
// BTL_renderBattleStartTextBurst): its pieces fly in from both sides, flash once they are all in
// place, then burst away. The randomness is the original's (randomLimit), from a seed.
class BattleIntroBanner {
public:
  // `places` is the banner of the player's language (bannerPlacesOf); without them, the original's
  // "BATTLE".
  BattleIntroBanner(std::uint32_t seed, std::vector<BannerPlace> places);

  // battle_hud.c: BTL_initializeBattleStartText: the pieces take their places far off.
  void start();
  // One frame of the pieces flying in, then of their flash.
  void gather();
  // battle_hud.c: BTL_initializeBattleStartTextBurst.
  void startBurst();
  // One frame of the burst; false once every piece is gone.
  bool stepBurst();
  // BTL_BATTLE_TEXT_FINISHED: every piece in place (while it shows) or gone (in the burst).
  [[nodiscard]] bool finished() const { return finished_; }
  // The palette the pieces flash in once they are all in place (0 to 2).
  [[nodiscard]] std::int32_t flash() const { return flash_; }
  [[nodiscard]] std::vector<BannerPiece> pieces() const;

private:
  // A piece on the banner's plane (BTL_BATTLE_START_TEXT_PIECES): where it is, where it flies to,
  // its speed, its trail, its texture, and for the burst its turn and its drift; `order` is the
  // shuffled byte 0x11 nothing reads.
  struct Piece {
    std::int32_t order = 0;
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t targetX = 0;
    std::int32_t speed = 0;
    std::int32_t trail = 0;
    std::uint8_t texture = 0;
    std::array<std::int32_t, 3> angles{};
    std::int32_t driftX = 0;
    std::int32_t driftY = 0;
  };

  [[nodiscard]] std::int32_t randomLimit(std::int32_t limit);
  void shufflePieces();
  [[nodiscard]] BannerPiece shownPiece(const Piece& piece) const;

  std::minstd_rand random_;
  std::vector<BannerPlace> places_;
  std::vector<Piece> pieces_;
  std::int32_t flash_ = 0;
  std::int32_t flashFrames_ = 0;
  bool gathered_ = false;
  bool finished_ = false;
  bool bursting_ = false;
};

} // namespace dwe::screens
