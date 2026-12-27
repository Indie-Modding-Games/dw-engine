#include <PlatformMemory.hpp>

#include <cstdlib>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace dwe::platform {

void giveBackLargeBlocks() {
#ifdef __GLIBC__
  constexpr int LargeBlock = 1 << 20;
  mallopt(M_MMAP_THRESHOLD, LargeBlock);
#endif
}

} // namespace dwe::platform
