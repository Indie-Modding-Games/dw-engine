#include <OptionalPort.hpp>

#include <doctest/doctest.h>

#include <utility>

namespace dwe::modules {
namespace {

class Chime {
public:
  class Null;

  Chime() = default;
  virtual ~Chime() = default;
  Chime(const Chime&) = delete;
  Chime& operator=(const Chime&) = delete;
  Chime(Chime&&) = delete;
  Chime& operator=(Chime&&) = delete;

  virtual int ring() = 0;
};

class Chime::Null final : public Chime {
public:
  int ring() override { return 0; }
};

class Bell final : public Chime {
public:
  int ring() override { return ++rings; }
  int rings = 0;
};

struct Deps {
  OptionalPort<Chime> chime;
};

TEST_CASE("an optional port given by its feature reaches that feature") {
  Bell bell;
  Deps deps{.chime = bell};
  CHECK(deps.chime.present());
  CHECK(deps.chime->ring() == 1);
  CHECK(bell.rings == 1);
}

TEST_CASE("an optional port whose feature is absent is its null object") {
  Deps deps{};
  CHECK_FALSE(deps.chime.present());
  CHECK(deps.chime->ring() == 0);
  CHECK_FALSE(OptionalPort<Chime>::of(nullptr).present());
}

TEST_CASE("a moved optional port keeps its null object") {
  OptionalPort<Chime> absent;
  Chime* null = &absent.get();
  const OptionalPort<Chime> moved = std::move(absent);
  CHECK(&moved.get() == null);
  CHECK(moved->ring() == 0);
}

TEST_CASE("a plain type is its own null object when it starts empty") {
  struct Names {
    int count = 0;
  };
  const OptionalPort<const Names, Names> names;
  CHECK(names->count == 0);
}

} // namespace
} // namespace dwe::modules
