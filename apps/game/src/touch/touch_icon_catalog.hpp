#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "touch_icon_set.hpp"

namespace dwe::app::touch {

// The touch buttons' pictures by UI skin: the skin's own field menu icons, or the concept's
// (ui/touch) for a skin without them.
class TouchIconCatalog {
public:
  using SkinIcons = std::map<std::string, TouchIconSet, std::less<>>;

  TouchIconCatalog(const TouchIconSet& base, SkinIcons skins)
      : base_(base), skins_(std::move(skins)) {}

  [[nodiscard]] const TouchIconSet& base() const { return base_; }
  [[nodiscard]] bool hasOwn(std::string_view skin) const { return skins_.contains(skin); }
  [[nodiscard]] const TouchIconSet& forSkin(std::string_view skin) const {
    const auto found = skins_.find(skin);
    return found != skins_.end() ? found->second : base_;
  }

private:
  TouchIconSet base_;
  SkinIcons skins_;
};

} // namespace dwe::app::touch
