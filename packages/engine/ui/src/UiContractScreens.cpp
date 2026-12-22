#include <UiContractScreens.hpp>

namespace dwe::ui {

void ContractScreens::addName(std::string_view name, std::string_view contractScreen) {
  if (const std::optional<std::uint32_t> known = index(contractScreen)) {
    names_.insert_or_assign(std::string{name}, *known);
  }
}

std::optional<std::uint32_t> ContractScreens::index(std::string_view name) const {
  if (contract_ == nullptr) {
    return std::nullopt;
  }
  if (const auto other = names_.find(name); other != names_.end()) {
    return other->second;
  }
  for (std::uint32_t at = 0; at < contract_->screen_count; ++at) {
    if (name == contract_->screens[at]) {
      return at;
    }
  }
  return std::nullopt;
}

std::string_view ContractScreens::name(std::uint32_t screen) const {
  return contract_ != nullptr && screen < contract_->screen_count ? contract_->screens[screen]
                                                                  : std::string_view{};
}

} // namespace dwe::ui
