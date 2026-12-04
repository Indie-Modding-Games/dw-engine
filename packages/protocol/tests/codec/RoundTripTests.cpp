#include <CoopMessagesSamples.hpp>
#include <CoopProtocol.hpp>
#include <VersusMessagesSamples.hpp>
#include <VersusProtocol.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <span>
#include <variant>
#include <vector>

namespace {

template <class Message>
std::uint8_t kindOf(const Message& message) {
  return std::visit(
      []<class T>(const T&) {
        if constexpr (requires { dwe::game::coop::MessageTraits<T>::kind; }) {
          return dwe::game::coop::MessageTraits<T>::kind;
        } else {
          return dwe::game::versus::MessageTraits<T>::kind;
        }
      },
      message);
}

template <class Message>
void checkRoundTrips(const std::vector<Message>& samples, auto encode, auto decode) {
  CHECK(samples.size() == std::variant_size_v<Message>);
  for (std::size_t at = 0; at < samples.size(); ++at) {
    const Message& message = samples[at];
    CAPTURE(at);
    CHECK(message.index() == at);
    const auto bytes = encode(message);
    REQUIRE_FALSE(bytes.empty());
    CHECK(bytes.front() == kindOf(message));
    const auto decoded = decode(std::span<const std::uint8_t>{bytes});
    REQUIRE(decoded);
    REQUIRE(decoded->has_value());
    CHECK(**decoded == message);
  }
}

template <class Message>
void checkDamageIsCaught(const std::vector<Message>& samples, auto encode, auto decode) {
  for (const Message& message : samples) {
    CAPTURE(message.index());
    auto bytes = encode(message);
    for (std::size_t size = 1; size < bytes.size(); ++size) {
      const auto cut = decode(std::span<const std::uint8_t>{bytes}.first(size));
      CHECK((!cut || !cut->has_value() || **cut != message));
    }
    bytes.push_back(0);
    const auto longer = decode(std::span<const std::uint8_t>{bytes});
    CHECK((!longer || !longer->has_value() || **longer != message));
  }
}

} // namespace

TEST_CASE("every co-op message decodes back to itself, under its own kind") {
  namespace coop = dwe::game::coop;
  checkRoundTrips(
      coop::samples::sampleMessages(), [](const auto& m) { return coop::encode(m); },
      [](auto bytes) { return coop::decode(bytes); });
}

TEST_CASE("every versus message decodes back to itself, under its own kind") {
  namespace versus = dwe::game::versus;
  checkRoundTrips(
      versus::samples::sampleMessages(), [](const auto& m) { return versus::encode(m); },
      [](auto bytes) { return versus::decode(bytes); });
}

TEST_CASE("a cut or lengthened message never decodes as the whole one") {
  namespace coop = dwe::game::coop;
  namespace versus = dwe::game::versus;
  checkDamageIsCaught(
      coop::samples::sampleMessages(), [](const auto& m) { return coop::encode(m); },
      [](auto bytes) { return coop::decode(bytes); });
  checkDamageIsCaught(
      versus::samples::sampleMessages(), [](const auto& m) { return versus::encode(m); },
      [](auto bytes) { return versus::decode(bytes); });
}

TEST_CASE("each protocol leaves the other's kinds alone") {
  namespace coop = dwe::game::coop;
  namespace versus = dwe::game::versus;
  for (const auto& message : versus::samples::sampleMessages()) {
    const auto decoded = coop::decode(versus::encode(message));
    REQUIRE(decoded);
    CHECK_FALSE(decoded->has_value());
  }
  for (const auto& message : coop::samples::sampleMessages()) {
    const auto decoded = versus::decode(coop::encode(message));
    REQUIRE(decoded);
    CHECK_FALSE(decoded->has_value());
  }
}
