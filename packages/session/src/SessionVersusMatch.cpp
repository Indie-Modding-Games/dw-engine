#include <BattleRegistry.hpp>
#include <OnlineContent.hpp>
#include <SessionVersusMatch.hpp>

#include <cstddef>
#include <utility>

namespace dwe::session {

namespace {

// The low byte of an input carries the command; the rest is free for later protocol versions.
constexpr std::uint32_t CommandMask = 0xFF;
constexpr auto LastCommand = static_cast<std::uint32_t>(game::battle::Command::Finisher);

} // namespace

game::versus::VersusFighter versusFighterOf(const RegisteredPartner& partner,
                                            const net::ContentPrints& species) {
  net::ContentPrint print = net::printOf(species, partner.species);
  return {.name = partner.name,
          .species = partner.species,
          .hp = partner.hp,
          .mp = partner.mp,
          .offense = partner.offense,
          .defense = partner.defense,
          .speed = partner.speed,
          .brains = partner.brains,
          .discipline = partner.discipline,
          .techniques = partner.techniques,
          .speciesName = std::move(print.name),
          .speciesPrint = std::move(print.print)};
}

game::versus::Identity versusIdentity(std::string gameVersion, const OnlineContent& content) {
  return {.protocol = game::versus::ProtocolVersion,
          .gameVersion = std::move(gameVersion),
          .contentHash = content.hash};
}

std::uint32_t versusInputOf(game::battle::Command command) {
  return static_cast<std::uint32_t>(command);
}

game::battle::Command versusCommandOf(std::uint32_t input) {
  const std::uint32_t command = input & CommandMask;
  return command > LastCommand ? game::battle::Command::None
                               : static_cast<game::battle::Command>(command);
}

void commandVersus(game::battle::Battle& battle, const std::array<std::uint32_t, 2>& inputs) {
  const std::array<game::battle::FighterId, 2> sides{game::battle::PartnerId,
                                                     game::battle::RivalId};
  for (std::size_t side = 0; side < sides.size(); ++side) {
    const game::battle::Command command = versusCommandOf(inputs.at(side));
    if (command != game::battle::Command::None) {
      // A refused command is dropped alike on both machines.
      (void)battle.command(command, sides.at(side));
    }
  }
}

game::versus::RoundResult roundResultOf(const game::battle::BattleResult& result) {
  if (result.draw) {
    return game::versus::RoundResult::BothLost;
  }
  return result.outcome == game::battle::Outcome::Victory ? game::versus::RoundResult::HostWon
                                                          : game::versus::RoundResult::GuestWon;
}

std::uint64_t roundSeed(const game::versus::SeriesSetup& setup, std::int32_t round) {
  return setup.seed + static_cast<std::uint64_t>(round);
}

} // namespace dwe::session
