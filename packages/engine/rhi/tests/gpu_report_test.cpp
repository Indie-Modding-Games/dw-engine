#include <RhiGpuReport.hpp>

#include <doctest/doctest.h>
#include <vulkan/vulkan.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "report/GpuReportText.hpp"

#ifndef _WIN32
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>

#include <csignal>
#include <cstdlib>
#endif

using namespace dwe::rhi;

namespace {

std::optional<std::string_view> passName(std::uint32_t marker) {
  constexpr std::array<std::string_view, 4> Names{"shadow pass", "map pass", "models pass",
                                                  "presenting frame 9"};
  if (marker == 0 || marker > Names.size()) {
    return std::nullopt;
  }
  return Names.at(marker - 1);
}

} // namespace

TEST_CASE("a device fault lists the faulting address range and the vendor record") {
  std::array addresses{
      VkDeviceFaultAddressInfoEXT{.addressType = VK_DEVICE_FAULT_ADDRESS_TYPE_READ_INVALID_EXT,
                                  .reportedAddress = 0x12345678,
                                  .addressPrecision = 0x1000}};
  std::array vendor{VkDeviceFaultVendorInfoEXT{
      .description = "page fault", .vendorFaultCode = 0x2a, .vendorFaultData = 0xbeef}};
  VkDeviceFaultCountsEXT counts{};
  counts.addressInfoCount = 1;
  counts.vendorInfoCount = 1;
  VkDeviceFaultInfoEXT fault{.sType = VK_STRUCTURE_TYPE_DEVICE_FAULT_INFO_EXT,
                             .pNext = nullptr,
                             .description = "GPU hang",
                             .pAddressInfos = addresses.data(),
                             .pVendorInfos = vendor.data(),
                             .pVendorBinaryData = nullptr};
  CHECK(describeDeviceFault(counts, fault) == "device fault: GPU hang\n"
                                              "  invalid read at 0x12345000..0x12345fff\n"
                                              "  vendor: page fault (code 0x2a, data 0xbeef)\n");
}

TEST_CASE("the markers name the last pass the GPU finished and the first it never reached") {
  CHECK(describeMarkers("frame", 2, 4, passName) ==
        "frame markers: last finished #2 map pass; first unfinished #3 models pass\n");
  CHECK(describeMarkers("frame", 0, 4, passName) ==
        "frame markers: last finished none; first unfinished #1 shadow pass\n");
  CHECK(describeMarkers("upload", 4, 4, passName) ==
        "upload markers: last finished #4 presenting frame 9; first unfinished none\n");
  CHECK(describeMarkers("frame", 4, 5, passName) ==
        "frame markers: last finished #4 presenting frame 9; first unfinished #5 (too old to "
        "name)\n");
  CHECK(describeMarkers("frame", 7, 4, passName) ==
        "frame markers: the GPU wrote #7, past the 4 recorded\n");
}

#ifndef _WIN32

namespace {

constexpr int HandedOn = 40;
constexpr int Garbled = 41;

void* forbiddenPage() {
  constexpr std::size_t Size = 4096;
  static void* const page = mmap(nullptr, Size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  return page;
}

// A crash dump's handler, as Android's and AddressSanitizer's: it reads where the fault was.
void dumpFault(int number, siginfo_t* info, void* context) {
  const bool whole = info != nullptr && info->si_signo == number &&
                     info->si_addr == forbiddenPage() && context != nullptr;
  _exit(whole ? HandedOn : Garbled);
}

void plainHandler(int number) {
  _exit(number == SIGSEGV || number == SIGBUS ? HandedOn : Garbled);
}

void setHandler(const struct sigaction& action) {
  for (const int number : {SIGSEGV, SIGBUS}) {
    sigaction(number, &action, nullptr);
  }
}

// How a process ends that installs the crash reporter over `previous` and then writes where it may
// not: the status of waitpid.
int crashOver(const struct sigaction& previous) {
  const pid_t child = fork();
  if (child == 0) {
    void* const page = forbiddenPage();
    setHandler(previous);
    gpuInstallCrashReporter();
    *static_cast<volatile int*>(page) = 1;
    _exit(EXIT_SUCCESS);
  }
  int status = 0;
  REQUIRE(waitpid(child, &status, 0) == child);
  return status;
}

} // namespace

TEST_CASE("the crash reporter hands a fault on with its address and registers") {
  struct sigaction previous{};
  previous.sa_sigaction = &dumpFault;
  previous.sa_flags = SA_SIGINFO;
  const int status = crashOver(previous);
  REQUIRE(WIFEXITED(status));
  CHECK(WEXITSTATUS(status) == HandedOn);
}

TEST_CASE("the crash reporter hands a fault on to a handler of the signal's number alone") {
  struct sigaction previous{};
  previous.sa_handler = &plainHandler;
  const int status = crashOver(previous);
  REQUIRE(WIFEXITED(status));
  CHECK(WEXITSTATUS(status) == HandedOn);
}

TEST_CASE("a fault that nothing handled before still ends the process by its signal") {
  struct sigaction previous{};
  previous.sa_handler = SIG_DFL;
  const int status = crashOver(previous);
  REQUIRE(WIFSIGNALED(status));
  CHECK((WTERMSIG(status) == SIGSEGV || WTERMSIG(status) == SIGBUS));
}

#endif
