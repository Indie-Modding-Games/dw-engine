#pragma once

#include <CoreError.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// The new game's interview as data (data/new_game_interview,
// apps/docs/modding/story.md#new-game-interview): the questions, the points each answer gives
// to traits, and the grid of traits that picks the first partner. Without the table the opening
// asks the original's questions.
namespace dwe::session {

inline constexpr std::string_view NewGameInterviewId = "data/new_game_interview";

struct InterviewAnswer {
  // Text keys (localization/<language>/<pack>.yaml).
  std::string text;
  std::map<std::string, std::int32_t, std::less<>> points;
};

struct InterviewQuestion {
  std::string id;
  // A line said before the choices, and the first row of the choices' page.
  std::optional<std::string> intro;
  std::string prompt;
  std::vector<InterviewAnswer> answers;
};

struct InterviewResult {
  std::string id;
  std::vector<std::string> traits;
  std::string partner;
};

struct NewGameInterview {
  // Each axis picks the trait of its own with the most points.
  std::vector<std::vector<std::string>> axes;
  std::vector<InterviewQuestion> questions;
  std::vector<InterviewResult> results;
};

// The most answers a question may have: the text box has room for them below its prompt.
inline constexpr std::size_t InterviewMostAnswers = 3;

core::Result<NewGameInterview> parseNewGameInterview(std::string_view yaml);
// The packs' table, composed by entries (questions and results by id); nothing when no pack has
// one.
core::Result<std::optional<NewGameInterview>>
loadNewGameInterview(const assets::VirtualFileSystem& files);

// The trait each axis picks for these answers (one per question, by its row): the most points; a
// tie goes to the trait the latest answer gave points to, and then to the one listed first.
[[nodiscard]] std::vector<std::string> interviewTraits(const NewGameInterview& interview,
                                                       std::span<const std::size_t> answers);
// The partner of the result whose traits are all picked, the one with the most traits if several
// are; with none, the one that matches the most. The first in the table wins a tie.
[[nodiscard]] std::string interviewPartner(const NewGameInterview& interview,
                                           std::span<const std::size_t> answers);

} // namespace dwe::session
