#pragma once

namespace dwe::platform {

// The memory of the computer or the phone, in MiB; 0 when the system does not tell.
[[nodiscard]] int systemMebibytes();

// The memory this process holds now, in MiB; 0 when the system does not tell.
[[nodiscard]] int processMebibytes();

// Has freed blocks of 1 MiB or more go straight back to the system, where the allocator is glibc's:
// it would keep the maps' decoded pictures, a pile for each thread that decoded any. Called before
// there is another thread.
void giveBackLargeBlocks();

} // namespace dwe::platform
