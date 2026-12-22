#pragma once

#include <filesystem>
#include <optional>
#include <string_view>

// The user's own assets that packages/tooling/dev.sh mounts read-only for the tests, one owner for
// every test that reads them. The CI has none: asking for one that is not there marks the running
// case skipped (TestSkip.hpp), and the case returns. Its name starts with "the user's disc" so it
// runs as a slow test of its own, which ctest shows as skipped
// (packages/tooling/cmake/DweModule.cmake).
namespace dwe::test_support {

inline constexpr std::string_view DiscVariable = "DWE_DISC";
inline constexpr std::string_view CardDiscVariable = "DWE_CARD_DISC";
inline constexpr std::string_view ContentVariable = "DWE_CONTENT";
inline constexpr std::string_view DecompVariable = "DWE_DECOMP";

// The user's disc image (DWE_DISC), when there is one.
[[nodiscard]] std::optional<std::filesystem::path> userDisc();

// The user's card game disc image (DWE_CARD_DISC), when there is one.
[[nodiscard]] std::optional<std::filesystem::path> userCardDisc();

// A content folder extracted from the user's disc with dwx (DWE_CONTENT), when there is one.
[[nodiscard]] std::optional<std::filesystem::path> userContent();

// A checkout of the decompilation (DWE_DECOMP), when there is one.
[[nodiscard]] std::optional<std::filesystem::path> userDecomp();

} // namespace dwe::test_support
