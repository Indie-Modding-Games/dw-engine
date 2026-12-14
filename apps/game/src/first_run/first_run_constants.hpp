#pragma once

#include <RhiDevice.hpp>

#include <imgui.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "cjk_font.hpp"

namespace dwe::app::first_run {

// The game pack's tables the screen reads: its texts, and each language's own name.
inline constexpr std::string_view GamePack = "game";
inline constexpr std::string_view TextTable = "first_run";
inline constexpr std::string_view LanguageTable = "language";
inline constexpr std::string_view LanguageNameKey = "language.name";
inline constexpr std::string_view TextTableFileTemplate = "{}/{}/{}.yaml";
inline constexpr std::string_view LanguageTableSuffixTemplate = "/{}.yaml";
inline constexpr std::string_view TextKeyTemplate = "{}.{}";
inline constexpr std::string_view SentencesTemplate = "{} {}";

inline constexpr std::string_view FontFile = "ui/fonts/noto_sans_regular.ttf";
inline constexpr std::array CjkFonts{
    CjkFont{.language = "zh_hant", .file = "ui/fonts/cjk/noto_sans_cjk_tc.otf"},
    CjkFont{.language = "zh", .file = "ui/fonts/cjk/noto_sans_cjk_sc.otf"},
    CjkFont{.language = "ja", .file = "ui/fonts/cjk/noto_sans_cjk_jp.otf"},
    CjkFont{.language = "ko", .file = "ui/fonts/cjk/noto_sans_cjk_kr.otf"},
};

// Sizes at a window of ReferenceHeight pixels; a smaller one never scales below MinimumScale.
inline constexpr float TextSize = 20.0F;
inline constexpr float TitleSize = 32.0F;
inline constexpr float ReferenceHeight = 720.0F;
inline constexpr float MinimumScale = 0.75F;
inline constexpr float PanelWidth = 0.78F;
inline constexpr float PanelHeight = 0.82F;
inline constexpr float PanelCentre = 0.5F;
inline constexpr float FooterRows = 2.0F;
inline constexpr int LanguageColumns = 3;
inline constexpr float LanguageComboEms = 10.0F;
inline constexpr float DragScrollEms = 0.6F;
inline constexpr float BrowseButtonPaddings = 4.0F;
// ImGui's widths: a negative one fills the rest of the line.
inline constexpr float FillWidth = -1.0F;
inline constexpr float AutoHeight = 0.0F;
// A negative fraction draws ImGui's progress bar as running with no known end.
inline constexpr float IndeterminateProgressRate = -1.0F;
inline constexpr float WholePercent = 100.0F;

inline constexpr ImVec4 ProblemTextColor{1.0F, 0.45F, 0.4F, 1.0F};
inline constexpr rhi::ClearColor BackgroundColor{
    .red = 0.05F, .green = 0.06F, .blue = 0.09F, .alpha = 1.0F};

// The descriptors ImGui's Vulkan backend may use: its font atlas and nothing else.
inline constexpr std::uint32_t TextureDescriptors = 8;
inline constexpr std::uint32_t MinimumSwapchainImages = 2;
inline constexpr std::chrono::milliseconds NoFrameWait{50};

inline constexpr std::size_t PathCapacity = 4096;
inline constexpr const char* ImageFilterPattern = "cue;bin;iso";
inline constexpr const char* AnyFilePattern = "*";
inline constexpr std::string_view FileUrlScheme = "file://";
inline constexpr std::string_view HomePrefix = "~/";
inline constexpr std::string_view LeadingPathNoise = " '\"";
inline constexpr std::string_view TrailingPathNoise = " '\"\n\r";

inline constexpr const char* PanelId = "first-run";
inline constexpr const char* LanguageTableId = "languages";
inline constexpr const char* ImagePathId = "##image";
inline constexpr const char* LanguageComboId = "##language";

} // namespace dwe::app::first_run
