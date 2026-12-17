#pragma once

#include <ApiRegistry.hpp>
#include <CoreError.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace dwe::session {

// The integer operands of a call, or the first that is not one.
template <std::size_t Count>
core::Result<std::array<std::int64_t, Count>> integers(const script::ApiCall& call) {
  std::array<std::int64_t, Count> values{};
  for (std::size_t index = 0; index < Count; ++index) {
    const auto value = call.integer(index);
    if (!value) {
      return std::unexpected{value.error()};
    }
    values.at(index) = *value;
  }
  return values;
}

// An order's answer to the script: nothing, or the order's failure.
inline core::Result<script::ApiValue> nothingFrom(const core::Result<void>& done) {
  if (!done) {
    return std::unexpected{done.error()};
  }
  return script::ApiValue{};
}

// A published function of `Count` integer operands: `order` runs on them and the script gets
// nothing back, or the order's failure.
template <std::size_t Count, class Order>
script::ApiFunction luaIntegerOrder(Order order) {
  return [order = std::move(order)](const script::ApiCall& call) -> core::Result<script::ApiValue> {
    const auto operands = integers<Count>(call);
    if (!operands) {
      return std::unexpected{operands.error()};
    }
    return nothingFrom(order(*operands));
  };
}

// The first failure of a batch of publications, or success.
inline core::Result<void> firstFailure(const std::vector<core::Result<void>>& published) {
  for (const core::Result<void>& result : published) {
    if (!result) {
      return result;
    }
  }
  return {};
}

} // namespace dwe::session
