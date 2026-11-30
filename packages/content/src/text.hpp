#pragma once

#include <string>
#include <string_view>

namespace dwe::content {

[[nodiscard]] std::string trimmed(std::string_view text);

// ASCII letters in lower case; the rest as it is.
[[nodiscard]] std::string lowerCase(std::string_view text);

} // namespace dwe::content
