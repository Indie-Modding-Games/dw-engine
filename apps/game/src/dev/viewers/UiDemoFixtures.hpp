#pragma once

#include <CoreError.hpp>
#include <PartnerStatusView.hpp>
#include <Ui.hpp>
#include <VirtualFileSystem.hpp>

#include <filesystem>
#include <optional>

#include "UiDemoState.hpp"
#include "partner_portrait.hpp"

namespace dwe::app {

// Made-up values for the demo's menus: none is read from or written to a game or a save.
void setPlayerFixture(ui::UiFrame& ui);
void setMenuFixture(ui::UiFrame& ui, const DemoDisplaySettings& settings, bool fishing);
[[nodiscard]] screens::PartnerStatusView partnerStatusFixture();
// An empty ten-slot bag exercises layout and navigation without a save or inventory effects.
void publishEmptyBag(ui::UiFrame& ui);

// The chart (and its details) from a metadata file; false when it cannot be read (logged).
bool loadChartFixture(ui::Ui& ui, const assets::VirtualFileSystem& files,
                      const std::filesystem::path& path, bool allRaised);
bool loadChartDetailFixture(ui::Ui& ui, const std::filesystem::path& path);

// A bag of `slots` slots filled with sample items, one of them read-only.
[[nodiscard]] core::Result<DemoBag> makeDemoBag(const assets::VirtualFileSystem& files, int slots);
// The technique editor on the first species with four techniques learned and one equipped; none
// when the tables are missing.
[[nodiscard]] std::optional<DemoTechniques>
makeDemoTechniques(const assets::VirtualFileSystem& files, const screens::PartnerStatusView& status,
                   PartnerPortrait& portrait, ui::Ui& ui);

} // namespace dwe::app
