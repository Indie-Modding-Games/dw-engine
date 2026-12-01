#define DOCTEST_CONFIG_IMPLEMENT
#include <dwe/test_support/TestSkip.hpp>

#include <doctest/doctest.h>

#include <charconv>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <print>
#include <span>
#include <string_view>
#include <system_error>
#include <vector>

// The entry point of every test executable: doctest's, plus a guard. A run whose --test-case filter
// matches no test case fails, because ctest registers one entry per test name and an entry whose
// filter matches nothing (a name split across string literals, a test renamed since the last
// configure) would otherwise pass without running anything. A test that skips itself by returning,
// such as one on the user's disc when DWE_DISC is not set, still matches its filter. Skip with
// dwe::test_support::skipCase and return, not with doctest::skip(): a case with that decorator
// matches no filter. A run whose every case skipped exits with SkippedRunExitCode.
//
// --dwe-shard=<index>/<count> runs one of count slices (index from 1) of the cases that pass the
// filters, so ctest runs the slices of a big executable side by side. The cases are put in an order
// mixed by a fixed seed, which spreads the slow ones over the slices, and cut in count contiguous
// slices: the slices of one count run every case once.

namespace {

// Lets a run whose --test-case filter matches nothing pass: for the catch-all entries, which
// usually find nothing.
constexpr std::string_view AllowNoMatchOption = "--dwe-allow-no-match";
constexpr int NoMatchExitCode = 2; // the guard's test in CMakeLists.txt expects it
constexpr std::string_view NoMatchMessage =
    "[dwe] the --test-case filter matches no test case: the test was renamed or its name is split across string "
    "literals; reconfigure, or keep the name in one literal";

// doctest reads its options with any number of leading dashes and an optional "dt-" prefix.
constexpr std::string_view DoctestOptionPrefix = "dt-";
constexpr std::string_view TestCaseFilterOption = "test-case=";
constexpr std::string_view TestCaseFilterShortOption = "tc=";

bool isTestCaseFilter(std::string_view argument) {
  const std::size_t dashes = argument.find_first_not_of('-');
  if (dashes == 0 || dashes == std::string_view::npos) {
    return false;
  }
  argument.remove_prefix(dashes);
  if (argument.starts_with(DoctestOptionPrefix)) {
    argument.remove_prefix(DoctestOptionPrefix.size());
  }
  return argument.starts_with(TestCaseFilterOption) ||
         argument.starts_with(TestCaseFilterShortOption);
}

constexpr std::string_view ShardOption = "--dwe-shard=";
constexpr int ShardSeed = 1;
constexpr int BadShardExitCode = 3;

struct Shard {
  unsigned index = 0;
  unsigned count = 0;
};

struct GuardOptions {
  bool hasTestCaseFilter = false;
  bool allowNoMatch = false;
  std::optional<std::string_view> shard;
};

GuardOptions guardOptionsOf(std::span<const char* const> arguments) {
  GuardOptions options;
  for (const std::string_view argument : arguments) {
    options.hasTestCaseFilter = options.hasTestCaseFilter || isTestCaseFilter(argument);
    options.allowNoMatch = options.allowNoMatch || argument == AllowNoMatchOption;
    if (argument.starts_with(ShardOption)) {
      options.shard = argument.substr(ShardOption.size());
    }
  }
  return options;
}

// How many test cases passed the filters of the last run; empty when nothing ran, as for --help or
// --list-test-cases.
std::optional<unsigned>& casesPassingFilters() {
  static std::optional<unsigned> count;
  return count;
}

// A doctest listener that records the count of the run.
class FilterMatchListener final : public doctest::IReporter {
public:
  explicit FilterMatchListener(const doctest::ContextOptions& /*options*/) {}

  void report_query(const doctest::QueryData& /*data*/) override {}
  void test_run_start() override {}
  void test_run_end(const doctest::TestRunStats& stats) override {
    casesPassingFilters() = stats.numTestCasesPassingFilters;
  }
  void test_case_start(const doctest::TestCaseData& /*data*/) override {}
  void test_case_reenter(const doctest::TestCaseData& /*data*/) override {}
  void test_case_end(const doctest::CurrentTestCaseStats& /*stats*/) override {}
  void test_case_exception(const doctest::TestCaseException& /*exception*/) override {}
  void subcase_start(const doctest::SubcaseSignature& /*signature*/) override {}
  void subcase_end() override {}
  void log_assert(const doctest::AssertData& /*data*/) override {}
  void log_message(const doctest::MessageData& /*data*/) override {}
  void test_case_skipped(const doctest::TestCaseData& /*data*/) override {}
};

} // namespace

DOCTEST_REGISTER_LISTENER("dwe-filter-match", 1, FilterMatchListener);

namespace {

std::optional<unsigned> numberOf(std::string_view text) {
  unsigned number = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
  if (error != std::errc{} || end != text.data() + text.size()) {
    return std::nullopt;
  }
  return number;
}

// "<index>/<count>", with 1 <= index <= count.
std::optional<Shard> shardOf(std::string_view text) {
  const std::size_t slash = text.find('/');
  if (slash == std::string_view::npos) {
    return std::nullopt;
  }
  const std::optional<unsigned> index = numberOf(text.substr(0, slash));
  const std::optional<unsigned> count = numberOf(text.substr(slash + 1));
  if (!index || !count || *index == 0 || *index > *count) {
    return std::nullopt;
  }
  return Shard{.index = *index, .count = *count};
}

// How many cases pass the filters, counted by doctest without printing anything.
class CaseCounter final : public doctest::IReporter {
public:
  explicit CaseCounter(const doctest::ContextOptions& /*options*/) {}

  void report_query(const doctest::QueryData& data) override {
    counted() = data.run_stats->numTestCasesPassingFilters;
  }
  void test_run_start() override {}
  void test_run_end(const doctest::TestRunStats& /*stats*/) override {}
  void test_case_start(const doctest::TestCaseData& /*data*/) override {}
  void test_case_reenter(const doctest::TestCaseData& /*data*/) override {}
  void test_case_end(const doctest::CurrentTestCaseStats& /*stats*/) override {}
  void test_case_exception(const doctest::TestCaseException& /*exception*/) override {}
  void subcase_start(const doctest::SubcaseSignature& /*signature*/) override {}
  void subcase_end() override {}
  void log_assert(const doctest::AssertData& /*data*/) override {}
  void log_message(const doctest::MessageData& /*data*/) override {}
  void test_case_skipped(const doctest::TestCaseData& /*data*/) override {}

  static unsigned& counted() {
    static unsigned count = 0;
    return count;
  }
};

} // namespace

DOCTEST_REGISTER_REPORTER("dwe-case-counter", 0, CaseCounter);

namespace {

// doctest reads flags such as --count only from the command line, not through setOption.
unsigned casesPassing(std::span<const char* const> arguments) {
  std::vector<const char*> counting{arguments.begin(), arguments.end()};
  counting.push_back("--count");
  counting.push_back("--reporters=dwe-case-counter");
  doctest::Context context{static_cast<int>(counting.size()), counting.data()};
  context.run();
  return CaseCounter::counted();
}

// Runs only the shard's slice of the cases, in the mixed order. doctest numbers the cases that pass
// the filters from 1; an empty slice starts past the last case.
void restrictToShard(doctest::Context& context, const Shard& shard, unsigned cases) {
  const auto first = static_cast<unsigned>(std::size_t{shard.index - 1} * cases / shard.count) + 1;
  const auto last = static_cast<unsigned>(std::size_t{shard.index} * cases / shard.count);
  context.setOption("order-by", "rand");
  context.setOption("rand-seed", ShardSeed);
  context.setOption("first", static_cast<int>(first <= last ? first : cases + 1));
  context.setOption("last", static_cast<int>(first <= last ? last : cases + 1));
}

} // namespace

int main(int argc, char** argv) {
  const std::span<const char* const> arguments{argv, static_cast<std::size_t>(argc)};
  const GuardOptions options = guardOptionsOf(arguments);
  doctest::Context context{argc, argv};
  if (options.shard) {
    const std::optional<Shard> shard = shardOf(*options.shard);
    if (!shard) {
      std::println(stderr, "[dwe] {}{} is not <index>/<count> with 1 <= index <= count",
                   ShardOption, *options.shard);
      return BadShardExitCode;
    }
    restrictToShard(context, *shard, casesPassing(arguments));
  }
  const int result = context.run();
  if (context.shouldExit() || result != 0) {
    return result;
  }
  if (options.hasTestCaseFilter && !options.allowNoMatch && casesPassingFilters() == 0U) {
    std::println(stderr, "{}", NoMatchMessage);
    return NoMatchExitCode;
  }
  if (dwe::test_support::skippedEveryCase()) {
    return dwe::test_support::SkippedRunExitCode;
  }
  return 0;
}
