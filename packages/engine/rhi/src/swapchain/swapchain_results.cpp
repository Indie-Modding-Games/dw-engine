#include "swapchain_results.hpp"

#include <algorithm>
#include <array>
#include <cstddef>

#include "swapchain_platform.hpp"

namespace dwe::rhi {
namespace {

struct ResultRule {
  VkResult result;
  SwapchainResponse response;
};

constexpr SwapchainResponse Proceed{};
constexpr SwapchainResponse AcquireFailure{.skipFrame = true, .stale = true, .reportFailure = true};
constexpr SwapchainResponse PresentFailure{.stale = true, .reportFailure = true};

constexpr std::array AcquireRules{
    ResultRule{.result = VK_SUCCESS, .response = Proceed},
    ResultRule{.result = VK_SUBOPTIMAL_KHR,
               .response = {.stale = ThisSwapchainPlatform.suboptimalIsStale}},
    ResultRule{.result = VK_ERROR_OUT_OF_DATE_KHR, .response = {.skipFrame = true, .stale = true}},
    ResultRule{.result = VK_ERROR_SURFACE_LOST_KHR,
               .response = {.skipFrame = true, .surfaceLost = true}},
};

constexpr std::array PresentRules{
    ResultRule{.result = VK_SUCCESS, .response = Proceed},
    ResultRule{.result = VK_SUBOPTIMAL_KHR,
               .response = {.stale = ThisSwapchainPlatform.suboptimalIsStale}},
    ResultRule{.result = VK_ERROR_OUT_OF_DATE_KHR, .response = {.stale = true}},
    ResultRule{.result = VK_ERROR_SURFACE_LOST_KHR,
               .response = {.stale = true, .surfaceLost = true, .reportFailure = true}},
};

template <std::size_t Count>
SwapchainResponse responseOf(const std::array<ResultRule, Count>& rules, VkResult result,
                             const SwapchainResponse& otherwise) {
  const auto rule = std::ranges::find(rules, result, &ResultRule::result);
  return rule == rules.end() ? otherwise : rule->response;
}

} // namespace

SwapchainResponse acquireResponse(VkResult result) {
  return responseOf(AcquireRules, result, AcquireFailure);
}

SwapchainResponse presentResponse(VkResult result) {
  return responseOf(PresentRules, result, PresentFailure);
}

bool isSwapchainTrouble(VkResult result) {
  return result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR;
}

} // namespace dwe::rhi
