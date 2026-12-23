#pragma once

#include <MapImages.hpp>
#include <OptionId.hpp>
#include <RouteTable.hpp>

#include <optional>
#include <string>
#include <string_view>

#include "core/settings/OptionContext.hpp"

namespace dwe::app {

// The rows of the style group with two drawings of one thing (apps/docs/architecture/
// game-variants.md, «Classic or Retail»): the maps', from the packs of the map_art style, and the
// bag's item icons, which only the UI reads.
inline constexpr std::string_view MapArtSetting = "map_art";
inline constexpr std::string_view ItemArtSetting = "item_art";
inline constexpr std::string_view ClassicStyle = "classic";
inline constexpr std::string_view RetailStyle = "retail";

// The saved choices as the game takes them: the original's maps and the renewed icons for nothing
// saved or an unknown value.
[[nodiscard]] assets::MapArt mapArtOf(const std::optional<std::string>& saved);
[[nodiscard]] std::string_view itemArtOf(const std::optional<std::string>& saved);

// Whether every option that changes the original's rules is on its classic side, as the Classic
// style and Classic Enhanced leave them: what an expansion adds to the original's maps stays
// closed.
[[nodiscard]] bool keepsOriginalContent(const UserSettings& settings);

class StyleOptions {
public:
  static constexpr std::string_view Name = "style_options";
  static constexpr auto routes() {
    using contract::OptionId;
    return routing::commands(routing::on<OptionId::MapArt>(&StyleOptions::mapArt),
                             routing::on<OptionId::ItemArt>(&StyleOptions::itemArt));
  }

  explicit StyleOptions(const OptionContext& context) : context_{context} {}

  void publish();

private:
  void mapArt(const ui::UiValue& value) { choose(context_.config.settings.ui.mapArt, value); }
  void itemArt(const ui::UiValue& value) { choose(context_.config.settings.ui.itemArt, value); }
  void choose(std::optional<std::string>& saved, const ui::UiValue& value);

  OptionContext context_;
};

} // namespace dwe::app
