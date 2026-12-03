#include <dwe/test_support/QuietReporter.hpp>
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

class SkipListener final : public QuietReporter {
public:
  using QuietReporter::QuietReporter;

  void test_case_start(const doctest::TestCaseData& /*data*/) override {
    skipCount().caseMarked = false;
  }
  void test_case_end(const doctest::CurrentTestCaseStats& stats) override {
    SkipCount& count = skipCount();
    ++count.ran;
    if (count.caseMarked && stats.numAssertsCurrentTest == 0) {
      ++count.skipped;
    }
  }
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
