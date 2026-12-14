#pragma once

#include <BattleRequests.hpp>
#include <CoreError.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// Resident challenges after the ending (data/resident_challenges,
// apps/docs/modding/story.md#resident-challenges): every day each open pool sends one of its
// recruited residents out as a challenger, whose stats keep up with the partner's. Without the
// table nothing happens.
namespace dwe::session {

class CityAdapter;
class InventoryAdapter;
class StoryAdapter;

inline constexpr std::string_view ResidentChallengesId = "data/resident_challenges";
inline constexpr std::int32_t ChallengeStatMost = 9999;

namespace resident_challenge_api {
inline constexpr std::string_view Challenger = "challenger";
inline constexpr std::string_view ArmChallenge = "arm_challenge";
inline constexpr std::string_view WinChallenge = "win_challenge";
inline constexpr std::string_view LoseChallenge = "lose_challenge";
inline constexpr std::string_view ChallengeRiddle = "challenge_riddle";
inline constexpr std::string_view RiddleAnswer = "riddle_answer";
inline constexpr std::string_view SolveRiddle = "solve_riddle";
} // namespace resident_challenge_api

enum class ChallengeStages { SameOrLower, Any };

struct ChallengeResident {
  std::string id;
  std::string species;
  std::string pool;
  std::optional<std::string> rewardItem;
  std::int32_t rewardBits = 0;
  // One of these is asked each day before the fight can be armed.
  std::vector<std::string> riddles;
};

struct ChallengeRiddleEntry {
  std::string id;
  std::string prompt;
  std::vector<std::string> answers;
  std::int32_t correct = 1;
};

struct ChallengePool {
  std::string id;
  // Closed until every resident of the pool joined the city.
  bool needsAllRecruited = false;
};

struct ResidentChallengeTable {
  std::int32_t partnerPercent = 0;
  ChallengeStages stages = ChallengeStages::SameOrLower;
  // The challenger's fight keeps the tamer's bag shut.
  bool noItems = false;
  std::vector<ChallengePool> pools;
  std::vector<ChallengeResident> residents;
  std::vector<ChallengeRiddleEntry> riddles;
};

core::Result<ResidentChallengeTable> parseResidentChallenges(std::string_view yaml);
core::Result<std::optional<ResidentChallengeTable>>
loadResidentChallenges(const assets::VirtualFileSystem& files);

// A challenger's stat: its own, or the partner's raised by the percent if that is more, at most
// ChallengeStatMost.
[[nodiscard]] std::int32_t challengeStat(std::int32_t own, std::int32_t partner,
                                         std::int32_t partnerPercent);

struct ChallengeDay {
  std::string today;
  std::string yesterday;
  bool beaten = false;
  bool tried = false;
  std::set<std::string, std::less<>> sent;
  std::string riddle;
  bool solved = false;
};

// Each pool's day, as saved, and the pool whose challenger the next battle raises.
struct ChallengeState {
  std::map<std::string, ChallengeDay, std::less<>> days;
  std::optional<std::string> armed;
};

struct ResidentChallengesDesc {
  const assets::VirtualFileSystem* files = nullptr;
  StoryAdapter* story = nullptr;
  CityAdapter* city = nullptr;
  InventoryAdapter* inventory = nullptr;
};

class ResidentChallenges final : public SessionSystem {
public:
  explicit ResidentChallenges(ResidentChallengesDesc desc);
  ~ResidentChallenges() override;
  ResidentChallenges(const ResidentChallenges&) = delete;
  ResidentChallenges& operator=(const ResidentChallenges&) = delete;
  ResidentChallenges(ResidentChallenges&&) = delete;
  ResidentChallenges& operator=(ResidentChallenges&&) = delete;

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  // Sends each open pool's next challenger, as a midnight does.
  void newDay(GameSession& session);
  // The pool's challenger today, while it is not beaten.
  [[nodiscard]] std::optional<std::string> challenger(std::string_view pool) const;
  // Today's riddle of the pool's challenger while it is not answered.
  [[nodiscard]] const ChallengeRiddleEntry* riddle(std::string_view pool) const;
  // True and the fight can be armed when `answer` (from 1) is the right one.
  core::Result<bool> solveRiddle(std::string_view pool, std::int32_t answer);
  // The next battle against the pool's challenger raises its stats (adjustBattle); refused while
  // its riddle is not answered.
  core::Result<void> arm(std::string_view pool);
  void adjustBattle(const GameSession& session, BattleRequest& request);
  // A win gives the reward and sends it home for the day; a loss keeps it there.
  core::Result<void> finish(std::string_view pool, bool won);

private:
  ResidentChallengesDesc desc_;
  std::optional<ResidentChallengeTable> table_;
  ChallengeState state_;
  std::unique_ptr<game::save::SectionSerializer> serializer_;
};

} // namespace dwe::session
