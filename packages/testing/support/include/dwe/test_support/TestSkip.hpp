#pragma once

#include <string_view>

// Test cases that cannot run here, such as those on the user's disc without DWE_DISC: they say so
// and return, and count as skipped instead of passing without checking anything
// (apps/docs/architecture/modules.md).
namespace dwe::test_support {

// The exit code of a run whose every case skipped, which ctest shows as skipped (SKIP_RETURN_CODE).
inline constexpr int SkippedRunExitCode = 77;

// Marks the running case as skipped and prints why. A marked case that then checks nothing counts
// as skipped.
void skipCase(std::string_view reason);

// Whether the last run ran at least one case and skipped every one.
[[nodiscard]] bool skippedEveryCase();

} // namespace dwe::test_support
