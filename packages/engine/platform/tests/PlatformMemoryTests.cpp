#include <PlatformMemory.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdlib>
#include <vector>

// The address sanitizer has an allocator of its own, and mallinfo2 tells nothing of it.
#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define DWE_OWN_ALLOCATOR
#endif
#endif

#if defined(__GLIBC__) && !defined(DWE_OWN_ALLOCATOR)
#include <malloc.h>

namespace {
// An optimised build drops a vector nobody looks at, and then nothing is allocated.
const std::byte* volatile seenBlock = nullptr;
} // namespace

TEST_CASE("freed blocks of a megabyte or more go back to the system, however many came before") {
  constexpr std::size_t Mebibyte = std::size_t{1} << 20;
  dwe::platform::giveBackLargeBlocks();
  // Left alone, glibc keeps blocks of a size once one that large was freed. The sizes are above
  // whatever the tests before this one left free.
  {
    const std::vector<std::byte> freed(28 * Mebibyte);
    seenBlock = freed.data();
  }
  const std::size_t before = mallinfo2().hblkhd;
  {
    const std::vector<std::byte> picture(24 * Mebibyte);
    seenBlock = picture.data();
    CHECK(mallinfo2().hblkhd >= before + picture.size());
  }
  CHECK(mallinfo2().hblkhd == before);
}
#endif

TEST_CASE("the system tells how much memory it has") {
  CHECK(dwe::platform::systemMebibytes() > 0);
}

#ifndef __APPLE__
TEST_CASE("the process tells how much memory it holds") {
  CHECK(dwe::platform::processMebibytes() > 0);
  CHECK(dwe::platform::processMebibytes() < dwe::platform::systemMebibytes());
}
#endif
