#include <LoadReport.hpp>

#include <doctest/doctest.h>

namespace dwe::modules {
namespace {

TEST_CASE("the load report notes each thing once") {
  LoadReport report;
  report.disable("netplay", "no network: the co-op menu is hidden");
  report.disable("netplay", "no network: the co-op menu is hidden");
  report.prune("edge agumon to greymon", "greymon is not installed");
  CHECK(report.notes().size() == 2);
  CHECK(report.disabled("netplay"));
  CHECK_FALSE(report.disabled("edge agumon to greymon"));
}

} // namespace
} // namespace dwe::modules
