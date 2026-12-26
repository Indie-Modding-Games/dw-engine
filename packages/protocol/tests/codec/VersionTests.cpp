#include <CoopMessagesSamples.hpp>
#include <CoopProtocol.hpp>
#include <NetWire.hpp>
#include <VersusMessagesSamples.hpp>
#include <VersusProtocol.hpp>

#include <doctest/doctest.h>

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace coop = dwe::game::coop;
namespace versus = dwe::game::versus;
namespace net = dwe::net;

namespace {

struct Golden {
  std::string name;
  net::Bytes bytes;
};

net::Bytes fromHex(std::string_view hex) {
  net::Bytes bytes;
  for (std::size_t at = 0; at + 1 < hex.size(); at += 2) {
    std::uint8_t byte = 0;
    std::from_chars(hex.data() + at, hex.data() + at + 2, byte, 16);
    bytes.push_back(byte);
  }
  return bytes;
}

// A release's bytes of each sample message: a line per message, its name and its bytes in hex.
std::vector<Golden> goldens(std::string_view file) {
  std::ifstream in{std::filesystem::path{DWE_PROTOCOL_GOLDENS} / file};
  REQUIRE(in);
  std::vector<Golden> lines;
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line.starts_with('#')) {
      continue;
    }
    const auto space = line.find(' ');
    REQUIRE(space != std::string::npos);
    lines.push_back({.name = line.substr(0, space),
                     .bytes = fromHex(std::string_view{line}.substr(space + 1))});
  }
  return lines;
}

template <template <class> class Traits, class Message>
std::string_view nameOf(const Message& message) {
  return std::visit([]<class T>(const T&) { return Traits<T>::name; }, message);
}

// Writes the release file when the protocol's bytes changed on purpose (DWE_WRITE_GOLDENS=1), so
// the new release's file can be made from the samples once and kept.
template <template <class> class Traits, class Message>
void writeRelease(std::string_view file, const std::vector<Message>& samples, auto encode,
                  auto asReleased) {
  std::ofstream out{std::filesystem::path{DWE_PROTOCOL_GOLDENS} / file, std::ios::binary};
  REQUIRE(out);
  out << "# The messages' samples as this release's codec wrote them, one line each: the message's\n"
         "# name and its bytes in hex. Keep this file when the version changes, so the tests show\n"
         "# what a peer of this release reads.\n";
  for (const Message& sample : samples) {
    out << nameOf<Traits>(asReleased(sample)) << ' ';
    for (const std::uint8_t byte : encode(asReleased(sample))) {
      char hex[3] = {};
      std::snprintf(hex, sizeof(hex), "%02x", byte);
      out << hex;
    }
    out << '\n';
  }
}

// Writes the release file when the protocol's bytes changed on purpose (DWE_WRITE_GOLDENS=1), so
// the new release's file can be made from the samples once and kept; `mayWrite` is false when the
// protocol's bytes did not change, whose golden keeps its own header.
template <template <class> class Traits, class Message>
void checkRelease(std::string_view file, const std::vector<Message>& samples, auto encode,
                  auto decode, auto asReleased, bool mayWrite) {
  if (mayWrite && std::getenv("DWE_WRITE_GOLDENS") != nullptr) {
    writeRelease<Traits>(file, samples, encode, asReleased);
  }
  const std::vector<Golden> release = goldens(file);
  REQUIRE(release.size() == samples.size());
  for (std::size_t at = 0; at < samples.size(); ++at) {
    CAPTURE(release[at].name);
    const Message sample = asReleased(samples[at]);
    CHECK(release[at].name == nameOf<Traits>(sample));
    CHECK(encode(sample) == release[at].bytes);
    const auto decoded = decode(std::span<const std::uint8_t>{release[at].bytes});
    REQUIRE(decoded);
    REQUIRE(decoded->has_value());
    CHECK(**decoded == sample);
  }
}

void putIdentity(net::WireWriter& out) {
  out.put(coop::ProtocolVersion).put(std::string_view{"1.0"}).put(std::string_view{"hash"});
}

template <class T>
T decodedAs(const net::Bytes& bytes) {
  const auto decoded = coop::decode(bytes);
  REQUIRE(decoded);
  REQUIRE(decoded->has_value());
  REQUIRE(std::holds_alternative<T>(**decoded));
  return std::get<T>(**decoded);
}

net::Bytes lobbyBefore(std::size_t version) {
  net::WireWriter out;
  out.put(coop::LobbyKind).put(std::uint8_t{2}).put(std::uint8_t{1});
  out.put(coop::HostPlayerId).put(std::string_view{"host"}).put(coop::SeatState::Ready);
  if (version >= 10) {
    out.put(true).put(false);
  }
  if (version >= 12) {
    out.put(coop::CoopDifficulty::Hard);
  }
  return out.take();
}

} // namespace

TEST_CASE("the co-op messages are byte for byte what protocol 28 wrote, and read back") {
  checkRelease<coop::MessageTraits>(
      "coop-v28.txt", coop::samples::sampleMessages(),
      [](const auto& m) { return coop::encode(m); }, [](auto bytes) { return coop::decode(bytes); },
      [](const coop::Message& message) { return message; }, true);
}

TEST_CASE("the versus messages are byte for byte what protocol 4 wrote, and read back") {
  checkRelease<versus::MessageTraits>(
      "versus-v4.txt", versus::samples::sampleMessages(),
      [](const auto& m) { return versus::encode(m); },
      [](auto bytes) { return versus::decode(bytes); },
      [](const versus::Message& message) { return message; }, true);
}

TEST_CASE("a protocol 3 versus game's hello and leave still read, to tell it why it cannot play") {
  for (const Golden& old : goldens("versus-v3.txt")) {
    if (old.name != "Hello" && old.name != "Leave") {
      continue;
    }
    CAPTURE(old.name);
    const auto decoded = versus::decode(old.bytes);
    REQUIRE(decoded);
    CHECK(decoded->has_value());
  }
}

TEST_CASE("an older peer's handshake reads with the defaults of what it leaves out") {
  net::WireWriter hello;
  hello.put(coop::HelloKind);
  putIdentity(hello);
  hello.put(std::string_view{"Ana"});
  const auto older = decodedAs<coop::Hello>(hello.take());
  CHECK(older.rejoinKey == 0);
  CHECK(older.catalogHash.empty());

  const coop::Hello withCatalog{.identity = {.gameVersion = "1.0", .contentHash = "hash"},
                                .playerName = "Ana",
                                .rejoinKey = 0,
                                .catalogHash = "catalog"};
  CHECK(decodedAs<coop::Hello>(coop::encode(coop::Message{withCatalog})) == withCatalog);

  net::WireWriter welcome;
  welcome.put(coop::WelcomeKind);
  putIdentity(welcome);
  welcome.put(true).put(coop::GuestPlayerId).put(coop::RejectReason::None).put(std::uint64_t{9});
  welcome.put(std::string_view{"Host"});
  const auto accepted = decodedAs<coop::Welcome>(welcome.take());
  CHECK(accepted.hostName == "Host");
  CHECK(accepted.seatKey == 0);

  net::WireWriter refused;
  refused.put(coop::WelcomeKind);
  putIdentity(refused);
  refused.put(false)
      .put(coop::HostPlayerId)
      .put(coop::RejectReason::RoomFull)
      .put(std::uint64_t{0});
  CHECK(decodedAs<coop::Welcome>(refused.take()).reason == coop::RejectReason::RoomFull);
}

TEST_CASE(
    "an older host's lobby reads without the game state, difficulty, roam or options it did not send") {
  const auto first = decodedAs<coop::Lobby>(lobbyBefore(9));
  CHECK_FALSE(first.playing);
  CHECK(first.open);
  CHECK(first.difficulty == coop::CoopDifficulty::Standard);
  const auto playing = decodedAs<coop::Lobby>(lobbyBefore(10));
  CHECK(playing.playing);
  CHECK_FALSE(playing.open);
  CHECK(playing.difficulty == coop::CoopDifficulty::Standard);
  const auto hard = decodedAs<coop::Lobby>(lobbyBefore(12));
  CHECK(hard.difficulty == coop::CoopDifficulty::Hard);
  CHECK(hard.roam == coop::Lobby{}.roam);
  CHECK(hard.options.empty());
}
