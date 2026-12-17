#pragma once

#include <format>
#include <string>
#include <string_view>

namespace dwe::core {

// Fills a message template: the error and log messages of a module are named std::format templates
// in its messages.hpp, never literals in its logic (apps/docs/conventions/code.md). Being
// constants, the templates are checked by the tests rather than by the compiler.
// The formatting itself is compiled once, in CoreMessage.cpp: std::vformat is a template in libc++
// that each source calling it instantiates again, a second of compile time.
std::string formatMessageWith(std::string_view message, std::format_args args);

template <typename... Args>
std::string formatMessage(std::string_view message, const Args&... args) {
  return formatMessageWith(message, std::make_format_args(args...));
}

} // namespace dwe::core
