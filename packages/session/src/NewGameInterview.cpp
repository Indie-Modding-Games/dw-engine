#include <AssetId.hpp>
#include <CoreYaml.hpp>
#include <NewGameInterview.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>
#include <YamlReader.hpp>

#include <game_table_document.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

namespace {

constexpr std::string_view InterviewContext = "data/new_game_interview";

constexpr std::array InterviewSections{
    assets::EntrySection{.section = "questions", .entryKey = "id", .numbered = false},
    assets::EntrySection{.section = "results", .entryKey = "id", .numbered = false}};
constexpr assets::TableComposition InterviewComposition{.sections = InterviewSections};

InterviewAnswer readAnswer(assets::YamlReader& reader, const core::YamlNode& node) {
  InterviewAnswer answer;
  if (!reader.expectKeys(node, "an answer", {"text", "points"})) {
    return answer;
  }
  answer.text = reader.text(reader.field(node, "text"));
  const core::YamlNode& points = reader.field(node, "points");
  if (!points.isMapping()) {
    reader.fail(points, "points must map traits to numbers");
    return answer;
  }
  for (const core::YamlEntry& entry : points.entries()) {
    answer.points[entry.key] = reader.integer<std::int32_t>(entry.value);
  }
  return answer;
}

InterviewQuestion readQuestion(assets::YamlReader& reader, const core::YamlNode& node) {
  InterviewQuestion question;
  if (!reader.expectKeys(node, "a question", {"id", "prompt", "answers"}, {"intro"})) {
    return question;
  }
  question.id = reader.text(reader.field(node, "id"));
  question.prompt = reader.text(reader.field(node, "prompt"));
  if (const core::YamlNode* intro = node.find("intro"); intro != nullptr) {
    question.intro = reader.text(*intro);
  }
  const core::YamlNode& answers = reader.field(node, "answers");
  for (const core::YamlNode& answer : reader.sequence(answers, "answers")) {
    question.answers.push_back(readAnswer(reader, answer));
  }
  if (reader.ok() &&
      (question.answers.size() < 2 || question.answers.size() > InterviewMostAnswers)) {
    reader.fail(answers, "a question has 2 or 3 answers");
  }
  return question;
}

InterviewResult readResult(assets::YamlReader& reader, const core::YamlNode& node) {
  InterviewResult result;
  if (!reader.expectKeys(node, "a result", {"id", "traits", "partner"})) {
    return result;
  }
  result.id = reader.text(reader.field(node, "id"));
  for (const core::YamlNode& trait : reader.sequence(reader.field(node, "traits"), "traits")) {
    result.traits.push_back(reader.text(trait));
  }
  result.partner = reader.text(reader.field(node, "partner"));
  return result;
}

core::Result<NewGameInterview> readInterview(const core::YamlNode& root) {
  assets::YamlReader reader;
  NewGameInterview interview;
  if (!reader.expectKeys(root, InterviewContext, {"axes", "questions", "results"})) {
    return reader.finish(std::move(interview), InterviewContext);
  }
  for (const core::YamlNode& axis : reader.sequence(reader.field(root, "axes"), "axes")) {
    std::vector<std::string>& traits = interview.axes.emplace_back();
    for (const core::YamlNode& trait : reader.sequence(axis, "an axis")) {
      traits.push_back(reader.text(trait));
    }
  }
  for (const core::YamlNode& question :
       reader.sequence(reader.field(root, "questions"), "questions")) {
    interview.questions.push_back(readQuestion(reader, question));
  }
  const core::YamlNode& results = reader.field(root, "results");
  for (const core::YamlNode& result : reader.sequence(results, "results")) {
    interview.results.push_back(readResult(reader, result));
  }
  if (reader.ok() &&
      (interview.questions.empty() || interview.results.empty() || interview.axes.empty())) {
    reader.fail(root, "the interview needs an axis, a question and a result");
  }
  return reader.finish(std::move(interview), InterviewContext);
}

std::size_t matched(const InterviewResult& result, std::span<const std::string> traits) {
  return static_cast<std::size_t>(
      std::ranges::count_if(result.traits, [&](const std::string& trait) {
        return std::ranges::contains(traits, trait);
      }));
}

} // namespace

core::Result<NewGameInterview> parseNewGameInterview(std::string_view yaml) {
  auto tree = assets::parseTableDocument(yaml, InterviewContext);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  return readInterview(*tree);
}

core::Result<std::optional<NewGameInterview>>
loadNewGameInterview(const assets::VirtualFileSystem& files) {
  auto id = assets::AssetId::parse(NewGameInterviewId);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (files.resolve(*id) == nullptr) {
    return std::optional<NewGameInterview>{};
  }
  auto tree = assets::readTableDocument(files, *id, InterviewContext, InterviewComposition);
  if (!tree) {
    return std::unexpected{tree.error()};
  }
  auto interview = readInterview(*tree);
  if (!interview) {
    return std::unexpected{interview.error()};
  }
  return std::optional{std::move(*interview)};
}

std::vector<std::string> interviewTraits(const NewGameInterview& interview,
                                         std::span<const std::size_t> answers) {
  std::map<std::string, std::int32_t, std::less<>> points;
  std::map<std::string, std::size_t, std::less<>> latest;
  const std::size_t asked = std::min(answers.size(), interview.questions.size());
  for (std::size_t question = 0; question < asked; ++question) {
    const auto& choices = interview.questions[question].answers;
    if (answers[question] >= choices.size()) {
      continue;
    }
    for (const auto& [trait, value] : choices[answers[question]].points) {
      points[trait] += value;
      if (value > 0) {
        latest[trait] = question + 1;
      }
    }
  }
  const auto score = [&](const std::string& trait) {
    const auto point = points.find(trait);
    const auto last = latest.find(trait);
    return std::pair{point == points.end() ? 0 : point->second,
                     last == latest.end() ? std::size_t{0} : last->second};
  };
  std::vector<std::string> picked;
  for (const std::vector<std::string>& axis : interview.axes) {
    const std::string* best = nullptr;
    for (const std::string& trait : axis) {
      if (best == nullptr || score(trait) > score(*best)) {
        best = &trait;
      }
    }
    if (best != nullptr) {
      picked.push_back(*best);
    }
  }
  return picked;
}

std::string interviewPartner(const NewGameInterview& interview,
                             std::span<const std::size_t> answers) {
  const std::vector<std::string> traits = interviewTraits(interview, answers);
  const InterviewResult* best = nullptr;
  const auto rank = [&](const InterviewResult& result) {
    const std::size_t hits = matched(result, traits);
    const bool whole = hits == result.traits.size();
    return std::pair{whole, whole ? result.traits.size() : hits};
  };
  for (const InterviewResult& result : interview.results) {
    if (best == nullptr || rank(result) > rank(*best)) {
      best = &result;
    }
  }
  return best != nullptr ? best->partner : std::string{};
}

} // namespace dwe::session
