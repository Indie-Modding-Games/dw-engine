#include <PlatformMemory.hpp>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>

#ifdef __GLIBC__
#include <malloc.h>
#endif

#ifdef _WIN32
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
// After windows.h, whose types it uses.
#include <psapi.h>
#else
#include <unistd.h>
#endif

namespace dwe::platform {

int systemMebibytes() {
  return std::max(SDL_GetSystemRAM(), 0);
}

int processMebibytes() {
  constexpr long Mebibyte = 1L << 20;
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS counters{};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters)) == 0) {
    return 0;
  }
  return static_cast<int>(counters.WorkingSetSize / Mebibyte);
#else
  const long pageBytes = sysconf(_SC_PAGESIZE);
  long whole = 0;
  long resident = 0;
  std::ifstream{"/proc/self/statm"} >> whole >> resident;
  return static_cast<int>(resident * pageBytes / Mebibyte);
#endif
}

void giveBackLargeBlocks() {
#ifdef __GLIBC__
  constexpr int LargeBlock = 1 << 20;
  mallopt(M_MMAP_THRESHOLD, LargeBlock);
#endif
}

} // namespace dwe::platform
