#include <CoreMessage.hpp>

namespace dwe::core {

std::string formatMessageWith(std::string_view message, std::format_args args) {
  return std::vformat(message, args);
}

} // namespace dwe::core
