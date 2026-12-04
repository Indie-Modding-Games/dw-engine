#include "field/weather/WeatherParticles.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "field/weather/WeatherDrift.hpp"
#include "field/weather/WeatherNoise.hpp"

namespace dwe::app {

namespace {

using game::weather::WeatherLook;

constexpr float Margin = WeatherMargin;

// Rain, in original pixels and seconds.
constexpr float RainSpeed = 470.0F;
// How far right a drop moves for each pixel it falls.
constexpr float RainSlant = 0.22F;
constexpr float RainShortest = 9.0F;
constexpr float RainLongest = 18.0F;
constexpr float SplashSeconds = 0.22F;
constexpr float SplashRadius = 5.0F;
// How flat a splash ring is on the ground.
constexpr float SplashFlatness = 0.4F;

// How much farther right a drop moves for each pixel it falls in full wind.
constexpr float WindSlant = 0.85F;

// Snow.
constexpr float SnowWind = 7.0F;
// The snow's extra drift in full wind, in pixels a second.
constexpr float SnowGust = 75.0F;
constexpr float SnowSmallest = 0.7F;
constexpr float SnowLargest = 1.9F;

// Petals and leaves: sizes (half the length) in original pixels, falls in pixels a second.
constexpr float PetalSmallest = 2.0F;
constexpr float PetalLargest = 3.0F;
constexpr float LeafSmallest = 3.0F;
constexpr float LeafLargest = 4.4F;
constexpr float FallingWind = 11.0F;
// Under full rain or snow only this part of them falls.
constexpr float FallingInWeather = 0.4F;
constexpr std::array PetalColours{glm::vec3{1.0F, 0.72F, 0.84F}, glm::vec3{1.0F, 0.84F, 0.91F},
                                  glm::vec3{0.95F, 0.58F, 0.76F}};
constexpr std::array LeafColours{glm::vec3{0.90F, 0.48F, 0.12F}, glm::vec3{0.74F, 0.25F, 0.10F},
                                 glm::vec3{0.93F, 0.71F, 0.20F}, glm::vec3{0.56F, 0.33F, 0.14F}};

// Clouds: one tile of the noise covers this many background pixels, and they drift this fast.
constexpr float CloudTile = 420.0F;
constexpr glm::vec2 CloudWind{9.0F, 3.0F};

// Fog: its wisps are a larger tile of the same noise drifting slowly, moving at this part of the
// camera's pan (a haze between the camera and the ground); thicker at the top of the map (farther)
// than at the bottom.
constexpr float FogTile = 300.0F;
constexpr glm::vec2 FogDrift{5.0F, 0.8F};
constexpr float FogParallax = 0.6F;
constexpr float FogFar = 0.62F;
constexpr float FogNear = 0.26F;
constexpr glm::vec3 FogDay{0.80F, 0.83F, 0.86F};
constexpr glm::vec3 FogNight{0.17F, 0.20F, 0.26F};

// Wind: leaves and dust in pixels a second, and the dry areas' dusty haze.
constexpr float WindLeafSpeed = 120.0F;
constexpr float WindDustSpeed = 160.0F;
constexpr glm::vec3 DustHaze{0.80F, 0.66F, 0.46F};
constexpr glm::vec4 DustMote{0.93F, 0.83F, 0.63F, 0.8F};
// Light enough to show over grass: yellowed, brown, pale green and orange.
constexpr std::array WindLeafColours{glm::vec3{0.80F, 0.68F, 0.28F}, glm::vec3{0.58F, 0.38F, 0.16F},
                                     glm::vec3{0.66F, 0.78F, 0.32F},
                                     glm::vec3{0.88F, 0.52F, 0.18F}};
// How much faster the season's petals and leaves drift sideways in full wind.
constexpr float FallingGust = 90.0F;

// The lightning flash's colour and strength over the map.
constexpr glm::vec3 LightningColour{0.86F, 0.90F, 1.0F};
constexpr float LightningBrightest = 0.6F;

// Colours by day and by night.
constexpr glm::vec3 OvercastDay{0.46F, 0.49F, 0.55F};
constexpr glm::vec3 OvercastNight{0.07F, 0.09F, 0.13F};
constexpr glm::vec3 CloudShadow{0.04F, 0.06F, 0.10F};
constexpr glm::vec3 SnowHaze{0.86F, 0.90F, 0.97F};
constexpr glm::vec3 Sunlight{1.0F, 0.80F, 0.52F};
constexpr glm::vec4 RainDay{0.84F, 0.88F, 0.96F, 0.65F};
constexpr glm::vec4 RainNight{0.55F, 0.60F, 0.72F, 0.38F};
constexpr glm::vec4 SnowDay{0.97F, 0.98F, 1.0F, 0.85F};
constexpr glm::vec4 SnowNight{0.72F, 0.76F, 0.86F, 0.75F};

class Builder {
public:
  explicit Builder(const WeatherFrame& frame) : frame_(&frame) {}

  [[nodiscard]] float width() const { return frame_->areaSize.x / frame_->scale; }
  [[nodiscard]] float height() const { return frame_->areaSize.y / frame_->scale; }

  // A point of the area in original pixels, in window pixels.
  [[nodiscard]] glm::vec2 window(glm::vec2 point) const {
    return frame_->areaOrigin + (point * frame_->scale);
  }

  void solid(glm::vec3 color, float alpha, WeatherBlendMode blend) {
    if (alpha <= 0.0F) {
      return;
    }
    WeatherQuad quad{.color = glm::vec4{color, alpha}, .blend = blend};
    quad.corners = {frame_->areaOrigin, frame_->areaOrigin + glm::vec2{frame_->areaSize.x, 0.0F},
                    frame_->areaOrigin + glm::vec2{0.0F, frame_->areaSize.y},
                    frame_->areaOrigin + frame_->areaSize};
    quads.push_back(quad);
  }

  // The sky's veil: a flat tint (colour and alpha) with the cloud shadows (strength) over it.
  void sky(glm::vec3 tint, float tintAlpha, float shadow) {
    if (tintAlpha <= 0.0F && shadow <= 0.0F) {
      return;
    }
    WeatherQuad quad{.color = glm::vec4{tint, std::max(tintAlpha, 0.0F)},
                     .shadow = glm::vec4{CloudShadow, std::max(shadow, 0.0F)},
                     .shape = WeatherShape::Clouds};
    quad.corners = {frame_->areaOrigin, frame_->areaOrigin + glm::vec2{frame_->areaSize.x, 0.0F},
                    frame_->areaOrigin + glm::vec2{0.0F, frame_->areaSize.y},
                    frame_->areaOrigin + frame_->areaSize};
    const glm::vec2 from =
        frame_->scroll + (CloudWind * static_cast<float>(std::fmod(frame_->seconds, 3600.0)));
    const glm::vec2 size{width(), height()};
    quad.uv = {from / CloudTile, (from + glm::vec2{size.x, 0.0F}) / CloudTile,
               (from + glm::vec2{0.0F, size.y}) / CloudTile, (from + size) / CloudTile};
    quads.push_back(quad);
  }

  // The fog's haze: thicker at the top of the area than at the bottom, cut into wisps.
  void fog(glm::vec3 colour, float far, float near) {
    if (far <= 0.0F && near <= 0.0F) {
      return;
    }
    WeatherQuad quad{.color = glm::vec4{colour, 1.0F},
                     .cornerAlpha = {far, far, near, near},
                     .shape = WeatherShape::Fog};
    quad.corners = {frame_->areaOrigin, frame_->areaOrigin + glm::vec2{frame_->areaSize.x, 0.0F},
                    frame_->areaOrigin + glm::vec2{0.0F, frame_->areaSize.y},
                    frame_->areaOrigin + frame_->areaSize};
    const glm::vec2 from = (frame_->scroll * FogParallax) +
                           (FogDrift * static_cast<float>(std::fmod(frame_->seconds, 3600.0)));
    const glm::vec2 size{width(), height()};
    quad.uv = {from / FogTile, (from + glm::vec2{size.x, 0.0F}) / FogTile,
               (from + glm::vec2{0.0F, size.y}) / FogTile, (from + size) / FogTile};
    quads.push_back(quad);
  }

  // A quad around a centre in original pixels, half sizes `half`.
  void blob(glm::vec2 centre, glm::vec2 half, glm::vec4 color, WeatherShape shape) {
    WeatherQuad quad{.color = color, .shape = shape};
    quad.corners = {window(centre - half), window(centre + glm::vec2{half.x, -half.y}),
                    window(centre + glm::vec2{-half.x, half.y}), window(centre + half)};
    quads.push_back(quad);
  }

  // A quad around a centre in original pixels, half sizes `half` along and across, turned by
  // `angle` radians.
  void turned(glm::vec2 centre, glm::vec2 half, float angle, glm::vec4 color, WeatherShape shape) {
    const glm::vec2 along = glm::vec2{std::cos(angle), std::sin(angle)} * half.x;
    const glm::vec2 across = glm::vec2{-std::sin(angle), std::cos(angle)} * half.y;
    WeatherQuad quad{.color = color, .shape = shape};
    quad.corners = {window(centre - along - across), window(centre + along - across),
                    window(centre - along + across), window(centre + along + across)};
    quads.push_back(quad);
  }

  // A streak from its tail to its head, in original pixels, one window pixel wide at least.
  void streak(glm::vec2 tail, glm::vec2 head, glm::vec4 color) {
    const glm::vec2 from = window(tail);
    const glm::vec2 to = window(head);
    const glm::vec2 along = to - from;
    const float length = glm::length(along);
    if (length <= 0.0F) {
      return;
    }
    const float half = std::max(frame_->scale * 0.5F, 0.75F);
    const glm::vec2 across = glm::vec2{-along.y, along.x} / length * half;
    WeatherQuad quad{.color = color, .shape = WeatherShape::Streak};
    quad.corners = {from - across, from + across, to - across, to + across};
    quads.push_back(quad);
  }

  std::vector<WeatherQuad> quads;

private:
  const WeatherFrame* frame_;
};

void addRain(Builder& out, const WeatherLook& look, const WeatherFrame& frame) {
  const float width = out.width();
  const float height = out.height();
  const WeatherCount count = countOf(HeavyRainDrops, width, look.rain);
  const glm::vec4 color = glm::mix(RainNight, RainDay, frame.daylight);
  const float length = RainShortest + ((RainLongest - RainShortest) * std::min(look.rain, 1.0F));
  // The wind slants the rain.
  const float slant = RainSlant + (WindSlant * std::clamp(look.wind, 0.0F, 1.0F));
  const glm::vec2 fall = glm::normalize(glm::vec2{slant, 1.0F});
  const auto seconds = static_cast<float>(std::fmod(frame.seconds, 86400.0));
  for (std::size_t i = 0; i < count.whole; ++i) {
    const float shown = shownOf(count, i);
    // Drops fall from different heights: rain is all around, not only from the top of the screen.
    const float distance = height * (0.45F + (0.7F * weatherNoise(i, 0, 1)));
    const float fallSeconds = distance / RainSpeed;
    const float cycleSeconds = fallSeconds + SplashSeconds;
    const float time = seconds + (weatherNoise(i, 0, 2) * cycleSeconds);
    const auto cycle = static_cast<std::uint64_t>(std::floor(time / cycleSeconds));
    const float local = time - (static_cast<float>(cycle) * cycleSeconds);
    // Where it lands on the ground, which moves with the camera.
    const glm::vec2 land{
        wrap((weatherNoise(i, cycle, 3) * (width + (2.0F * Margin))) - frame.scroll.x,
             width + (2.0F * Margin)) -
            Margin,
        wrap((weatherNoise(i, cycle, 4) * (height + (2.0F * Margin))) - frame.scroll.y,
             height + (2.0F * Margin)) -
            Margin};
    if (local < fallSeconds) {
      const float left = (fallSeconds - local) * RainSpeed;
      const glm::vec2 head = land - (glm::vec2{slant, 1.0F} * left);
      out.streak(head - (fall * length), head, {glm::vec3{color}, color.a * shown});
    } else {
      const float age = (local - fallSeconds) / SplashSeconds;
      const float radius = SplashRadius * (0.35F + (0.65F * age));
      out.blob(land, {radius, radius * SplashFlatness},
               {glm::vec3{color}, color.a * 0.8F * (1.0F - age) * shown}, WeatherShape::Ring);
    }
  }
}

void addSnow(Builder& out, const WeatherLook& look, const WeatherFrame& frame) {
  const float width = out.width() + (2.0F * Margin);
  const float height = out.height() + (2.0F * Margin);
  const WeatherCount count = countOf(HeavySnowFlakes, out.width(), look.snow);
  const glm::vec4 color = glm::mix(SnowNight, SnowDay, frame.daylight);
  const auto seconds = static_cast<float>(std::fmod(frame.seconds, 86400.0));
  // The wind drives the flakes sideways.
  const float drift = SnowWind + (SnowGust * std::clamp(look.wind, 0.0F, 1.0F));
  constexpr float Tau = 2.0F * std::numbers::pi_v<float>;
  for (std::size_t i = 0; i < count.whole; ++i) {
    const float shown = shownOf(count, i);
    const float size = SnowSmallest + ((SnowLargest - SnowSmallest) * weatherNoise(i, 0, 1));
    // Big flakes are near: they fall and drift faster and move more with the camera.
    const float depth = 0.55F + (0.6F * (size - SnowSmallest) / (SnowLargest - SnowSmallest));
    const float speed = (13.0F + (17.0F * weatherNoise(i, 0, 2))) * depth;
    const float sway = 3.0F + (9.0F * weatherNoise(i, 0, 3));
    const float swayRate = 0.2F + (0.45F * weatherNoise(i, 0, 4));
    const float phase = weatherNoise(i, 0, 5) * Tau;
    const glm::vec2 at = driftAt(i,
                                 {.across = drift,
                                  .down = speed,
                                  .sway = sway,
                                  .swayRate = swayRate,
                                  .phase = phase,
                                  .depth = depth},
                                 {width, height}, frame, seconds);
    out.blob(at, glm::vec2{size * 1.6F}, {glm::vec3{color}, color.a * shown}, WeatherShape::Dot);
  }
}

// The wind's leaves or dust motes blowing sideways across the map, and a few faint streaks of
// moving air.
void addWind(Builder& out, const WeatherLook& look, const WeatherFrame& frame) {
  const float width = out.width() + (2.0F * Margin);
  const float height = out.height() + (2.0F * Margin);
  const auto seconds = static_cast<float>(std::fmod(frame.seconds, 86400.0));
  const float light = 0.45F + (0.55F * frame.daylight);
  const float strength = std::clamp(look.wind, 0.0F, 1.0F);
  constexpr float Tau = 2.0F * std::numbers::pi_v<float>;
  // Numbers of their own, so the wind never moves the snow's or the season's.
  const std::uint64_t kind = frame.dust ? 0xD0570000ULL : 0x313D0000ULL;
  const WeatherCount count = countOf(frame.dust ? WindDust : WindLeaves, out.width(), strength);
  for (std::size_t n = 0; n < count.whole; ++n) {
    const std::uint64_t i = kind + n;
    const float shown = shownOf(count, n);
    const float depth = 0.6F + (0.6F * weatherNoise(i, 0, 1));
    const float speed = (frame.dust ? WindDustSpeed : WindLeafSpeed) *
                        (0.7F + (0.6F * weatherNoise(i, 0, 2))) * depth *
                        (0.5F + (0.5F * strength));
    const float bob = (frame.dust ? 3.0F : 9.0F) *
                      std::sin((Tau * (0.3F + (0.5F * weatherNoise(i, 0, 3))) * seconds) +
                               (Tau * weatherNoise(i, 0, 4)));
    const float sink = frame.dust ? 0.0F : 10.0F * depth;
    const glm::vec2 at{
        wrap((weatherNoise(i, 0, 5) * width) + (speed * seconds) - (frame.scroll.x * depth),
             width) -
            Margin,
        wrap((weatherNoise(i, 0, 6) * height) + (sink * seconds) + bob - (frame.scroll.y * depth),
             height) -
            Margin};
    if (frame.dust) {
      const float size = 1.0F + (1.2F * weatherNoise(i, 0, 7));
      out.blob(at, {size * 2.6F, size * 1.2F}, {glm::vec3{DustMote} * light, DustMote.a * shown},
               WeatherShape::Dot);
      continue;
    }
    const float size = 3.4F + (1.6F * weatherNoise(i, 0, 7));
    const float angle =
        (Tau * weatherNoise(i, 0, 8)) + ((4.0F + (4.0F * weatherNoise(i, 0, 9))) * seconds);
    const float flip =
        0.3F + (0.7F * std::abs(std::cos((3.0F * seconds) + (Tau * weatherNoise(i, 0, 10)))));
    const glm::vec3 colour =
        WindLeafColours.at(static_cast<std::size_t>(weatherNoise(i, 0, 11) * 4.0F) %
                           WindLeafColours.size()) *
        light;
    out.turned(at, {size, size * 0.55F * flip}, angle, {colour, 0.95F * shown}, WeatherShape::Leaf);
  }
  // Streaks of air: long, faint and fast.
  const WeatherCount streaks = countOf(WindStreaks, out.width(), strength);
  const glm::vec4 streak{1.0F, 1.0F, 1.0F, 0.3F * light};
  for (std::size_t n = 0; n < streaks.whole; ++n) {
    const std::uint64_t i = 0x5743A000ULL + n;
    const float shown = n + 1 == streaks.whole ? streaks.last : 1.0F;
    const float length = 30.0F + (40.0F * weatherNoise(i, 0, 1));
    const float speed = 260.0F + (120.0F * weatherNoise(i, 0, 2));
    const glm::vec2 head{
        wrap((weatherNoise(i, 0, 3) * (width + length)) + (speed * seconds), width + length) -
            Margin,
        (weatherNoise(i, 0, 4) * height) - Margin};
    out.streak(head - glm::vec2{length, 0.0F}, head, {glm::vec3{streak}, streak.a * shown});
  }
}

// Petals or leaves: `amount` of the most, falling slowly with the wind, swaying and tumbling.
template <std::size_t Colours>
void addFalling(Builder& out, float amount, float perScreen, bool leaves,
                const std::array<glm::vec3, Colours>& colours, float wind,
                const WeatherFrame& frame) {
  const float width = out.width() + (2.0F * Margin);
  const float height = out.height() + (2.0F * Margin);
  const WeatherCount count = countOf(perScreen, out.width(), amount);
  const auto seconds = static_cast<float>(std::fmod(frame.seconds, 86400.0));
  const float light = 0.45F + (0.55F * frame.daylight);
  const float smallest = leaves ? LeafSmallest : PetalSmallest;
  const float largest = leaves ? LeafLargest : PetalLargest;
  // Petals and leaves of their own numbers, so turning one season into the other never moves the
  // snow's flakes.
  const std::uint64_t kind = leaves ? 0x1EAF0000ULL : 0x9E7A1000ULL;
  constexpr float Tau = 2.0F * std::numbers::pi_v<float>;
  for (std::size_t n = 0; n < count.whole; ++n) {
    const std::uint64_t i = kind + n;
    const float shown = shownOf(count, n);
    const float size = smallest + ((largest - smallest) * weatherNoise(i, 0, 1));
    const float depth = 0.6F + (0.5F * (size - smallest) / (largest - smallest));
    const float speed =
        (leaves ? 15.0F + (12.0F * weatherNoise(i, 0, 2)) : 9.0F + (8.0F * weatherNoise(i, 0, 2))) *
        depth;
    const float sway = (leaves ? 8.0F : 12.0F) + (10.0F * weatherNoise(i, 0, 3));
    const float swayRate = 0.18F + (0.3F * weatherNoise(i, 0, 4));
    const float phase = weatherNoise(i, 0, 5) * Tau;
    const glm::vec2 at = driftAt(i,
                                 {.across = FallingWind + (FallingGust * wind),
                                  .down = speed,
                                  .sway = sway,
                                  .swayRate = swayRate,
                                  .phase = phase,
                                  .depth = depth},
                                 {width, height}, frame, seconds);
    // It turns as it sways and flips over (its width shrinks as it shows its edge).
    const float spin = (weatherNoise(i, 0, 8) - 0.5F) * 3.0F;
    const float angle =
        phase + (spin * seconds) + (0.6F * std::sin((Tau * swayRate * seconds) + phase + 1.0F));
    const float flip =
        0.3F + (0.7F * std::abs(std::cos((Tau * (0.3F + (0.5F * weatherNoise(i, 0, 9))) * seconds) +
                                         phase)));
    const glm::vec3 colour =
        colours.at(static_cast<std::size_t>(weatherNoise(i, 0, 10) * static_cast<float>(Colours)) %
                   Colours) *
        light;
    out.turned(at, {size, size * (leaves ? 0.55F : 0.7F) * flip}, angle,
               {colour, (leaves ? 0.95F : 0.9F) * shown},
               leaves ? WeatherShape::Leaf : WeatherShape::Petal);
  }
}

} // namespace

std::vector<WeatherQuad> seasonQuads(const game::weather::SeasonLook& season,
                                     const WeatherLook& weather, const WeatherFrame& frame) {
  Builder out{frame};
  if ((season.petals <= 0.0F && season.leaves <= 0.0F) || frame.scale <= 0.0F ||
      frame.areaSize.x <= 0.0F || frame.areaSize.y <= 0.0F) {
    return {};
  }
  WeatherFrame lit = frame;
  lit.daylight = std::clamp(frame.daylight, 0.0F, 1.0F);
  // The wind blows them sideways too.
  const float wind = std::clamp(weather.wind, 0.0F, 1.0F);
  const float falling = 1.0F - ((1.0F - FallingInWeather) *
                                std::clamp(std::max(weather.rain, weather.snow), 0.0F, 1.0F));
  if (season.petals > 0.0F) {
    addFalling(out, season.petals * falling, SeasonPetals, false, PetalColours, wind, lit);
  }
  if (season.leaves > 0.0F) {
    addFalling(out, season.leaves * falling, SeasonLeaves, true, LeafColours, wind, lit);
  }
  return std::move(out.quads);
}

game::weather::WeatherLook weatherOverMap(game::weather::WeatherLook look, bool mapMist) {
  if (mapMist) {
    look.fog = 0.0F;
  }
  return look;
}

std::vector<WeatherQuad> weatherQuads(const WeatherLook& look, const WeatherFrame& frame) {
  Builder out{frame};
  if (look.clear() || frame.scale <= 0.0F || frame.areaSize.x <= 0.0F || frame.areaSize.y <= 0.0F) {
    return {};
  }
  const float daylight = std::clamp(frame.daylight, 0.0F, 1.0F);
  // Overcast: less light (a dark veil, deeper in the rain) and a grey one that dulls the colours,
  // as one blend: dst (1 - dark) (1 - grey) + colour grey. Snow adds a pale haze over it.
  const float dark = ((look.cloudCover * 0.16F) + (look.rain * 0.12F)) * (0.5F + (0.5F * daylight));
  const float grey = look.cloudCover * 0.16F;
  const float veil = 1.0F - ((1.0F - dark) * (1.0F - grey));
  const float haze = look.snow * 0.08F * (0.4F + (0.6F * daylight));
  const float tint = 1.0F - ((1.0F - veil) * (1.0F - haze));
  const glm::vec3 tinted =
      (glm::mix(OvercastNight, OvercastDay, daylight) * grey * (1.0F - haze)) + (SnowHaze * haze);
  // The clouds' shadows pass over the ground while the sun is up.
  const float shadow =
      look.cloudCover * 0.3F * (0.25F + (0.75F * daylight)) * (1.0F - (0.5F * look.rain));
  out.sky(tint > 0.0F ? tinted / tint : glm::vec3{0.0F}, tint, shadow);
  // A clear day is warmer and a little brighter.
  out.solid(Sunlight, look.sunshine * 0.09F * daylight, WeatherBlendMode::Additive);
  // The fog's haze, paler by day and dark blue by night.
  if (look.fog > 0.0F) {
    const float fog = std::clamp(look.fog, 0.0F, 1.0F);
    out.fog(glm::mix(FogNight, FogDay, daylight), FogFar * fog, FogNear * fog);
  }
  // Dry wind raises a dusty haze.
  if (frame.dust) {
    out.solid(DustHaze * (0.5F + (0.5F * daylight)), look.wind * 0.2F * (0.5F + (0.5F * daylight)),
              WeatherBlendMode::Alpha);
  }
  WeatherFrame lit = frame;
  lit.daylight = daylight;
  if (look.rain > 0.0F) {
    addRain(out, look, lit);
  }
  if (look.snow > 0.0F) {
    addSnow(out, look, lit);
  }
  if (look.wind > 0.0F) {
    addWind(out, look, lit);
  }
  // The lightning brightens the whole map, background and characters, for a moment.
  if (look.storm > 0.0F) {
    out.solid(LightningColour,
              LightningBrightest * lightningFlash(frame.seconds) * std::min(look.storm, 1.0F),
              WeatherBlendMode::Additive);
  }
  return std::move(out.quads);
}

} // namespace dwe::app
