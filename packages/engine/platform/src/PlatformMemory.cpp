#include <PlatformMemory.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>

#ifdef __GLIBC__
#include <malloc.h>
#endif

namespace dwe::platform {

int systemMebibytes() {
  return std::max(SDL_GetSystemRAM(), 0);
}

void giveBackLargeBlocks() {
#ifdef __GLIBC__
  constexpr int LargeBlock = 1 << 20;
  mallopt(M_MMAP_THRESHOLD, LargeBlock);
#endif
}

} // namespace dwe::platform
