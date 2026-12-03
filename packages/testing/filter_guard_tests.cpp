#include <doctest/doctest.h>

#include <print>

// The test case that the filter guard's ctest entries in CMakeLists.txt select, by its full name or
// by a part of it. It says when it runs, for the entries that check it did not.
TEST_CASE("the filter guard's test case runs") {
  std::println("the filter guard's test case ran");
  CHECK(true);
}
