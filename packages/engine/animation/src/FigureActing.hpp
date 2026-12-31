#pragma once

#include <ActingNotes.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>

#include <cstdint>
#include <memory>
#include <span>

namespace dwe::animation {

enum class Eyelids : std::uint8_t { Open, Half, Closed };

// A model that acts: it breathes and blinks by itself, plays the notes it is given one over
// another with soft weights, and moves with weight. Head and back follow what they are asked for,
// loose parts trail behind and the feet stay where they stand.
class FigureActing {
public:
  // The model must outlive it.
  FigureActing(const assets::ModelData& model, const ActingBody& body, std::uint32_t seed);
  FigureActing(const FigureActing&) = delete;
  FigureActing& operator=(const FigureActing&) = delete;
  FigureActing(FigureActing&&) noexcept;
  FigureActing& operator=(FigureActing&&) noexcept;
  ~FigureActing();

  // Seconds acted so far.
  [[nodiscard]] double now() const;
  // Adds a note, `note.at` on the figure's clock. One that should have begun already comes in
  // softly where it would be by now; a clip the model lacks is left out.
  void add(const ActingNote& note);
  // The gestures of rest end by then, softly; those that have not begun are forgotten.
  void settle(double at);
  // The same for every note.
  void calm(double at);
  // How long a note lasts: a clip's own length when it says none, one round of one that repeats.
  [[nodiscard]] double lengthOf(const ActingNote& note);

  void update(double seconds);
  // Moves the whole body, feet too, by this much of model space (it follows softly).
  void keepWithin(const glm::vec3& push);

  [[nodiscard]] std::span<const glm::mat4> joints() const;
  [[nodiscard]] Eyelids eyelids() const;
  // The low and high corners of the skin at rest.
  struct Shape {
    glm::vec3 low{0.0F};
    glm::vec3 high{0.0F};

    [[nodiscard]] float height() const { return high.y - low.y; }
  };
  [[nodiscard]] Shape rest() const;
  [[nodiscard]] glm::vec3 headAtRest() const;
  // Every skin point as it acts now, before keepWithin() moves it.
  void skinPoints(std::vector<glm::vec3>& out) const;

private:
  struct Parts;
  std::unique_ptr<Parts> parts_;
};

} // namespace dwe::animation
