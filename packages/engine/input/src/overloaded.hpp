#pragma once

namespace dwe::input {

template <typename... Handlers>
struct Overloaded : Handlers... {
  using Handlers::operator()...;
};

} // namespace dwe::input
