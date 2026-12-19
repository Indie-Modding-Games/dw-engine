#include "core/settings/NeedBubbleOptions.hpp"

#include <algorithm>
#include <array>

namespace dwe::app {
namespace {

constexpr std::array<std::string_view, 4> NeedBubbleStyles{"classic", "tidy_pill", "balloon_chips",
                                                           "thought_cloud"};

} // namespace

std::string_view needBubbleStyleName(const std::optional<std::string>& saved) {
  const auto found = std::ranges::find_if(
      NeedBubbleStyles, [&saved](std::string_view style) { return saved && style == *saved; });
  return found != NeedBubbleStyles.end() ? *found : DefaultNeedBubbleStyle;
}

void NeedBubbleOptions::publish() {
  context_.ui.setSetting(NeedBubbleStyleSetting, std::string{needBubbleStyleName(
                                                     context_.config.settings.ui.needBubbleStyle)});
}

void NeedBubbleOptions::change(const ui::UiValue& value) {
  if (const std::string* name = textOf(value);
      name != nullptr && needBubbleStyleName(*name) == *name) {
    context_.config.settings.ui.needBubbleStyle = *name;
  }
  publish();
  context_.keep([](PlaySession& play) { play.applyPlayOptions(); });
}

} // namespace dwe::app
