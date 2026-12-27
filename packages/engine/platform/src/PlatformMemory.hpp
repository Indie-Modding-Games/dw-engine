#pragma once

namespace dwe::platform {

// Has freed blocks of 1 MiB or more go straight back to the system, where the allocator is glibc's:
// it would keep the maps' decoded pictures, a pile for each thread that decoded any. Called before
// there is another thread.
void giveBackLargeBlocks();

} // namespace dwe::platform
