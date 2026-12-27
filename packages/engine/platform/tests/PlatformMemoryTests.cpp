#include <PlatformMemory.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <vector>

#ifdef __GLIBC__
#include <malloc.h>

TEST_CASE("freed blocks of a megabyte or more go back to the system, however many came before") {
  constexpr std::size_t Mebibyte = std::size_t{1} << 20;
  dwe::platform::giveBackLargeBlocks();
  // Left alone, glibc keeps blocks of a size once one that large was freed. The sizes are above
  // whatever the tests before this one left free.
  {
    const std::vector<std::byte> freed(28 * Mebibyte);
  }
  const std::size_t before = mallinfo2().hblkhd;
  {
    const std::vector<std::byte> picture(24 * Mebibyte);
    CHECK(mallinfo2().hblkhd >= before + picture.size());
  }
  CHECK(mallinfo2().hblkhd == before);
}
#endif

TEST_CASE("the system tells how much memory it has") {
  CHECK(dwe::platform::systemMebibytes() > 0);
}
