#include <dwe/test_support/TestSkip.hpp>

#include <doctest/doctest.h>

#include <string>

namespace dwe::test_support {
namespace {

struct SkipCount {
  bool caseMarked = false;
  unsigned ran = 0;
  unsigned skipped = 0;
};

SkipCount& skipCount() {
  static SkipCount count;
  return count;
}

class SkipListener final : public doctest::IReporter {
public:
  explicit SkipListener(const doctest::ContextOptions& /*options*/) {}

  void report_query(const doctest::QueryData& /*data*/) override {}
  void test_run_start() override {}
  void test_run_end(const doctest::TestRunStats& /*stats*/) override {}
  void test_case_start(const doctest::TestCaseData& /*data*/) override {
    skipCount().caseMarked = false;
  }
  void test_case_reenter(const doctest::TestCaseData& /*data*/) override {}
  void test_case_end(const doctest::CurrentTestCaseStats& stats) override {
    SkipCount& count = skipCount();
    ++count.ran;
    if (count.caseMarked && stats.numAssertsCurrentTest == 0) {
      ++count.skipped;
    }
  }
  void test_case_exception(const doctest::TestCaseException& /*exception*/) override {}
  void subcase_start(const doctest::SubcaseSignature& /*signature*/) override {}
  void subcase_end() override {}
  void log_assert(const doctest::AssertData& /*data*/) override {}
  void log_message(const doctest::MessageData& /*data*/) override {}
  void test_case_skipped(const doctest::TestCaseData& /*data*/) override {}
};

} // namespace

void skipCase(std::string_view reason) {
  skipCount().caseMarked = true;
  MESSAGE("skipped: " << std::string{reason});
}

bool skippedEveryCase() {
  const SkipCount& count = skipCount();
  return count.ran > 0 && count.skipped == count.ran;
}

} // namespace dwe::test_support

DOCTEST_REGISTER_LISTENER("dwe-skip", 2, dwe::test_support::SkipListener);
