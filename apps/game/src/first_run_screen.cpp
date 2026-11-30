#include "first_run_screen.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/assets/text_table.hpp>
#include <dwe/content/dev_disc.hpp>
#include <dwe/content/disc_install.hpp>
#include <dwe/content/user_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/localization/catalog.hpp>
#include <dwe/platform/locale.hpp>
#include <dwe/platform/process.hpp>

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cfloat>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "android_bridge.hpp"
#include "touch_scroll.hpp"
#include "touch_scroll_imgui.hpp"
#include "content_check.hpp"
#include "custom_images.hpp"
#include "file_log.hpp"
#include "language.hpp"
#include "launcher_screen.hpp"
#include "pad_test.hpp"
#include "saves.hpp"
#include "saves_backup.hpp"
#include "user_settings.hpp"

namespace dwe::app {
namespace {

// The table of the screen's texts, and the one with each language's own name (its key `name`). The
// screen offers every language of the game pack that has the second table; its texts a language
// lacks show in English.
constexpr std::string_view TextTable = "first_run";
constexpr std::string_view LanguageTable = "language";
constexpr std::string_view LanguageNameKey = "language.name";
// The font of the screen, from the game pack, and its sizes at a 720-pixel-high window.
// The team's game pack and the files of it the screen reads (content::readTeamPackFile).
constexpr std::string_view GamePack = "game";
constexpr std::string_view FontFile = "ui/fonts/noto_sans_regular.ttf";
struct CjkFont {
  std::string_view language;
  std::string_view file;
};
constexpr std::array CjkFonts{
    CjkFont{.language = "zh", .file = "ui/fonts/cjk/noto_sans_cjk_sc.otf"},
    CjkFont{.language = "ja", .file = "ui/fonts/cjk/noto_sans_cjk_jp.otf"},
    CjkFont{.language = "ko", .file = "ui/fonts/cjk/noto_sans_cjk_kr.otf"},
};
constexpr float TextSize = 20.0F;
constexpr int LanguageColumns = 3;
constexpr float LanguageComboEms = 10.0F;
constexpr float TitleSize = 32.0F;
constexpr float ReferenceHeight = 720.0F;
// The panel's share of the window.
constexpr float PanelWidth = 0.78F;
constexpr float PanelHeight = 0.82F;
// The descriptors ImGui's Vulkan backend may use: its font atlas and nothing else.
constexpr std::uint32_t TextureDescriptors = 8;
constexpr std::size_t PathCapacity = 4096;

void checkVulkan(VkResult result) {
  if (result != VK_SUCCESS) {
    core::logError("first run: Vulkan error {}", static_cast<int>(result));
  }
}

// A table of texts of one language, read from the team's game pack; empty (logged) when missing.
assets::TextTable readTable(std::string_view language, std::string_view name) {
  const std::string file = std::format("{}/{}/{}.yaml", assets::EngineTextFolder, language, name);
  const auto bytes = content::readTeamPackFile(content::teamPacksFolder(), GamePack, file);
  if (!bytes) {
    core::logWarning("first run: {}: {}", file, bytes.error().message);
    return {};
  }
  auto table = assets::parseTextTable(
      {.kind = assets::TextTableKind::Engine,
       .language = std::string{language},
       .name = std::string{name}},
      std::string_view{reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  if (!table) {
    core::logWarning("first run: {}: {}", file, table.error().message);
    return {};
  }
  return std::move(*table);
}

// A language the screen offers: its code and its name in itself.
struct LanguageChoice {
  std::string code;
  std::string name;
};

std::vector<LanguageChoice> languageChoices() {
  std::set<std::string> codes{std::string{assets::ReferenceLanguage}};
  const auto files =
      content::listTeamPackFiles(content::teamPacksFolder(), GamePack, assets::EngineTextFolder);
  if (!files) {
    core::logWarning("first run: {}", files.error().message);
  } else {
    const std::string table = std::format("/{}.yaml", LanguageTable);
    for (const std::string& file : *files) {
      const std::size_t slash = file.find('/');
      if (slash != std::string::npos && file.substr(slash) == table) {
        codes.insert(file.substr(0, slash));
      }
    }
  }
  std::vector<LanguageChoice> choices;
  for (const std::string& code : codes) {
    const assets::TextTable names = readTable(code, LanguageTable);
    const auto found = names.find(LanguageNameKey);
    choices.push_back({.code = code, .name = found != names.end() ? found->second : code});
  }
  return choices;
}

// The texts of one language, read from the team's game pack; a missing one shows as its key.
class Texts {
public:
  void load(std::string_view language) {
    language_ = language;
    texts_ = readTable(language, TextTable);
    if (language != assets::ReferenceLanguage) {
      fallback_ = readTable(assets::ReferenceLanguage, TextTable);
    } else {
      fallback_ = texts_;
    }
  }

  [[nodiscard]] const std::string& language() const { return language_; }

  [[nodiscard]] std::string
  operator()(std::string_view key,
             std::span<const localization::TextArgument> arguments = {}) const {
    const std::string full = std::format("{}.{}", TextTable, key);
    for (const assets::TextTable* table : {&texts_, &fallback_}) {
      if (const auto found = table->find(full); found != table->end()) {
        return localization::formatText(found->second, arguments,
                                        table == &texts_ ? std::string_view{language_}
                                                         : assets::ReferenceLanguage);
      }
    }
    return full;
  }

private:
  std::string language_;
  assets::TextTable texts_;
  assets::TextTable fallback_;
};

// The file the system's file dialog picked. The dialog may answer on another thread, and after
// the screen is gone, so it lives as long as the program.
struct PickedFile {
  std::mutex mutex;
  std::optional<std::string> path;
  bool open = false;
};

PickedFile& pickedFile() {
  static PickedFile picked;
  return picked;
}

void SDLCALL onFilePicked(void* /*userdata*/, const char* const* files, int /*filter*/) {
  PickedFile& picked = pickedFile();
  const std::scoped_lock lock{picked.mutex};
  picked.open = false;
  if (files != nullptr && files[0] != nullptr) {
    picked.path = files[0];
  }
}

// `imageFilter` names the disc images in the dialog's list of file kinds, in the player's language.
void openFileDialog(platform::Window& window, const std::string& imageFilter) {
  // The dialog reads the filters until it calls back: they live as long as the program, and change
  // only while no dialog is open.
  static std::string filterName;
  static std::array<SDL_DialogFileFilter, 2> filters{
      SDL_DialogFileFilter{.name = "", .pattern = "cue;bin;iso"},
      SDL_DialogFileFilter{.name = "*", .pattern = "*"}};
  {
    PickedFile& picked = pickedFile();
    const std::scoped_lock lock{picked.mutex};
    if (picked.open) {
      return;
    }
    picked.open = true;
  }
  filterName = imageFilter;
  filters.front().name = filterName.c_str();
  const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME);
  SDL_ShowOpenFileDialog(onFilePicked, nullptr, window.sdlWindow(), filters.data(),
                         static_cast<int>(filters.size()), home, false);
}

std::optional<std::string> takePickedFile() {
  PickedFile& picked = pickedFile();
  const std::scoped_lock lock{picked.mutex};
  return std::exchange(picked.path, std::nullopt);
}

void addCjkFonts(ImGuiIO& io, std::string_view language) {
  std::array order = CjkFonts;
  std::ranges::stable_partition(
      order, [&](const CjkFont& font) { return language.starts_with(font.language); });
  ImFontConfig merge;
  merge.MergeMode = true;
  for (const CjkFont& cjk : order) {
    const auto font = content::readTeamPackFile(content::teamPacksFolder(), GamePack, cjk.file);
    if (!font) {
      core::logWarning("first run: no {} ({})", cjk.file, font.error().message);
      continue;
    }
    void* bytes = IM_ALLOC(font->size());
    std::memcpy(bytes, font->data(), font->size());
    io.Fonts->AddFontFromMemoryTTF(bytes, static_cast<int>(font->size()), TextSize, &merge);
  }
}

// Sets ImGui up on the game's window and device, and takes it down again.
class ImGuiSession {
public:
  static core::Result<std::unique_ptr<ImGuiSession>>
  create(platform::Window& window, rhi::Device& device, std::string_view language) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr;
    ImGui::StyleColorsDark();
    // ImGui keeps the font's bytes and frees them with the atlas.
    if (const auto font = content::readTeamPackFile(content::teamPacksFolder(), GamePack, FontFile);
        font) {
      void* bytes = IM_ALLOC(font->size());
      std::memcpy(bytes, font->data(), font->size());
      io.Fonts->AddFontFromMemoryTTF(bytes, static_cast<int>(font->size()), TextSize);
      addCjkFonts(io, language);
    } else {
      core::logWarning("first run: no font ({}), using ImGui's own", font.error().message);
    }
    if (!ImGui_ImplSDL3_InitForVulkan(window.sdlWindow())) {
      ImGui::DestroyContext();
      return core::fail("could not start the first start screen's SDL backend");
    }
    const rhi::NativeHandles handles = device.nativeHandles();
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = handles.apiVersion;
    info.Instance = handles.instance;
    info.PhysicalDevice = handles.physicalDevice;
    info.Device = handles.device;
    info.QueueFamily = handles.queueFamily;
    info.Queue = handles.queue;
    info.DescriptorPoolSize = TextureDescriptors;
    info.MinImageCount = 2;
    info.ImageCount = std::max(handles.imageCount, info.MinImageCount);
    info.UseDynamicRendering = true;
    info.PipelineInfoMain.PipelineRenderingCreateInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO_KHR;
    info.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
    info.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats =
        &handles.swapchainFormat;
    info.CheckVkResultFn = checkVulkan;
    if (!ImGui_ImplVulkan_Init(&info)) {
      ImGui_ImplSDL3_Shutdown();
      ImGui::DestroyContext();
      return core::fail("could not start the first start screen's Vulkan backend");
    }
    return std::unique_ptr<ImGuiSession>{new ImGuiSession{device}};
  }

  ImGuiSession(const ImGuiSession&) = delete;
  ImGuiSession& operator=(const ImGuiSession&) = delete;
  ImGuiSession(ImGuiSession&&) = delete;
  ImGuiSession& operator=(ImGuiSession&&) = delete;
  ~ImGuiSession() {
    device_->waitIdle();
    ImGui_ImplVulkan_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
  }

private:
  explicit ImGuiSession(rhi::Device& device) : device_{&device} {}

  rhi::Device* device_;
};

// The message of a failed install, in the player's language.
std::string problemText(const Texts& tr, const content::DiscInstall& install) {
  const std::string& detail = install.detail();
  switch (install.problem()) {
  case content::InstallProblem::MissingFile: {
    const std::array arguments{localization::TextArgument{.name = "file", .value = detail}};
    return tr("error.missing_file", arguments);
  }
  case content::InstallProblem::CannotRead:
    // A CUE sheet picked on Android: the picker gives one file, so the .bin is what to choose.
    if (detail.find("choose its .bin") != std::string::npos) {
      return tr("error.cue_needs_bin");
    }
    return std::format("{} {}", tr("error.cannot_read"), tr("error.details_logged"));
  case content::InstallProblem::NotTheGame:
    return tr("error.not_the_game");
  case content::InstallProblem::OtherRegion: {
    // dwx identify names the release (eu, jp, jp_rev1); the player reads which one it is.
    const std::string key = std::format("region.{}", detail);
    std::string region = tr(key);
    if (region == std::format("{}.{}", TextTable, key)) {
      region = tr("region.other");
    }
    const std::array arguments{localization::TextArgument{.name = "region", .value = region}};
    return tr("error.other_region", arguments);
  }
  case content::InstallProblem::ExtractFailed:
    return std::format("{} {}", tr("error.extract_failed"), tr("error.details_logged"));
  case content::InstallProblem::NoTool:
    return std::format("{} {}", tr("error.no_tool"), tr("error.details_logged"));
  case content::InstallProblem::None:
    break;
  }
  return {};
}

// The path as typed or dropped: without surrounding spaces or the quotes a file manager adds when a
// path is pasted, and with a leading ~ as the home folder.
std::filesystem::path typedPath(std::string_view text) {
  while (!text.empty() && (text.front() == ' ' || text.front() == '\'' || text.front() == '"')) {
    text.remove_prefix(1);
  }
  while (!text.empty() && (text.back() == ' ' || text.back() == '\'' || text.back() == '"' ||
                           text.back() == '\n' || text.back() == '\r')) {
    text.remove_suffix(1);
  }
  if (text.starts_with("file://")) {
    text.remove_prefix(std::string_view{"file://"}.size());
  }
  if (text.starts_with("~/")) {
    if (const char* home = SDL_GetUserFolder(SDL_FOLDER_HOME); home != nullptr) {
      return std::filesystem::path{std::u8string{reinterpret_cast<const char8_t*>(home)}} /
             std::filesystem::path{std::u8string{text.begin() + 2, text.end()}};
    }
  }
  return std::filesystem::path{std::u8string{text.begin(), text.end()}};
}

// What the Android look of the disc screen (Instalar.dc.html) reads and answers; drawn by
// drawAndroidInstall below, with the launcher's pieces. Only the presentation: the install itself
// stays in runFirstRun.
struct AndroidInstall {
  const Texts& tr;
  bool update;
  bool working;
  bool identifying;
  int percent;
  std::string step;
  std::string problem;
  std::string imagePath;
  std::uintmax_t freeBytes;
  std::optional<platform::GamepadFamily> pad;
  bool& focusFirst;
  bool start = false;
  bool leave = false;
  bool cancel = false;
  bool choose = false;
};
void drawAndroidInstall(platform::Window& window, AndroidInstall& view);
std::uintmax_t freeSpace(std::filesystem::path folder);

} // namespace

bool needsFirstRun(const Options& options) {
  if (options.contentGiven || options.devAssets || options.autotest || options.control) {
    return false;
  }
  if (!content::hasBasePack(options.content)) {
    return true;
  }
  // Only the content the first start installed has a record: a ./content of dwx extract does not.
  const auto userData =
      platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
  if (!userData) {
    return false;
  }
  std::error_code error;
  const bool installed = std::filesystem::equivalent(
      options.content, *userData / content::InstalledContentFolderName, error);
  if (installed && content::installIsOutdated(options.content)) {
    core::logInfo("first run: the installed content is of another extractor version; reading the "
                  "disc again");
    return true;
  }
  return false;
}

core::Result<std::optional<std::filesystem::path>>
runFirstRun(platform::Platform& platform, platform::Window& window, rhi::Device& device,
            const std::optional<std::string>& language) {
  auto userData =
      platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
  // The player's language: --lang, the saved one, or the system's, as the game picks it.
  const std::optional<std::filesystem::path> settingsFile = userSettingsFile();
  UserSettings settings = settingsFile ? loadUserSettings(*settingsFile) : UserSettings{};
  const std::vector<LanguageChoice> choices = languageChoices();
  std::vector<std::string> available;
  for (const LanguageChoice& choice : choices) {
    available.push_back(choice.code);
  }
  const std::string firstLanguage =
      startLanguage(available, language, settings.language, platform::systemLanguage())
          .value_or(std::string{assets::ReferenceLanguage});

  auto session = ImGuiSession::create(window, device, firstLanguage);
  if (!session) {
    return std::unexpected{session.error()};
  }
  Texts tr;
  tr.load(firstLanguage);

  std::optional<std::filesystem::path> dwx;
  std::string noTool;
  if (const auto folder = platform::executableFolder(); folder) {
    if (auto found = content::findDwx(content::dwxCandidates(*folder)); found) {
      dwx = std::move(*found);
    } else {
      noTool = found.error().message;
    }
  } else {
    noTool = folder.error().message;
  }

  std::array<char, PathCapacity> path{};
  // A game of another extractor version than the installed content's reads the same disc again: the
  // screen says why and fills in the image the record names.
  const bool update =
      userData && content::installIsOutdated(*userData / content::InstalledContentFolderName);
  const std::optional<content::InstallRecord> record =
      update ? content::readInstallRecord(*userData / content::InstalledContentFolderName)
             : std::nullopt;
  std::optional<content::DiscInstall> install;
  // The very first start, before any language was chosen (none saved, no --lang): the screen asks
  // for the language first, with the system's one under the cursor.
  // (Android has its language in the launcher's settings and goes by the system's until then.)
  bool choosingLanguage =
      !LauncherPlatform && !language && !settings.language && choices.size() > 1;
  bool focusLanguage = true;
  const auto chooseLanguage = [&](std::string_view code) {
    tr.load(code);
    settings.language = std::string{code};
    if (settingsFile) {
      saveUserSettings(*settingsFile, settings);
    }
  };
  bool focusPath = true;
  std::optional<platform::GamepadFamily> pad;
  const std::uintmax_t freeBytes = userData ? freeSpace(*userData) : 0;
  std::vector<platform::Event> events;
  const auto begin = [&] {
    const std::filesystem::path image = typedPath(path.data());
    if (!userData) {
      install =
          content::DiscInstall::failed(content::InstallProblem::NoTool, userData.error().message);
    } else if (!dwx) {
      install = content::DiscInstall::failed(content::InstallProblem::NoTool, noTool);
    } else if (const auto staged =
                   content::stagePickedImage(image, *userData / content::StagedImagesFolderName);
               !staged) {
      install = content::DiscInstall::failed(content::InstallProblem::CannotRead,
                                             staged.error().message);
    } else {
      install = content::DiscInstall::start(*staged, *userData, *dwx);
    }
  };
  const auto setPath = [&](std::string_view text) {
    const std::size_t size = std::min(text.size(), path.size() - 1);
    std::ranges::copy(text.substr(0, size), path.begin());
    path.at(size) = '\0';
  };
  if (record && !record->image.empty()) {
    setPath(assets::pathText(record->image));
  }

  for (;;) {
    events.clear();
    bool quit = false;
    platform.pollEvents(events, [&](const SDL_Event& raw) {
      ImGui_ImplSDL3_ProcessEvent(&raw);
      if (raw.type == SDL_EVENT_DROP_FILE && raw.drop.data != nullptr) {
        setPath(raw.drop.data);
      }
    });
    quit = std::ranges::any_of(events, [](const platform::Event& event) {
      return std::holds_alternative<platform::QuitRequested>(event);
    });
    for (const platform::Event& event : events) {
      if (const auto* connected = std::get_if<platform::GamepadConnected>(&event)) {
        pad = connected->family;
      } else if (std::holds_alternative<platform::GamepadDisconnected>(event)) {
        pad.reset();
      }
    }
    if (const auto picked = takePickedFile()) {
      setPath(*picked);
      // A new image answers the old failure.
      if (install && install->stage() == content::DiscInstall::Stage::Failed) {
        install.reset();
      }
    }
    const bool working = install && (install->stage() == content::DiscInstall::Stage::Identifying ||
                                     install->stage() == content::DiscInstall::Stage::Extracting);
    if (quit) {
      // Leaving stops a running install and removes what it wrote (DiscInstall's destructor).
      return std::optional<std::filesystem::path>{};
    }
    if (install) {
      install->update();
      if (install->stage() == content::DiscInstall::Stage::Finished) {
        return std::optional{install->contentFolder()};
      }
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    // Android has the launcher's look for the disc screen; the language step and the desktop keep
    // the original panel.
    const bool androidLook = LauncherPlatform && !choosingLanguage;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float scale = std::max(0.75F, viewport->Size.y / ReferenceHeight);
    ImGui::GetStyle().FontScaleMain = scale;
    ImGui::SetNextWindowPos(
        {viewport->Pos.x + viewport->Size.x * 0.5F, viewport->Pos.y + viewport->Size.y * 0.5F},
        ImGuiCond_Always, {0.5F, 0.5F});
    ImGui::SetNextWindowSize({viewport->Size.x * PanelWidth, viewport->Size.y * PanelHeight},
                             ImGuiCond_Always);
    if (!androidLook) {
      ImGui::Begin("first-run", nullptr,
                   ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                       ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse |
                       ImGuiWindowFlags_NoSavedSettings);
    }
    bool start = false;
    bool leave = false;
    if (androidLook) {
      AndroidInstall view{
          .tr = tr,
          .update = update,
          .working = working,
          .identifying = install && install->stage() == content::DiscInstall::Stage::Identifying,
          .percent = install ? install->percent() : 0,
          .step = install ? install->step() : std::string{},
          .problem = install && install->stage() == content::DiscInstall::Stage::Failed &&
                             install->problem() != content::InstallProblem::None
                         ? problemText(tr, *install)
                         : std::string{},
          .imagePath = path.data(),
          .freeBytes = freeBytes,
          .pad = pad,
          .focusFirst = focusPath};
      drawAndroidInstall(window, view);
      start = view.start && !working;
      leave = view.leave && !working;
      if (view.choose && !working) {
        openFileDialog(window, tr("image_filter"));
      }
      if (view.cancel && working) {
        install->cancel();
        install.reset();
        focusPath = true;
      }
    } else if (choosingLanguage) {
      // The first start's language step: one button per language, in its own name.
      ImGui::PushFont(nullptr, TitleSize);
      ImGui::TextUnformatted(tr("language_title").c_str());
      ImGui::PopFont();
      ImGui::Separator();
      ImGui::Spacing();
      ImGui::TextWrapped("%s", tr("language_intro").c_str());
      ImGui::Spacing();
      if (ImGui::BeginTable("languages", LanguageColumns)) {
        for (const LanguageChoice& choice : choices) {
          ImGui::TableNextColumn();
          if (focusLanguage && choice.code == tr.language()) {
            ImGui::SetKeyboardFocusHere();
            focusLanguage = false;
          }
          if (ImGui::Button(choice.name.c_str(), {-1.0F, 0.0F})) {
            chooseLanguage(choice.code);
            choosingLanguage = false;
            focusPath = true;
          }
        }
        ImGui::EndTable();
      }
      ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetFrameHeightWithSpacing() * 2.0F);
      ImGui::Separator();
      ImGui::TextDisabled("%s", tr("language_keys").c_str());
    } else {
      ImGui::PushFont(nullptr, TitleSize);
      ImGui::TextUnformatted(tr(update ? "update_title" : "title").c_str());
      ImGui::PopFont();
      ImGui::Separator();
      ImGui::Spacing();
      ImGui::TextWrapped("%s", tr(update ? "update_intro" : "intro").c_str());
      ImGui::Spacing();
      ImGui::TextWrapped("%s", tr("space").c_str());
      if (userData) {
        const std::array arguments{localization::TextArgument{
            .name = "folder",
            .value = assets::pathText(*userData / content::InstalledContentFolderName)}};
        ImGui::TextWrapped("%s", tr("destination", arguments).c_str());
      }
      ImGui::Spacing();
      ImGui::Separator();
      ImGui::Spacing();

      ImGui::BeginDisabled(working);
      ImGui::TextUnformatted(tr("image_label").c_str());
      const float browseWidth =
          ImGui::CalcTextSize(tr("browse").c_str()).x + ImGui::GetStyle().FramePadding.x * 4.0F;
      ImGui::SetNextItemWidth(-browseWidth - ImGui::GetStyle().ItemSpacing.x);
      if (std::exchange(focusPath, false)) {
        ImGui::SetKeyboardFocusHere();
      }
      const bool entered = ImGui::InputText("##image", path.data(), path.size(),
                                            ImGuiInputTextFlags_EnterReturnsTrue);
      ImGui::SameLine();
      if (ImGui::Button(tr("browse").c_str())) {
        openFileDialog(window, tr("image_filter"));
      }
      ImGui::TextDisabled("%s", tr("drop_hint").c_str());
      ImGui::Spacing();
      start = ImGui::Button(tr("install").c_str()) || entered;
      ImGui::SameLine();
      leave = ImGui::Button(tr("quit").c_str());
      ImGui::EndDisabled();
      if (working) {
        ImGui::SameLine();
        if (ImGui::Button(tr("cancel").c_str())) {
          install->cancel();
          install.reset();
          focusPath = true;
        }
      }

      ImGui::Spacing();
      if (install && install->stage() == content::DiscInstall::Stage::Identifying) {
        ImGui::TextUnformatted(tr("step.identify").c_str());
        ImGui::ProgressBar(-1.0F * static_cast<float>(ImGui::GetTime()), {-1.0F, 0.0F});
      } else if (install && install->stage() == content::DiscInstall::Stage::Extracting) {
        ImGui::TextUnformatted(tr(std::format("step.{}", install->step())).c_str());
        ImGui::ProgressBar(static_cast<float>(install->percent()) / 100.0F, {-1.0F, 0.0F});
      } else if (install && install->stage() == content::DiscInstall::Stage::Failed &&
                 install->problem() != content::InstallProblem::None) {
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4{1.0F, 0.45F, 0.4F, 1.0F});
        ImGui::TextWrapped("%s", problemText(tr, *install).c_str());
        ImGui::PopStyleColor();
      }

      // The language, at the bottom: the screen and the game that follows switch to it.
      ImGui::SetCursorPosY(ImGui::GetWindowHeight() - ImGui::GetFrameHeightWithSpacing() * 2.0F);
      ImGui::Separator();
      ImGui::TextDisabled("%s", tr("keys").c_str());
      const auto current = std::ranges::find(choices, tr.language(), &LanguageChoice::code);
      const float comboWidth = ImGui::GetFontSize() * LanguageComboEms;
      ImGui::SameLine();
      ImGui::SetCursorPosX(ImGui::GetWindowWidth() - comboWidth -
                           ImGui::GetStyle().WindowPadding.x);
      ImGui::SetNextItemWidth(comboWidth);
      if (ImGui::BeginCombo("##language", current != choices.end() ? current->name.c_str()
                                                                   : tr.language().c_str())) {
        for (const LanguageChoice& choice : choices) {
          const bool chosen = tr.language() == choice.code;
          if (ImGui::Selectable(choice.name.c_str(), chosen) && !chosen) {
            chooseLanguage(choice.code);
          }
        }
        touch::scrollByDragging(ImGui::GetFontSize() * 0.6F);
        ImGui::EndCombo();
      }
    }
    if (!androidLook) {
      ImGui::End();
    }
    ImGui::Render();

    if (start && !working) {
      begin();
    }
    if (leave || (!working && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                               (androidLook && (ImGui::IsKeyPressed(ImGuiKey_AppBack, false) ||
                                                ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,
                                                                    false)))))) {
      return std::optional<std::filesystem::path>{};
    }

    const auto frame = device.beginFrame();
    if (!frame) {
      platform.waitForEvents(std::chrono::milliseconds{50});
      continue;
    }
    if (androidLook) {
      device.beginRendering(*frame, {.red = 0.043F, .green = 0.055F, .blue = 0.063F, .alpha = 1.0F});
    } else {
      device.beginRendering(*frame, {.red = 0.05F, .green = 0.06F, .blue = 0.09F, .alpha = 1.0F});
    }
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frame->commands);
    device.endRendering(*frame);
    device.endFrame(*frame);
  }
}

// ---- The Android launcher (launcher_screen.hpp) ----
//
// The look follows the client's sketches (Main, Mando, Ajustes, Actualizaciones, Autoboot and
// FormatoDS): a side bar and a backdrop on the start screen, a section list beside the settings,
// a stacked arrangement on a tall window and pad hints in a footer only while a pad is connected.
// Everything is drawn with the window's draw list in dp (Android's density-independent pixel), the
// sketches' own unit; the touch targets are 48 dp or more.

namespace {

ImU32 colBackdrop = IM_COL32(11, 14, 16, 255);
ImU32 colTeal = IM_COL32(45, 212, 191, 255);
ImU32 colOnTeal = IM_COL32(4, 33, 29, 255);
ImU32 colText = IM_COL32(232, 238, 240, 255);
ImU32 colTextSoft = IM_COL32(184, 196, 201, 255);
ImU32 colMuted = IM_COL32(154, 168, 174, 255);
ImU32 colBorder = IM_COL32(38, 48, 54, 255);
ImU32 colBorderStrong = IM_COL32(58, 71, 77, 255);
ImU32 colPill = IM_COL32(27, 34, 38, 235);
ImU32 colSecondary = IM_COL32(27, 34, 38, 204);
ImU32 colRow = IM_COL32(20, 25, 28, 255);
ImU32 colNavSelected = IM_COL32(27, 42, 45, 255);
ImU32 colHeader = IM_COL32(16, 22, 26, 255);
ImU32 colNavPanel = IM_COL32(14, 19, 22, 255);
ImU32 colSidebar = IM_COL32(11, 14, 16, 219);
ImU32 colFooter = IM_COL32(8, 11, 13, 245);
ImU32 colTrackOff = IM_COL32(42, 53, 59, 255);
ImU32 colTealSoft = IM_COL32(45, 212, 191, 36);
ImU32 colTealFaint = IM_COL32(45, 212, 191, 18);
ImU32 colTealRing = IM_COL32(45, 212, 191, 46);
ImU32 colWhite = IM_COL32(255, 255, 255, 255);
ImU32 colDanger = IM_COL32(248, 113, 113, 255);

// The palette of the launcher: the normal one, or the high contrast one (pure white text, lighter
// borders and tracks), set at the start of every frame.
void applyPalette(bool highContrast) {
  colText = highContrast ? IM_COL32(255, 255, 255, 255) : IM_COL32(232, 238, 240, 255);
  colTextSoft = highContrast ? IM_COL32(240, 244, 246, 255) : IM_COL32(184, 196, 201, 255);
  colMuted = highContrast ? IM_COL32(208, 217, 221, 255) : IM_COL32(154, 168, 174, 255);
  colBorder = highContrast ? IM_COL32(128, 143, 150, 255) : IM_COL32(38, 48, 54, 255);
  colBorderStrong = highContrast ? IM_COL32(190, 202, 208, 255) : IM_COL32(58, 71, 77, 255);
  colPill = highContrast ? IM_COL32(36, 44, 49, 255) : IM_COL32(27, 34, 38, 235);
  colSecondary = highContrast ? IM_COL32(36, 44, 49, 255) : IM_COL32(27, 34, 38, 204);
  colRow = highContrast ? IM_COL32(8, 11, 13, 255) : IM_COL32(20, 25, 28, 255);
  colNavSelected = highContrast ? IM_COL32(22, 62, 60, 255) : IM_COL32(27, 42, 45, 255);
  colTrackOff = highContrast ? IM_COL32(104, 118, 124, 255) : IM_COL32(42, 53, 59, 255);
  colDanger = highContrast ? IM_COL32(255, 150, 150, 255) : IM_COL32(248, 113, 113, 255);
}

constexpr float TextPerDp = 0.8F;
constexpr float SidebarDp = 88.0F;
constexpr float FooterDp = 52.0F;
constexpr float HeaderDp = 56.0F;
constexpr float SettingsNavDp = 210.0F;
constexpr float HingeDp = 38.0F;
constexpr int SectionCount = 6;
constexpr float Pi = 3.14159265358979F;

enum class LauncherChoice { Play, Install, Quit };
enum class LauncherPage { Home, Settings, AutoStart };
enum class Icon { None, Play, Home, Gear, Back, Check };
enum class Look { Primary, Secondary, Outline, Danger, Ghost, Nav, NavSelected, Tile, Round };

// The pixels in a dp: the system's display scale, 1 when it gives none.
float pixelsPerDp(platform::Window& window) {
  const float scale = SDL_GetWindowDisplayScale(window.sdlWindow());
  return scale > 0.0F ? std::clamp(scale, 0.75F, 4.0F) : 1.0F;
}

// One frame's geometry: the window's corner and size in pixels, the dp, and whether a pad is on.
struct Frame {
  ImVec2 origin;
  ImVec2 size;
  float unit;
  bool pad;
  bool navVisible;
  // The player's text size (launcher_screen.hpp textSizeFactor): scales the text, not the layout.
  float text = 1.0F;

  [[nodiscard]] float d(float dp) const { return dp * unit; }
  [[nodiscard]] float widthDp() const { return size.x / unit; }
  [[nodiscard]] float heightDp() const { return size.y / unit; }
  // A point of the window given in dp.
  [[nodiscard]] ImVec2 at(float xDp, float yDp) const {
    return {origin.x + xDp * unit, origin.y + yDp * unit};
  }
};

ImDrawList& drawList() { return *ImGui::GetWindowDrawList(); }

ImVec2 measure(const Frame& f, float dp, const std::string& text, float wrapDp = 0.0F) {
  return ImGui::GetFont()->CalcTextSizeA(dp * f.unit * f.text, FLT_MAX, wrapDp > 0.0F ? f.d(wrapDp) : 0.0F,
                                         text.c_str());
}

void drawText(const Frame& f, ImVec2 pos, float dp, ImU32 color, const std::string& text,
              float wrapDp = 0.0F) {
  drawList().AddText(ImGui::GetFont(), dp * f.unit * f.text, pos, color, text.c_str(), nullptr,
                     wrapDp > 0.0F ? f.d(wrapDp) : 0.0F);
}

// Text centred on a point.
void drawTextCentered(const Frame& f, ImVec2 center, float dp, ImU32 color,
                      const std::string& text) {
  const ImVec2 size = measure(f, dp, text);
  drawText(f, {center.x - size.x * 0.5F, center.y - size.y * 0.5F}, dp, color, text);
}

// A radial gradient over an ellipse: `inner` at the centre, `middle` at `stop` of the radius and
// `outer` at the edge (CSS radial-gradient(rx ry at centre, ...)).
void radialGradient(ImDrawList& list, ImVec2 center, ImVec2 radii, ImU32 inner, ImU32 middle,
                    float stop, ImU32 outer) {
  constexpr int Segments = 48;
  list.PrimReserve(Segments * 9, 1 + Segments * 2);
  const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
  const auto base = static_cast<ImDrawIdx>(list._VtxCurrentIdx);
  list.PrimWriteVtx(center, uv, inner);
  for (int ring = 1; ring <= 2; ++ring) {
    const float scale = ring == 1 ? stop : 1.0F;
    for (int i = 0; i < Segments; ++i) {
      const float angle = 2.0F * Pi * static_cast<float>(i) / static_cast<float>(Segments);
      list.PrimWriteVtx({center.x + std::cos(angle) * radii.x * scale,
                         center.y + std::sin(angle) * radii.y * scale},
                        uv, ring == 1 ? middle : outer);
    }
  }
  const auto index = [&](int ring, int i) {
    return static_cast<ImDrawIdx>(base + 1 + (ring - 1) * Segments + i % Segments);
  };
  for (int i = 0; i < Segments; ++i) {
    list.PrimWriteIdx(base);
    list.PrimWriteIdx(index(1, i));
    list.PrimWriteIdx(index(1, i + 1));
    list.PrimWriteIdx(index(1, i));
    list.PrimWriteIdx(index(2, i));
    list.PrimWriteIdx(index(2, i + 1));
    list.PrimWriteIdx(index(1, i));
    list.PrimWriteIdx(index(2, i + 1));
    list.PrimWriteIdx(index(1, i + 1));
  }
}

// The sketches' backdrop: a teal glow in the upper right (or top centre) over the near black, a
// ring and a soft disc, and (on the start screen) a dark fade from the left under the text.
void drawBackdrop(const Frame& f, float glowX, float glowY, bool fadeFromLeft, bool centred) {
  ImDrawList& list = drawList();
  const ImVec2 end{f.origin.x + f.size.x, f.origin.y + f.size.y};
  list.AddRectFilled(f.origin, end, colBackdrop);
  radialGradient(list, f.at(f.widthDp() * glowX, f.heightDp() * glowY),
                 {f.size.x * (centred ? 0.8F : 0.9F), f.size.y * (centred ? 1.1F : 1.2F)},
                 IM_COL32(31, 85, 96, 255), IM_COL32(16, 38, 43, 255), 0.48F, colBackdrop);
  if (centred) {
    list.AddCircle(f.at(f.widthDp() * 0.5F, 140.0F), f.d(260.0F), IM_COL32(45, 212, 191, 36), 96,
                   f.d(2.0F));
    return;
  }
  list.AddCircle(f.at(f.widthDp() - 110.0F, 130.0F), f.d(170.0F), colTealRing, 96, f.d(2.0F));
  list.AddCircleFilled(f.at(f.widthDp() - 190.0F, 220.0F), f.d(100.0F), colTealFaint, 64);
  if (fadeFromLeft) {
    const float mid = f.origin.x + f.size.x * 0.45F;
    const ImU32 dark = IM_COL32(11, 14, 16, 242);
    const ImU32 half = IM_COL32(11, 14, 16, 179);
    const ImU32 none = IM_COL32(11, 14, 16, 0);
    list.AddRectFilledMultiColor(f.origin, {mid, end.y}, dark, half, half, dark);
    list.AddRectFilledMultiColor({mid, f.origin.y}, end, half, none, none, half);
  }
}

// The project's hexagon (apps/launcher/ui/art/app-icon.svg: a rounded square, the ring, the core
// and the small dot), drawn in the 1024-unit space of the artwork scaled to `size`.
void drawLogo(ImVec2 origin, float size) {
  ImDrawList& list = drawList();
  const float unit = size / 1024.0F;
  const auto at = [&](float x, float y) {
    return ImVec2{origin.x + x * unit, origin.y + y * unit};
  };
  list.AddRectFilled(at(40, 40), at(984, 984), IM_COL32(14, 44, 54, 255), 220.0F * unit);
  const std::array<ImVec2, 6> ring{at(512, 176), at(803, 344), at(803, 680),
                                   at(512, 848), at(221, 680), at(221, 344)};
  const ImU32 teal = IM_COL32(52, 224, 202, 255);
  list.AddPolyline(ring.data(), static_cast<int>(ring.size()), teal, 56.0F * unit,
                   ImDrawFlags_Closed);
  list.AddCircleFilled(at(512, 512), 150.0F * unit, teal, 48);
  list.AddCircleFilled(at(512, 512), 62.0F * unit, IM_COL32(8, 20, 32, 255), 32);
  list.AddCircleFilled(at(690, 300), 34.0F * unit, IM_COL32(167, 243, 208, 255), 24);
}

// A 24-unit glyph drawn centred on `center` at `size` pixels.
void drawIcon(Icon icon, ImVec2 center, float size, ImU32 color) {
  ImDrawList& list = drawList();
  const float k = size / 24.0F;
  const auto p = [&](float x, float y) {
    return ImVec2{center.x + (x - 12.0F) * k, center.y + (y - 12.0F) * k};
  };
  const float stroke = 2.0F * k;
  switch (icon) {
  case Icon::None:
    break;
  case Icon::Play: {
    const std::array<ImVec2, 3> tri{p(7, 4), p(20, 12), p(7, 20)};
    list.AddConvexPolyFilled(tri.data(), 3, color);
    break;
  }
  case Icon::Home: {
    const std::array<ImVec2, 3> roof{p(3, 11), p(12, 3), p(21, 11)};
    list.AddPolyline(roof.data(), 3, color, stroke, 0);
    const std::array<ImVec2, 4> walls{p(5, 10), p(5, 20), p(19, 20), p(19, 10)};
    list.AddPolyline(walls.data(), 4, color, stroke, 0);
    break;
  }
  case Icon::Gear: {
    list.AddCircle(p(12, 12), 3.0F * k, color, 24, stroke);
    list.AddCircle(p(12, 12), 7.0F * k, color, 32, stroke);
    for (int i = 0; i < 8; ++i) {
      const float angle = Pi * 0.25F * static_cast<float>(i);
      const ImVec2 a = p(12.0F + std::cos(angle) * 8.0F, 12.0F + std::sin(angle) * 8.0F);
      const ImVec2 b = p(12.0F + std::cos(angle) * 10.5F, 12.0F + std::sin(angle) * 10.5F);
      list.AddLine(a, b, color, stroke);
    }
    break;
  }
  case Icon::Back: {
    list.AddLine(p(19, 12), p(5, 12), color, stroke);
    const std::array<ImVec2, 3> head{p(12, 5), p(5, 12), p(12, 19)};
    list.AddPolyline(head.data(), 3, color, stroke, 0);
    break;
  }
  case Icon::Check: {
    const std::array<ImVec2, 3> tick{p(4, 12), p(9, 17), p(20, 6)};
    list.AddPolyline(tick.data(), 3, color, 2.4F * k, 0);
    break;
  }
  }
}

// What a button draws: its rectangle in pixels, look, icon and label.
struct ButtonSpec {
  ImVec2 min;
  ImVec2 max;
  Look look = Look::Secondary;
  Icon icon = Icon::None;
  float textDp = 16.0F;
  float iconDp = 20.0F;
  bool iconAboveLabel = false;
  bool leftAligned = false;
  bool hideLabel = false;
};

// A button of the launcher's look with a navigable, clickable area; true when it was pressed. The
// focus ring (white, around the button) shows only while a pad or keys drive the screen.
bool launcherButton(const Frame& f, const char* id, const ButtonSpec& spec,
                    const std::string& label) {
  ImGui::SetCursorScreenPos(spec.min);
  const ImVec2 size{spec.max.x - spec.min.x, spec.max.y - spec.min.y};
  const bool pressed = ImGui::InvisibleButton(id, size);
  const bool hovered = ImGui::IsItemHovered();
  const bool held = ImGui::IsItemActive();
  const bool focused = f.navVisible && ImGui::IsItemFocused();
  ImDrawList& list = drawList();
  const float radius = spec.look == Look::Nav || spec.look == Look::NavSelected
                           ? f.d(spec.iconAboveLabel ? 14.0F : 12.0F)
                       : spec.look == Look::Tile ? f.d(18.0F)
                                                 : size.y * 0.5F;
  ImU32 fill = 0;
  ImU32 border = 0;
  ImU32 content = colText;
  switch (spec.look) {
  case Look::Primary:
    fill = held ? IM_COL32(31, 168, 150, 255) : hovered ? IM_COL32(84, 226, 207, 255) : colTeal;
    content = colOnTeal;
    break;
  case Look::Secondary:
    fill = held ? IM_COL32(20, 26, 29, 230) : hovered ? IM_COL32(40, 50, 55, 230) : colSecondary;
    border = colBorderStrong;
    break;
  case Look::Outline:
    fill = held ? IM_COL32(45, 212, 191, 56) : colTealSoft;
    border = colTeal;
    content = colTeal;
    break;
  case Look::Danger:
    fill = held ? IM_COL32(248, 113, 113, 56) : hovered ? IM_COL32(248, 113, 113, 36) : 0;
    border = colDanger;
    content = colDanger;
    break;
  case Look::Ghost:
    fill = hovered || held ? IM_COL32(255, 255, 255, 14) : 0;
    content = colTeal;
    break;
  case Look::Nav:
    fill = hovered || held ? IM_COL32(255, 255, 255, 14) : 0;
    content = colTextSoft;
    break;
  case Look::NavSelected:
    fill = colNavSelected;
    content = colTeal;
    break;
  case Look::Tile:
    fill = held ? IM_COL32(14, 18, 20, 255) : hovered ? IM_COL32(28, 35, 39, 255) : colRow;
    border = colBorder;
    break;
  case Look::Round:
    fill = hovered || held ? IM_COL32(255, 255, 255, 18) : 0;
    break;
  }
  if ((fill >> IM_COL32_A_SHIFT) != 0) {
    list.AddRectFilled(spec.min, spec.max, fill, radius);
  }
  if (border != 0) {
    list.AddRect(spec.min, spec.max, border, radius, 0, f.d(1.0F));
  }
  const ImVec2 mid{(spec.min.x + spec.max.x) * 0.5F, (spec.min.y + spec.max.y) * 0.5F};
  const bool hasIcon = spec.icon != Icon::None;
  const ImVec2 labelSize = spec.hideLabel ? ImVec2{0.0F, 0.0F} : measure(f, spec.textDp, label);
  if (spec.iconAboveLabel && hasIcon) {
    const float gap = f.d(3.0F);
    const float total = f.d(spec.iconDp) + (spec.hideLabel ? 0.0F : gap + labelSize.y);
    const float top = mid.y - total * 0.5F;
    drawIcon(spec.icon, {mid.x, top + f.d(spec.iconDp) * 0.5F}, f.d(spec.iconDp), content);
    if (!spec.hideLabel) {
      drawText(f, {mid.x - labelSize.x * 0.5F, top + f.d(spec.iconDp) + gap}, spec.textDp, content,
               label);
    }
  } else {
    const float gap = hasIcon && !spec.hideLabel ? f.d(10.0F) : 0.0F;
    const float total = (hasIcon ? f.d(spec.iconDp) : 0.0F) + gap + labelSize.x;
    float x = spec.leftAligned ? spec.min.x + f.d(14.0F) : mid.x - total * 0.5F;
    if (hasIcon) {
      drawIcon(spec.icon, {x + f.d(spec.iconDp) * 0.5F, mid.y}, f.d(spec.iconDp), content);
      x += f.d(spec.iconDp) + gap;
    }
    if (!spec.hideLabel) {
      drawText(f, {x, mid.y - labelSize.y * 0.5F}, spec.textDp, content, label);
    }
  }
  if (focused) {
    const float grow = f.d(4.0F);
    list.AddRect({spec.min.x - grow, spec.min.y - grow}, {spec.max.x + grow, spec.max.y + grow},
                 colWhite, radius + grow, 0, f.d(3.0F));
  }
  return pressed;
}

// One part of a pill: its text and colour.
struct PillPart {
  std::string text;
  ImU32 color;
};

float pillWidth(const Frame& f, const std::vector<PillPart>& parts, Icon icon, float textDp) {
  float width = f.d(icon != Icon::None ? 12.0F + 16.0F + 6.0F + 14.0F : 14.0F * 2.0F);
  for (std::size_t i = 0; i < parts.size(); ++i) {
    width += measure(f, textDp, parts[i].text).x;
    if (i + 1 < parts.size()) {
      width += f.d(8.0F);
    }
  }
  return width;
}

// A status pill of the start screen (32 dp high); gives back its width in pixels.
float drawPill(const Frame& f, ImVec2 pos, const std::vector<PillPart>& parts, Icon icon,
               float textDp, ImU32 fill, ImU32 border) {
  const float width = pillWidth(f, parts, icon, textDp);
  const float height = f.d(32.0F);
  ImDrawList& list = drawList();
  list.AddRectFilled(pos, {pos.x + width, pos.y + height}, fill, height * 0.5F);
  list.AddRect(pos, {pos.x + width, pos.y + height}, border, height * 0.5F, 0, f.d(1.0F));
  float x = pos.x + f.d(icon != Icon::None ? 12.0F : 14.0F);
  if (icon != Icon::None) {
    drawIcon(icon, {x + f.d(8.0F), pos.y + height * 0.5F}, f.d(16.0F), colTeal);
    x += f.d(16.0F + 6.0F);
  }
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const ImVec2 size = measure(f, textDp, parts[i].text);
    drawText(f, {x, pos.y + (height - size.y) * 0.5F}, textDp, parts[i].color, parts[i].text);
    x += size.x + f.d(8.0F);
  }
  return width;
}

// A switch row's switch: a 60 x 48 dp target around a 48 x 28 dp track. True when pressed.
bool switchControl(const Frame& f, const char* id, ImVec2 rightCentre, bool value) {
  const ImVec2 min{rightCentre.x - f.d(60.0F), rightCentre.y - f.d(24.0F)};
  ImGui::SetCursorScreenPos(min);
  const bool pressed = ImGui::InvisibleButton(id, {f.d(60.0F), f.d(48.0F)});
  const bool focused = f.navVisible && ImGui::IsItemFocused();
  ImDrawList& list = drawList();
  const ImVec2 track{rightCentre.x - f.d(54.0F), rightCentre.y - f.d(14.0F)};
  const ImVec2 trackEnd{track.x + f.d(48.0F), track.y + f.d(28.0F)};
  list.AddRectFilled(track, trackEnd, value ? colTeal : colTrackOff, f.d(14.0F));
  const float knobX = value ? trackEnd.x - f.d(14.0F) : track.x + f.d(14.0F);
  list.AddCircleFilled({knobX, track.y + f.d(14.0F)}, f.d(11.0F), value ? colOnTeal : colTextSoft,
                       24);
  if (focused) {
    const float grow = f.d(4.0F);
    list.AddRect({track.x - grow, track.y - grow}, {trackEnd.x + grow, trackEnd.y + grow}, colWhite,
                 f.d(14.0F) + grow, 0, f.d(3.0F));
  }
  return pressed;
}

// A settings row (a rounded card with a title, a muted line under it and room on the right for a
// control `controlDp` wide), measured first so a long hint wraps and the card grows.
struct SettingsRow {
  ImVec2 min;
  ImVec2 max;
  ImVec2 controlRightCentre;
};

SettingsRow settingsRow(const Frame& f, const std::string& title, const std::string& hint,
                        float controlDp, float minHeightDp, ImU32 border) {
  const float width = ImGui::GetContentRegionAvail().x;
  const float widthDp = width / f.unit;
  const float textWidthDp =
      std::max(80.0F, widthDp - 32.0F - controlDp - (controlDp > 0.0F ? 12.0F : 0.0F));
  const ImVec2 titleSize = measure(f, 14.5F, title, textWidthDp);
  const ImVec2 hintSize = hint.empty() ? ImVec2{0, 0} : measure(f, 12.0F, hint, textWidthDp);
  const float textHeight = titleSize.y + (hint.empty() ? 0.0F : f.d(2.0F) + hintSize.y);
  const float height = std::max(f.d(minHeightDp), textHeight + f.d(24.0F));
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + width, min.y + height};
  ImDrawList& list = drawList();
  list.AddRectFilled(min, max, colRow, f.d(14.0F));
  list.AddRect(min, max, border, f.d(14.0F), 0, f.d(1.0F));
  const float top = min.y + (height - textHeight) * 0.5F;
  drawText(f, {min.x + f.d(16.0F), top}, 14.5F, colText, title, textWidthDp);
  if (!hint.empty()) {
    drawText(f, {min.x + f.d(16.0F), top + titleSize.y + f.d(2.0F)}, 12.0F, colMuted, hint,
             textWidthDp);
  }
  return {min, max, {max.x - f.d(16.0F), min.y + height * 0.5F}};
}

// A finger has to move this far (dp) before a touch is a drag and not a tap.
constexpr float DragThresholdDp = 8.0F;

// A slider of the launcher's look, drawn at the right of a row: a track, its filled part, a knob
// and the value text; the touch target is the whole width and at least 48 dp tall, so the finger
// can drag it from anywhere on it. Gives the new value (rounded to `step`) while it is dragged or
// when it is moved with the pad's left and right, nothing otherwise. A scroll area around it does
// not take its drag (touch_scroll_imgui.hpp).
std::optional<float> launcherSlider(const Frame& f, const char* id, ImVec2 rightCentre,
                                    float widthDp, float value, float lo, float hi, float step,
                                    const std::string& valueText) {
  const float width = f.d(widthDp);
  const float height = f.d(touch::MinTouchTargetDp);
  const ImVec2 min{rightCentre.x - width, rightCentre.y - height * 0.5F};
  const ImVec2 max{rightCentre.x, rightCentre.y + height * 0.5F};
  const float knobRadius = f.d(11.0F);
  const float left = min.x + knobRadius;
  const float right = max.x - knobRadius;
  bool held = false;
  std::optional<float> result = touch::sliderBehavior(id, min, max, left, right, lo, hi, step, &held);
  const bool focused = f.navVisible && ImGui::IsItemFocused();
  if (focused) {
    // The pad moves a focused slider by a step (a hundredth of the range when it is continuous).
    const float stride = step > 0.0F ? step : (hi - lo) * 0.01F;
    const int move = (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadRight, true) ? 1 : 0) -
                     (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadLeft, true) ? 1 : 0);
    if (move != 0) {
      result = std::clamp(value + static_cast<float>(move) * stride, lo, hi);
    }
  }
  const float shown = result.value_or(value);
  const float fraction = touch::sliderFraction(shown, lo, hi);
  const float knobX = left + (right - left) * fraction;
  ImDrawList& list = drawList();
  const float trackHalf = f.d(3.0F);
  list.AddRectFilled({left, rightCentre.y - trackHalf}, {right, rightCentre.y + trackHalf},
                     colTrackOff, trackHalf);
  list.AddRectFilled({left, rightCentre.y - trackHalf}, {knobX, rightCentre.y + trackHalf}, colTeal,
                     trackHalf);
  list.AddCircleFilled({knobX, rightCentre.y}, held ? knobRadius * 1.2F : knobRadius, colTeal, 24);
  if (!valueText.empty()) {
    const ImVec2 size = measure(f, 12.0F, valueText);
    drawText(f, {max.x - size.x, rightCentre.y - height * 0.5F - f.d(2.0F)}, 12.0F, colTextSoft,
             valueText);
  }
  if (focused) {
    const float grow = f.d(4.0F);
    list.AddRect({knobX - knobRadius - grow, rightCentre.y - knobRadius - grow},
                 {knobX + knobRadius + grow, rightCentre.y + knobRadius + grow}, colWhite,
                 knobRadius + grow, 0, f.d(3.0F));
  }
  return result;
}

// Moves the cursor under a row, with the gap between rows.
void endRow(const Frame& f, const SettingsRow& row, float gapDp = 10.0F) {
  ImGui::SetCursorScreenPos({row.min.x, row.max.y + f.d(gapDp)});
  ImGui::Dummy({1.0F, 1.0F});
}

// The style of the ImGui widgets the launcher still uses (the combos and their popups, the
// scrollbar), set every frame (the first start's screen runs in its own ImGui session, so nothing
// leaks into it).
void applyLauncherStyle(float unit, float text = 1.0F) {
  ImGuiStyle& style = ImGui::GetStyle();
  style.FontScaleMain = unit * TextPerDp * text;
  style.FramePadding = {unit * 16.0F, unit * 14.0F};
  style.ItemSpacing = {unit * 10.0F, unit * 10.0F};
  style.ScrollbarSize = unit * 6.0F;
  style.ScrollbarRounding = unit * 3.0F;
  const auto color = [](ImU32 value) { return ImGui::ColorConvertU32ToFloat4(value); };
  style.Colors[ImGuiCol_WindowBg] = color(colBackdrop);
  style.Colors[ImGuiCol_Text] = color(colText);
  style.Colors[ImGuiCol_NavCursor] = color(colWhite);
  style.Colors[ImGuiCol_PopupBg] = color(colHeader);
  style.Colors[ImGuiCol_FrameBg] = color(colPill);
  style.Colors[ImGuiCol_FrameBgHovered] = color(IM_COL32(40, 50, 55, 255));
  style.Colors[ImGuiCol_FrameBgActive] = color(IM_COL32(40, 50, 55, 255));
  style.Colors[ImGuiCol_Header] = color(colNavSelected);
  style.Colors[ImGuiCol_HeaderHovered] = color(IM_COL32(40, 50, 55, 255));
  style.Colors[ImGuiCol_HeaderActive] = color(colNavSelected);
  style.Colors[ImGuiCol_Border] = color(colBorderStrong);
  style.Colors[ImGuiCol_Button] = color(IM_COL32(0, 0, 0, 0));
  style.Colors[ImGuiCol_ButtonHovered] = color(IM_COL32(255, 255, 255, 18));
  style.Colors[ImGuiCol_ButtonActive] = color(IM_COL32(255, 255, 255, 30));
  style.Colors[ImGuiCol_ScrollbarBg] = color(IM_COL32(0, 0, 0, 0));
  style.Colors[ImGuiCol_ScrollbarGrab] = color(colBorderStrong);
}

// The chip of a choice row: a combo as high as a touch target, listing `labels`; gives the picked
// index, or nothing.
std::optional<int> chipCombo(const Frame& f, const char* id, ImVec2 rightCentre, float widthDp,
                             const std::vector<std::string>& labels, int current) {
  const float width = f.d(widthDp);
  ImGui::SetCursorScreenPos({rightCentre.x - width, rightCentre.y - f.d(22.0F)});
  ImGui::SetNextItemWidth(width);
  std::optional<int> picked;
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, f.d(22.0F));
  ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, f.d(1.0F));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {f.d(16.0F), f.d(14.0F)});
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, f.d(16.0F));
  const bool open = ImGui::BeginCombo(
      id, current >= 0 && current < static_cast<int>(labels.size())
              ? labels[static_cast<std::size_t>(current)].c_str()
              : "");
  ImGui::PopStyleVar(4);
  if (open) {
    ImGui::PushStyleVar(ImGuiStyleVar_SelectableTextAlign, {0.0F, 0.5F});
    for (int i = 0; i < static_cast<int>(labels.size()); ++i) {
      if (ImGui::Selectable(labels[static_cast<std::size_t>(i)].c_str(), i == current, 0,
                            {0.0F, f.d(48.0F)}) &&
          i != current) {
        picked = i;
      }
    }
    ImGui::PopStyleVar();
    touch::scrollByDragging(f.d(DragThresholdDp));
    ImGui::EndCombo();
  }
  return picked;
}

// The pad-hint footer of the sketches (Mando): coloured button badges with what they do, and LB RB
// for the sections on the right. Only drawn while a pad is connected.
struct PadHint {
  std::string button;
  ImU32 fill;
  ImU32 ink;
  std::string label;
};

// Draws one badge and its label from `left`; gives back how wide it was.
float drawBadge(const Frame& f, ImVec2 left, const PadHint& hint) {
  const float height = f.d(26.0F);
  const ImVec2 text = measure(f, 12.0F, hint.button);
  const float width = std::max(height, text.x + f.d(16.0F));
  drawList().AddRectFilled({left.x, left.y - height * 0.5F}, {left.x + width, left.y + height * 0.5F},
                           hint.fill, height * 0.5F);
  drawTextCentered(f, {left.x + width * 0.5F, left.y}, 12.0F, hint.ink, hint.button);
  const ImVec2 label = measure(f, 13.0F, hint.label);
  drawText(f, {left.x + width + f.d(8.0F), left.y - label.y * 0.5F}, 13.0F, colTextSoft,
           hint.label);
  return width + f.d(8.0F) + label.x;
}

void drawPadFooter(const Frame& f, const std::vector<PadHint>& hints,
                   const std::string& sectionLabel) {
  ImDrawList& list = drawList();
  const float top = f.origin.y + f.size.y - f.d(FooterDp);
  list.AddRectFilled({f.origin.x, top}, {f.origin.x + f.size.x, f.origin.y + f.size.y}, colFooter);
  list.AddLine({f.origin.x, top}, {f.origin.x + f.size.x, top}, colBorder, f.d(1.0F));
  const float centreY = top + f.d(FooterDp) * 0.5F;
  float x = f.origin.x + f.d(24.0F);
  for (const PadHint& hint : hints) {
    x += drawBadge(f, {x, centreY}, hint) + f.d(26.0F);
  }
  // LB RB: Section, on the right.
  const ImVec2 label = measure(f, 13.0F, sectionLabel);
  const ImVec2 keys = measure(f, 11.0F, "LB RB");
  const float keysWidth = keys.x + f.d(16.0F);
  const float right = f.origin.x + f.size.x - f.d(24.0F);
  drawText(f, {right - label.x, centreY - label.y * 0.5F}, 13.0F, colTextSoft, sectionLabel);
  const float keysRight = right - label.x - f.d(8.0F);
  list.AddRect({keysRight - keysWidth, centreY - f.d(12.0F)}, {keysRight, centreY + f.d(12.0F)},
               colMuted, f.d(12.0F), 0, f.d(1.5F));
  drawTextCentered(f, {keysRight - keysWidth * 0.5F, centreY}, 11.0F, colText, "LB RB");
}

// What the launcher knows about this device, read once (and again on "Check again").
struct DeviceInfo {
  std::string graphics;
  std::uintmax_t freeBytes = 0;
};

std::string graphicsDescription(rhi::Device& device) {
  VkPhysicalDeviceProperties properties{};
  vkGetPhysicalDeviceProperties(device.nativeHandles().physicalDevice, &properties);
  return std::format("{} \xC2\xB7 Vulkan {}.{}", std::string{static_cast<const char*>(properties.deviceName)},
                     VK_API_VERSION_MAJOR(properties.apiVersion),
                     VK_API_VERSION_MINOR(properties.apiVersion));
}

std::uintmax_t freeSpace(std::filesystem::path folder) {
  std::error_code error;
  while (!folder.empty() && !std::filesystem::exists(folder, error)) {
    folder = folder.parent_path();
  }
  const auto info = std::filesystem::space(folder, error);
  return error ? 0 : info.available;
}

std::string gigabytes(std::uintmax_t bytes) {
  const double value = static_cast<double>(bytes) / 1.0e9;
  return value < 10.0 ? std::format("{:.1f} GB", value) : std::format("{:.0f} GB", value);
}

// ---- Settings > Disc: the tools of the content and the saves ----

// What the system's file dialog picked for the saves backup. The dialog answers on another thread
// and may do so after the screen is gone, so it lives as long as the program.
struct BackupPick {
  std::mutex mutex;
  std::optional<std::string> uri;
  bool exporting = false; // which dialog the address answers
  bool open = false;
};

BackupPick& backupPick() {
  static BackupPick pick;
  return pick;
}

void SDLCALL onBackupPicked(void* /*userdata*/, const char* const* files, int /*filter*/) {
  BackupPick& pick = backupPick();
  const std::scoped_lock lock{pick.mutex};
  pick.open = false;
  if (files != nullptr && files[0] != nullptr) {
    pick.uri = files[0];
  }
}

// "Check files" running on its own thread, so the screen keeps drawing; stopped and joined when it
// is dropped.
struct CheckJob {
  explicit CheckJob(const std::filesystem::path& content)
      : worker{[this, content] {
          result = checkInstalledContent(content, progress);
          finished = true;
        }} {}
  CheckJob(const CheckJob&) = delete;
  CheckJob& operator=(const CheckJob&) = delete;
  ~CheckJob() {
    progress.cancel = true;
    if (worker.joinable()) {
      worker.join();
    }
  }

  ContentCheckProgress progress;
  std::atomic<bool> finished{false};
  ContentCheck result;
  std::thread worker; // last: it starts when the others are made
};

struct DiscTools {
  // The user's data folder (none when the system gives none), the saves folder and the log folder.
  std::optional<std::filesystem::path> userData;
  std::filesystem::path saves;
  std::filesystem::path logs;
  std::uintmax_t usedBytes = 0;
  std::unique_ptr<CheckJob> check;
  // The last result of each tool, shown under its row.
  std::string checkMessage;
  bool checkBad = false;
  std::string backupMessage;
  bool backupBad = false;
  std::string logMessage;
  // A backup picked to import, read and checked, waiting for the player's confirmation.
  std::filesystem::path importFile;
  SavesBackupInfo importInfo;
  bool importRequested = false;
  bool importOpen = false;
  bool importFocus = false;
};

// The address the system's dialog gave for the .zip of images, kept as the backup's is.
struct ImagesPick {
  std::mutex mutex;
  std::optional<std::string> uri;
  bool open = false;
};

ImagesPick& imagesPick() {
  static ImagesPick pick;
  return pick;
}

void SDLCALL onImagesPicked(void* /*userdata*/, const char* const* files, int /*filter*/) {
  ImagesPick& pick = imagesPick();
  const std::scoped_lock lock{pick.mutex};
  pick.open = false;
  if (files != nullptr && files[0] != nullptr) {
    pick.uri = files[0];
  }
}

// Reading or copying a .zip of images on its own thread (it may be hundreds of MB), so the screen
// keeps drawing; joined when dropped.
struct ImagesJob {
  ImagesJob(std::function<void()> work, bool applyingImages)
      : applying{applyingImages}, worker{[this, task = std::move(work)] {
          task();
          finished = true;
        }} {}
  ImagesJob(const ImagesJob&) = delete;
  ImagesJob& operator=(const ImagesJob&) = delete;
  ~ImagesJob() {
    if (worker.joinable()) {
      worker.join();
    }
  }

  const bool applying;
  std::atomic<bool> finished{false};
  std::thread worker; // last: it starts when the others are made
};

// The Images section: the .zip being read, what it holds, and the last result.
struct ImagesTools {
  std::unique_ptr<ImagesJob> job;
  // Written by the job before it finishes, read after.
  ImageImport preview;
  std::string error;
  std::size_t applied = 0;
  std::filesystem::path scratch;
  std::string message;
  bool bad = false;
  std::size_t count = 0;
  bool enabled = true;
  bool counted = false;
  bool confirmRequested = false;
  bool confirmOpen = false;
  bool confirmFocus = false;
  bool removeRequested = false;
  bool removeOpen = false;
  bool removeFocus = false;
};

// Everything one frame of the launcher reads and changes.
struct LauncherView {
  Texts& tr;
  UserSettings& settings;
  const std::vector<LanguageChoice>& choices;
  LauncherState state;
  std::optional<platform::GamepadFamily> pad;
  DeviceInfo& device;
  const std::filesystem::path& contentFolder;
  rhi::Device& rhiDevice;
  platform::Window& window;
  std::function<void()> save;
  LauncherPage page = LauncherPage::Home;
  int section = 0;
  bool focusFirst = true;
  bool back = false;
  std::optional<LauncherChoice> chosen;
  // Where the installed content lives when the launcher may delete it (the user data folder).
  std::optional<std::filesystem::path> eraseFrom = std::nullopt;
  bool eraseRequested = false;
  bool eraseOpen = false;
  bool eraseFocus = false;
  std::string eraseError;
  DiscTools disc;
  // The controller test of the Controls section (pad_test.hpp), fed by the platform's gamepad events.
  PadTest padTest;
  // The notification permission (Updates section): whether Android lets the app show notifications
  // (read again every second), the explanation dialog's flags, whether the system's dialog is up
  // and whether the player refused it in this run.
  bool notifyAllowed = false;
  std::chrono::steady_clock::time_point notifyChecked{};
  bool notifyRequested = false;
  bool notifyOpen = false;
  bool notifyFocus = false;
  bool notifyAsking = false;
  bool notifyRefused = false;
  ImagesTools images;
};

const char* mainLabelKey(LauncherState state) {
  return state == LauncherState::Install  ? "launcher.install"
         : state == LauncherState::Update ? "launcher.update"
                                          : "launcher.play";
}

const char* sectionKey(int section) {
  constexpr std::array keys{"launcher.section.general", "launcher.section.updates",
                            "launcher.section.disc", "launcher.section.images",
                            "launcher.section.performance", "launcher.section.controls"};
  return keys[static_cast<std::size_t>(section)];
}

// The version and channel pill, the notice pill (when the content is out of date) and, on the
// right, the pad (when there is one) or the graphics.
void drawStatusPills(const Frame& f, LauncherView& view, ImVec2 pos, bool withDevice,
                     float rightDp) {
  const Texts& tr = view.tr;
  const std::string channel =
      tr(std::format("launcher.channel.{}", launcherChannel(view.settings.launcherChannel)));
  float x = pos.x;
  x += drawPill(f, {x, pos.y},
                {{DWE_GAME_VERSION, colText}, {"\xC2\xB7", colMuted}, {channel, colTeal}},
                Icon::None, 12.5F, colPill, colBorder) +
       f.d(10.0F);
  if (view.state == LauncherState::Update) {
    drawPill(f, {x, pos.y}, {{tr("launcher.pill_update"), colTeal}}, Icon::None, 12.5F,
             colTealSoft, colTeal);
  }
  const std::string right = view.pad ? tr("launcher.pad_connected") : view.device.graphics;
  if (withDevice && !right.empty()) {
    const std::vector<PillPart> parts{{right, colMuted}};
    const float width = pillWidth(f, parts, Icon::Check, 12.0F);
    drawPill(f, {f.origin.x + f.size.x - f.d(rightDp) - width, pos.y}, parts, Icon::Check, 12.0F,
             colPill, colBorder);
  }
}

// The pad's hints on the start screen and the settings.
std::vector<PadHint> padHints(const LauncherView& view) {
  const Texts& tr = view.tr;
  const platform::GamepadFamily family = *view.pad;
  std::vector<PadHint> hints;
  if (view.page == LauncherPage::Home) {
    hints.push_back({std::string{acceptButtonName(family)}, colTeal, colOnTeal,
                     tr(mainLabelKey(view.state))});
    hints.push_back({std::string{menuButtonName(family)}, IM_COL32(232, 195, 74, 255),
                     IM_COL32(36, 28, 0, 255), tr("launcher.configure")});
  }
  hints.push_back({std::string{backButtonName(family)}, IM_COL32(240, 106, 106, 255),
                   IM_COL32(43, 4, 4, 255), tr("launcher.back")});
  return hints;
}

// ---- The release notes card ----

const std::string& newsVersion() {
  static const std::string version{DWE_GAME_VERSION};
  return version;
}

// The card's text height and its whole height for a width, in pixels.
float newsCardHeight(const Frame& f, const LauncherView& view, float widthDp) {
  const std::array arguments{
      localization::TextArgument{.name = "version", .value = newsVersion()}};
  const float textWidth = widthDp - 28.0F;
  return measure(f, 13.0F, view.tr("launcher.news_title", arguments)).y + f.d(8.0F) +
         measure(f, 12.5F, view.tr("launcher.news_body"), textWidth).y + f.d(4.0F + 44.0F + 20.0F);
}

// The card of the sketches' start screen: what changed in this version, with a button that marks
// it read (launcher_seen_version). `right` and `bottom` are its corner, in pixels.
void drawNewsCard(const Frame& f, LauncherView& view, float rightPx, float bottomPx,
                  float widthDp) {
  const Texts& tr = view.tr;
  const std::array arguments{
      localization::TextArgument{.name = "version", .value = newsVersion()}};
  const std::string title = tr("launcher.news_title", arguments);
  const std::string body = tr("launcher.news_body");
  const std::string dismiss = tr("launcher.news_dismiss");
  const float height = newsCardHeight(f, view, widthDp);
  const ImVec2 min{rightPx - f.d(widthDp), bottomPx - height};
  const ImVec2 max{rightPx, bottomPx};
  ImDrawList& list = drawList();
  list.AddRectFilled(min, max, IM_COL32(20, 25, 28, 240), f.d(16.0F));
  list.AddRect(min, max, colBorder, f.d(16.0F), 0, f.d(1.0F));
  float y = min.y + f.d(12.0F);
  drawText(f, {min.x + f.d(14.0F), y}, 13.0F, colText, title);
  y += measure(f, 13.0F, title).y + f.d(8.0F);
  drawText(f, {min.x + f.d(14.0F), y}, 12.5F, colTextSoft, body, widthDp - 28.0F);
  const float buttonWidth = measure(f, 12.5F, dismiss).x + f.d(24.0F);
  const ButtonSpec spec{.min = {max.x - f.d(8.0F) - buttonWidth, max.y - f.d(8.0F + 44.0F)},
                        .max = {max.x - f.d(8.0F), max.y - f.d(8.0F)},
                        .look = Look::Ghost,
                        .textDp = 12.5F};
  if (launcherButton(f, "##news_dismiss", spec, dismiss)) {
    view.settings.launcherSeenVersion = newsVersion();
    view.save();
  }
}

// ---- The start screen ----

// The title, the tagline, the buttons and the hint under them, centred in the free band between
// `topDp` and `bottomDp` and `leftDp` from the left; the sketches' main column.
void drawHomeColumn(const Frame& f, LauncherView& view, float leftDp, float topDp, float bottomDp,
                    float maxWidthDp, float titleDp) {
  const Texts& tr = view.tr;
  const std::string title = tr("launcher.title");
  const std::string tagline = tr("launcher.tagline");
  const float wrapDp = std::min(maxWidthDp, f.widthDp() - leftDp - 24.0F);
  const ImVec2 titleSize = measure(f, titleDp, title);
  const ImVec2 taglineSize = measure(f, 14.5F, tagline, wrapDp);
  const bool needsHint = view.state != LauncherState::Play;
  const std::string hint = needsHint ? tr(view.state == LauncherState::Install
                                              ? "launcher.hint_install"
                                              : "launcher.hint_update")
                                     : std::string{};
  const ImVec2 hintSize = needsHint ? measure(f, 12.5F, hint, wrapDp) : ImVec2{0, 0};
  const float buttonsHeight = f.d(60.0F);
  const float total = titleSize.y * 1.05F + f.d(12.0F) + taglineSize.y + f.d(12.0F + 6.0F) +
                      buttonsHeight + (needsHint ? f.d(14.0F) + hintSize.y : 0.0F);
  const float bandTop = f.origin.y + f.d(topDp);
  const float bandHeight = f.d(bottomDp - topDp);
  float y = bandTop + std::max(0.0F, (bandHeight - total) * 0.5F);
  const float x = f.origin.x + f.d(leftDp);
  drawText(f, {x, y}, titleDp, colText, title);
  y += titleSize.y * 1.05F + f.d(12.0F);
  drawText(f, {x, y}, 14.5F, colTextSoft, tagline, wrapDp);
  y += taglineSize.y + f.d(12.0F + 6.0F);

  const std::string mainLabel = tr(mainLabelKey(view.state));
  const std::string configure = tr("launcher.configure");
  const bool play = view.state == LauncherState::Play;
  const float mainWidth =
      std::max(f.d(190.0F), measure(f, 19.0F, mainLabel).x + f.d(56.0F + (play ? 30.0F : 0.0F)));
  const float configureWidth = measure(f, 16.0F, configure).x + f.d(48.0F);
  if (std::exchange(view.focusFirst, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  const ButtonSpec mainSpec{.min = {x, y},
                            .max = {x + mainWidth, y + buttonsHeight},
                            .look = Look::Primary,
                            .icon = play ? Icon::Play : Icon::None,
                            .textDp = 19.0F};
  if (launcherButton(f, "##main", mainSpec, mainLabel)) {
    view.chosen = play ? LauncherChoice::Play : LauncherChoice::Install;
  }
  const float cx = x + mainWidth + f.d(12.0F);
  const ButtonSpec configureSpec{.min = {cx, y},
                                 .max = {cx + configureWidth, y + buttonsHeight},
                                 .look = Look::Secondary,
                                 .textDp = 16.0F};
  if (launcherButton(f, "##configure", configureSpec, configure)) {
    view.page = LauncherPage::Settings;
    view.focusFirst = true;
  }
  if (needsHint) {
    drawText(f, {x, y + buttonsHeight + f.d(14.0F)}, 12.5F, colMuted, hint, wrapDp);
  }
}

// The side bar of the wide start screen: the logo, Home and Settings (and LB / RB with a pad).
void drawSidebar(const Frame& f, LauncherView& view, float bottomDp) {
  ImDrawList& list = drawList();
  const ImVec2 min = f.at(0.0F, 0.0F);
  const ImVec2 max = f.at(SidebarDp, bottomDp);
  list.AddRectFilled(min, max, colSidebar);
  list.AddLine({max.x, min.y}, max, colBorder, f.d(1.0F));
  drawLogo(f.at((SidebarDp - 40.0F) * 0.5F, 14.0F), f.d(40.0F));
  const auto bumper = [&](const char* text, float yDp) {
    const ImVec2 size = measure(f, 10.5F, text);
    const float width = size.x + f.d(16.0F);
    const ImVec2 corner = f.at(SidebarDp * 0.5F, yDp);
    const ImVec2 a{corner.x - width * 0.5F, corner.y};
    const ImVec2 b{corner.x + width * 0.5F, corner.y + f.d(20.0F)};
    list.AddRectFilled(a, b, colPill, f.d(10.0F));
    list.AddRect(a, b, colBorderStrong, f.d(10.0F), 0, f.d(1.0F));
    drawTextCentered(f, {corner.x, corner.y + f.d(10.0F)}, 10.5F, colTextSoft, text);
  };
  const std::string homeLabel = view.tr("launcher.nav_home");
  const std::string settingsLabel = view.tr("launcher.settings");
  if (view.pad) {
    bumper("LB", 62.0F);
    const float x0 = (SidebarDp - 64.0F) * 0.5F;
    const ButtonSpec home{.min = f.at(x0, 90.0F),
                          .max = f.at(x0 + 64.0F, 138.0F),
                          .look = Look::NavSelected,
                          .icon = Icon::Home,
                          .iconDp = 22.0F,
                          .hideLabel = true};
    launcherButton(f, "##nav_home", home, homeLabel);
    const ButtonSpec gear{.min = f.at(x0, 144.0F),
                          .max = f.at(x0 + 64.0F, 192.0F),
                          .look = Look::Nav,
                          .icon = Icon::Gear,
                          .iconDp = 22.0F,
                          .hideLabel = true};
    if (launcherButton(f, "##nav_settings", gear, settingsLabel)) {
      view.page = LauncherPage::Settings;
      view.focusFirst = true;
    }
    bumper("RB", 200.0F);
  } else {
    const float x0 = (SidebarDp - 72.0F) * 0.5F;
    const ButtonSpec home{.min = f.at(x0, 62.0F),
                          .max = f.at(x0 + 72.0F, 118.0F),
                          .look = Look::NavSelected,
                          .icon = Icon::Home,
                          .textDp = 11.0F,
                          .iconDp = 22.0F,
                          .iconAboveLabel = true};
    launcherButton(f, "##nav_home", home, homeLabel);
    const float bottom = bottomDp - 14.0F;
    const ButtonSpec gear{.min = f.at(x0, bottom - 56.0F),
                          .max = f.at(x0 + 72.0F, bottom),
                          .look = Look::Nav,
                          .icon = Icon::Gear,
                          .textDp = 11.0F,
                          .iconDp = 22.0F,
                          .iconAboveLabel = true};
    if (launcherButton(f, "##nav_settings", gear, settingsLabel)) {
      view.page = LauncherPage::Settings;
      view.focusFirst = true;
    }
  }
}

// Main.dc.html / Mando.dc.html: the side bar and the column.
void drawHomeWide(const Frame& f, LauncherView& view) {
  drawBackdrop(f, 0.88F, 0.15F, true, false);
  const float footer = view.pad ? FooterDp : 0.0F;
  const float bodyBottom = f.heightDp() - footer;
  drawSidebar(f, view, bodyBottom);
  drawStatusPills(f, view, f.at(SidebarDp + 32.0F, 16.0F), true, 28.0F);
  drawHomeColumn(f, view, SidebarDp + 32.0F, 16.0F + 32.0F, bodyBottom - 8.0F, 440.0F, 40.0F);
  if (showReleaseNotes(view.settings.launcherSeenVersion, newsVersion())) {
    // Right of the main column, at the bottom; left out when the window leaves it no room.
    const float widthDp =
        std::min(260.0F, f.widthDp() - (SidebarDp + 32.0F + 440.0F) - 28.0F);
    if (widthDp >= 190.0F) {
      drawNewsCard(f, view, f.origin.x + f.size.x - f.d(20.0F),
                   f.origin.y + f.d(bodyBottom - 16.0F), widthDp);
    }
  }
}

// FormatoDS.dc.html: two zones (the upper one with the title, the lower one a touch panel) with
// the hinge between them.
void drawHomeTall(const Frame& f, LauncherView& view) {
  const float footer = view.pad ? FooterDp : 0.0F;
  const float bodyBottom = f.heightDp() - footer;
  const float topHeight =
      std::clamp(f.heightDp() * (400.0F / 840.0F), 220.0F, bodyBottom * 0.6F);
  ImDrawList& list = drawList();
  drawBackdrop(f, 0.8F, 0.1F, true, false);
  // The lower zone covers the glow's lower part: the panel is its own surface.
  list.AddRectFilled(f.at(0.0F, topHeight), f.at(f.widthDp(), f.heightDp()), colBackdrop);
  drawStatusPills(f, view, f.at(28.0F, 20.0F), false, 28.0F);
  drawHomeColumn(f, view, 28.0F, 20.0F + 32.0F, topHeight - 12.0F, 380.0F, 42.0F);

  // The hinge: a strip with two slots and a dot.
  const ImVec2 hingeMin = f.at(0.0F, topHeight);
  const ImVec2 hingeMax = f.at(f.widthDp(), topHeight + HingeDp);
  const ImU32 slot = IM_COL32(27, 34, 38, 255);
  list.AddRectFilled(hingeMin, hingeMax, IM_COL32(5, 7, 8, 255));
  list.AddLine(hingeMin, {hingeMax.x, hingeMin.y}, slot, f.d(1.0F));
  list.AddLine({hingeMin.x, hingeMax.y}, hingeMax, slot, f.d(1.0F));
  const float midX = f.origin.x + f.size.x * 0.5F;
  const float midY = (hingeMin.y + hingeMax.y) * 0.5F;
  list.AddRectFilled({midX - f.d(28.0F + 70.0F + 5.0F), midY - f.d(3.0F)},
                     {midX - f.d(28.0F + 5.0F), midY + f.d(3.0F)}, slot, f.d(3.0F));
  list.AddCircleFilled({midX, midY}, f.d(5.0F), slot, 16);
  list.AddRectFilled({midX + f.d(28.0F + 5.0F), midY - f.d(3.0F)},
                     {midX + f.d(28.0F + 70.0F + 5.0F), midY + f.d(3.0F)}, slot, f.d(3.0F));

  // The panel: the big main button and a tile for what exists (Settings).
  const float panelTop = topHeight + HingeDp;
  list.AddRectFilled(f.at(0.0F, panelTop), f.at(f.widthDp(), bodyBottom), colHeader);
  const float padX = 24.0F;
  float y = panelTop + 18.0F;
  const std::string mainLabel = view.tr(mainLabelKey(view.state));
  const bool play = view.state == LauncherState::Play;
  const float mainHeight = std::clamp((bodyBottom - y) * 0.4F, 56.0F, 76.0F);
  const ButtonSpec mainSpec{.min = f.at(padX, y),
                            .max = f.at(f.widthDp() - padX, y + mainHeight),
                            .look = Look::Primary,
                            .icon = play ? Icon::Play : Icon::None,
                            .textDp = 24.0F,
                            .iconDp = 26.0F};
  if (launcherButton(f, "##main_tall", mainSpec, mainLabel)) {
    view.chosen = play ? LauncherChoice::Play : LauncherChoice::Install;
  }
  y += mainHeight + 12.0F;
  const float tileHeight = std::min(76.0F, bodyBottom - y - 16.0F);
  if (tileHeight >= 48.0F) {
    const ButtonSpec tile{.min = f.at(padX, y),
                          .max = f.at(f.widthDp() - padX, y + tileHeight),
                          .look = Look::Tile,
                          .icon = Icon::Gear,
                          .textDp = 16.0F,
                          .iconDp = 22.0F,
                          .leftAligned = true};
    if (launcherButton(f, "##tile_settings", tile, view.tr("launcher.settings"))) {
      view.page = LauncherPage::Settings;
      view.focusFirst = true;
    }
    y += tileHeight + 12.0F;
  }
  // The release notes under the tile, when the panel has room left for them.
  if (showReleaseNotes(view.settings.launcherSeenVersion, newsVersion())) {
    const float widthDp = f.widthDp() - 2.0F * padX;
    if (f.d(bodyBottom - 8.0F - y) >= newsCardHeight(f, view, widthDp)) {
      drawNewsCard(f, view, f.origin.x + f.d(f.widthDp() - padX),
                   f.origin.y + f.d(bodyBottom - 8.0F), widthDp);
    }
  }
}

// ---- The settings ----

// The file the backup is copied through, beside the saves (in the user's data folder).
std::filesystem::path backupScratch(const DiscTools& disc) {
  return (disc.userData ? *disc.userData : std::filesystem::path{}) / "backup.tmp.zip";
}

// "20261129-231500" in UTC: the name of the copy an import keeps of the saves it replaces.
std::string stampNow() {
  const std::time_t now = std::time(nullptr);
  std::tm parts{};
#ifdef _WIN32
  gmtime_s(&parts, &now);
#else
  gmtime_r(&now, &parts);
#endif
  std::array<char, 32> text{};
  std::strftime(text.data(), text.size(), "%Y%m%d-%H%M%S", &parts);
  return text.data();
}

std::string withError(const Texts& tr, const char* key, const std::string& message) {
  const std::array arguments{localization::TextArgument{.name = "error", .value = message}};
  return tr(key, arguments);
}

void startContentCheck(LauncherView& view) {
  DiscTools& disc = view.disc;
  disc.checkMessage.clear();
  disc.checkBad = false;
  disc.check = std::make_unique<CheckJob>(view.contentFolder);
}

// Opens the system's dialog to name the backup file (export) or pick one (import).
void startBackupDialog(LauncherView& view, bool exporting) {
  static std::array<SDL_DialogFileFilter, 1> zipFilter{
      SDL_DialogFileFilter{.name = "ZIP", .pattern = "zip"}};
  BackupPick& pick = backupPick();
  {
    const std::scoped_lock lock{pick.mutex};
    if (pick.open) {
      return;
    }
    pick.open = true;
    pick.exporting = exporting;
    pick.uri.reset();
  }
  view.disc.backupMessage.clear();
  view.disc.backupBad = false;
  if (exporting) {
    SDL_ShowSaveFileDialog(onBackupPicked, nullptr, view.window.sdlWindow(), zipFilter.data(),
                           static_cast<int>(zipFilter.size()), nullptr);
  } else {
    SDL_ShowOpenFileDialog(onBackupPicked, nullptr, view.window.sdlWindow(), zipFilter.data(),
                           static_cast<int>(zipFilter.size()), nullptr, false);
  }
}

void finishExport(LauncherView& view, const std::string& uri) {
  DiscTools& disc = view.disc;
  const std::filesystem::path scratch = backupScratch(disc);
  const auto written = writeSavesBackup(disc.saves, scratch);
  std::string problem;
  if (!written) {
    problem = written.error().message;
  } else if (const auto copied = android::copyFileToUri(scratch, uri); !copied) {
    problem = copied.error().message;
  }
  std::error_code ignored;
  std::filesystem::remove(scratch, ignored);
  disc.backupBad = !problem.empty();
  if (disc.backupBad) {
    disc.backupMessage = withError(view.tr, "launcher.backup_export_failed", problem);
    return;
  }
  const std::array arguments{
      localization::TextArgument{.name = "files", .value = std::to_string(*written)}};
  disc.backupMessage = view.tr("launcher.backup_export_done", arguments);
}

// The picked backup is copied in, read and checked whole; the player confirms before anything of
// theirs is replaced.
void startImport(LauncherView& view, const std::string& uri) {
  DiscTools& disc = view.disc;
  const std::filesystem::path scratch = backupScratch(disc);
  std::string problem;
  if (const auto copied = android::copyUriToFile(uri, scratch); !copied) {
    problem = copied.error().message;
  } else if (const auto info = inspectSavesBackup(scratch); !info) {
    problem = info.error().message;
  } else {
    disc.importFile = scratch;
    disc.importInfo = *info;
    disc.importRequested = true;
    disc.importFocus = true;
    return;
  }
  std::error_code ignored;
  std::filesystem::remove(scratch, ignored);
  disc.backupBad = true;
  disc.backupMessage = withError(view.tr, "launcher.backup_import_failed", problem);
}

void finishImport(LauncherView& view) {
  DiscTools& disc = view.disc;
  const auto kept = restoreSavesBackup(disc.importFile, disc.saves, stampNow());
  std::error_code ignored;
  std::filesystem::remove(disc.importFile, ignored);
  disc.backupBad = !kept;
  if (!kept) {
    disc.backupMessage = withError(view.tr, "launcher.backup_import_failed", kept.error().message);
    return;
  }
  const std::array arguments{
      localization::TextArgument{.name = "files", .value = std::to_string(disc.importInfo.files)},
      localization::TextArgument{.name = "folder", .value = kept->filename().string()}};
  disc.backupMessage =
      view.tr(kept->empty() ? "launcher.backup_import_done_none" : "launcher.backup_import_done",
              arguments);
}

void cancelImport(LauncherView& view) {
  std::error_code ignored;
  std::filesystem::remove(view.disc.importFile, ignored);
}

// The game's log, as text for the share sheet: what the file log holds of this run and the last
// one, then the app's own lines of logcat.
std::string collectLogText(const LauncherView& view) {
  constexpr std::size_t FileBytes = 90'000;
  constexpr std::size_t LogcatBytes = 60'000;
  std::string text = std::format("Digimon World engine {}\n{}\n", DWE_GAME_VERSION,
                                 android::deviceSummary());
  const std::string current = readLogTail(view.disc.logs / LogFileName, FileBytes);
  const std::string previous = readLogTail(view.disc.logs / PreviousLogFileName, FileBytes / 2);
  text += "\n--- this run ---\n" + (current.empty() ? std::string{"(no log file)\n"} : current);
  if (!previous.empty()) {
    text += "\n--- previous run ---\n" + previous;
  }
  std::string logcat = android::collectLogcat();
  if (logcat.size() > LogcatBytes) {
    logcat.erase(0, logcat.size() - LogcatBytes);
    if (const auto newline = logcat.find('\n'); newline != std::string::npos) {
      logcat.erase(0, newline + 1);
    }
  }
  text += "\n--- logcat ---\n" + (logcat.empty() ? std::string{"(none)"} : logcat) + "\n";
  return text;
}

void shareLog(LauncherView& view) {
  const auto shared = android::shareText(view.tr("launcher.log_subject"), collectLogText(view));
  view.disc.logMessage =
      shared ? std::string{} : withError(view.tr, "launcher.log_failed", shared.error().message);
}

// Each frame: a finished check gives its result and a picked address runs its export or import.
void pollDiscTools(LauncherView& view) {
  DiscTools& disc = view.disc;
  const Texts& tr = view.tr;
  if (disc.check && disc.check->finished.load()) {
    const ContentCheck& result = disc.check->result;
    const std::array arguments{
        localization::TextArgument{.name = "entries", .value = std::to_string(result.entries)},
        localization::TextArgument{.name = "packs", .value = std::to_string(result.packs)},
        localization::TextArgument{.name = "detail", .value = result.detail}};
    disc.checkBad = result.verdict == ContentVerdict::Damaged;
    switch (result.verdict) {
    case ContentVerdict::Ok:
      disc.checkMessage = tr("launcher.verify_ok", arguments);
      break;
    case ContentVerdict::NotInstalled:
      disc.checkMessage = tr("launcher.verify_none");
      break;
    case ContentVerdict::Damaged:
      disc.checkMessage = tr("launcher.verify_bad", arguments);
      break;
    case ContentVerdict::Cancelled:
      disc.checkMessage = tr("launcher.verify_cancelled");
      break;
    }
    disc.check.reset();
  }
  std::optional<std::string> uri;
  bool exporting = false;
  {
    BackupPick& pick = backupPick();
    const std::scoped_lock lock{pick.mutex};
    uri = std::exchange(pick.uri, std::nullopt);
    exporting = pick.exporting;
  }
  if (uri) {
    if (exporting) {
      finishExport(view, *uri);
    } else {
      startImport(view, *uri);
    }
  }
}

// A line of result under a row, in the given colour.
void drawStatusLine(const Frame& f, const std::string& text, ImU32 color) {
  if (text.empty()) {
    return;
  }
  const float widthDp = ImGui::GetContentRegionAvail().x / f.unit;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  drawText(f, {at.x + f.d(4.0F), at.y}, 12.5F, color, text, widthDp - 8.0F);
  ImGui::Dummy({1.0F, f.d(10.0F) + measure(f, 12.5F, text, widthDp - 8.0F).y});
}

// A row with a title, a hint and one button on the right; true when the button was pressed.
bool actionRow(const Frame& f, const char* id, const std::string& title, const std::string& hint,
               const std::string& action, Look look, ImU32 border) {
  const float buttonDp = measure(f, 14.0F, action).x / f.unit + 36.0F;
  const SettingsRow row = settingsRow(f, title, hint, buttonDp, 64.0F, border);
  const ButtonSpec spec{
      .min = {row.controlRightCentre.x - f.d(buttonDp), row.controlRightCentre.y - f.d(22.0F)},
      .max = {row.controlRightCentre.x, row.controlRightCentre.y + f.d(22.0F)},
      .look = look,
      .textDp = 14.0F};
  const bool pressed = launcherButton(f, id, spec, action);
  endRow(f, row);
  return pressed;
}

// The disc section's rows above the delete row: space and "Check files".
void drawDiscTools(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  DiscTools& disc = view.disc;
  const bool installed = view.state != LauncherState::Install;

  // Space: what the content takes and what is free, with a warning when the disc would not fit.
  const std::array spaceArguments{
      localization::TextArgument{.name = "used", .value = formatSize(disc.usedBytes)},
      localization::TextArgument{.name = "free", .value = formatSize(view.device.freeBytes)},
      localization::TextArgument{.name = "needed", .value = formatSize(InstallNeededBytes)}};
  const bool low = !installed && lowFreeSpace(view.device.freeBytes);
  const char* spaceKey = view.device.freeBytes == 0 ? "launcher.space_hint_unknown"
                         : installed                ? "launcher.space_hint"
                                                    : "launcher.space_hint_none";
  std::string spaceHint = tr(spaceKey, spaceArguments);
  if (low) {
    spaceHint += " " + tr("launcher.space_low", spaceArguments);
  }
  endRow(f, settingsRow(f, tr("launcher.space_title"), spaceHint, 0.0F, 56.0F,
                        low ? colDanger : colBorder));

  if (installed) {
    // Check files: a running check shows its progress and a Stop button.
    if (disc.check) {
      const std::size_t total = disc.check->progress.total.load();
      const std::size_t percent = total == 0 ? 0 : disc.check->progress.done.load() * 100 / total;
      const std::array arguments{
          localization::TextArgument{.name = "percent", .value = std::to_string(percent)}};
      if (actionRow(f, "##verify_stop", tr("launcher.verify_title"),
                    tr("launcher.verify_running", arguments), tr("launcher.verify_stop"),
                    Look::Secondary, colTeal)) {
        disc.check->progress.cancel = true;
      }
    } else if (actionRow(f, "##verify", tr("launcher.verify_title"), tr("launcher.verify_hint"),
                         tr("launcher.verify_button"), Look::Outline, colBorder)) {
      startContentCheck(view);
    }
    drawStatusLine(f, disc.checkMessage, disc.checkBad ? colDanger : colTeal);
  }
}

// The saves backup and the log, the last rows of the section (below the delete row).
void drawDiscExtras(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  DiscTools& disc = view.disc;
  if (actionRow(f, "##backup_export", tr("launcher.backup_title"),
                tr("launcher.backup_export_hint"), tr("launcher.backup_export"), Look::Outline,
                colBorder)) {
    startBackupDialog(view, true);
  }
  if (actionRow(f, "##backup_import", tr("launcher.backup_import_title"),
                tr("launcher.backup_import_hint"), tr("launcher.backup_import"), Look::Secondary,
                colBorder)) {
    startBackupDialog(view, false);
  }
  drawStatusLine(f, disc.backupMessage, disc.backupBad ? colDanger : colTeal);
  if (actionRow(f, "##share_log", tr("launcher.log_title"), tr("launcher.log_hint"),
                tr("launcher.log_button"), Look::Secondary, colBorder)) {
    shareLog(view);
  }
  drawStatusLine(f, disc.logMessage, colDanger);
}

// Performance: the frame limit, low power and the screen's refresh rate (launcher_screen.hpp).
void drawPerformanceSection(const Frame& f, LauncherView& view) {
  Texts& tr = view.tr;
  UserSettings& settings = view.settings;
  // The order of the list: no limit, 60, 30.
  constexpr std::array<int, 3> fpsValues{FpsNone, FpsSixty, FpsThirty};
  const int fpsNow = fpsLimitChoice(settings.fpsLimit);
  const int fpsIndex = static_cast<int>(std::ranges::find(fpsValues, fpsNow) - fpsValues.begin());
  const SettingsRow fpsRow = settingsRow(f, tr("launcher.fps_limit"), tr("launcher.fps_limit_hint"),
                                         190.0F, 64.0F, colBorder);
  if (std::exchange(view.focusFirst, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  if (const auto picked = chipCombo(f, "##fps_limit", fpsRow.controlRightCentre, 190.0F,
                                    {tr("launcher.fps.none"), tr("launcher.fps.60"),
                                     tr("launcher.fps.30")},
                                    fpsIndex)) {
    settings.fpsLimit = fpsValues[static_cast<std::size_t>(*picked)];
    view.save();
  }
  endRow(f, fpsRow);

  const SettingsRow powerRow = settingsRow(f, tr("launcher.low_power"), tr("launcher.low_power_hint"),
                                           60.0F, 64.0F, colBorder);
  const bool lowPower = settings.lowPower.value_or(false);
  if (switchControl(f, "##low_power", powerRow.controlRightCentre, lowPower)) {
    settings.lowPower = !lowPower;
    view.save();
  }
  endRow(f, powerRow);

  constexpr std::array<int, 3> rateValues{RefreshAuto, Refresh60, Refresh120};
  const int rateNow = refreshRateChoice(settings.refreshRate);
  const int rateIndex = static_cast<int>(std::ranges::find(rateValues, rateNow) - rateValues.begin());
  const SettingsRow rateRow = settingsRow(f, tr("launcher.refresh_rate"),
                                          tr("launcher.refresh_rate_hint"), 190.0F, 64.0F, colBorder);
  if (const auto picked = chipCombo(f, "##refresh_rate", rateRow.controlRightCentre, 190.0F,
                                    {tr("launcher.refresh.auto"), tr("launcher.refresh.60"),
                                     tr("launcher.refresh.120")},
                                    rateIndex)) {
    const int rate = rateValues[static_cast<std::size_t>(*picked)];
    settings.refreshRate = rate;
    view.save();
    if (auto asked = android::setPreferredRefreshRate(rate); !asked) {
      core::logWarning("launcher: refresh rate {}: {}", rate, asked.error().message);
    }
  }
  endRow(f, rateRow);
  // What the screen does now, read from the system (it may differ from the asked rate).
  if (const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(view.window.sdlWindow()));
      mode != nullptr && mode->refresh_rate > 0.0F) {
    const std::array arguments{localization::TextArgument{
        .name = "hz", .value = std::format("{:.0f}", mode->refresh_rate)}};
    drawStatusLine(f, tr("launcher.refresh_now", arguments), colMuted);
  }
}

// A card with a quiet preview of the on-screen buttons at the chosen size and opacity: the stick on
// the left and the round buttons on the right, as the game lays them out (touch_controls.hpp).
void drawTouchPreview(const Frame& f, const LauncherView& view) {
  const float scale = static_cast<float>(touchScalePercent(view.settings.touchScale)) / 100.0F;
  const float opacity = static_cast<float>(touchOpacityPercent(view.settings.touchOpacity)) / 100.0F;
  const float width = ImGui::GetContentRegionAvail().x;
  const float height = f.d(150.0F);
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + width, min.y + height};
  ImDrawList& list = drawList();
  list.AddRectFilled(min, max, colRow, f.d(14.0F));
  list.AddRect(min, max, colBorder, f.d(14.0F), 0, f.d(1.0F));
  const std::string label = view.tr("launcher.touch_preview");
  drawText(f, {min.x + f.d(16.0F), min.y + f.d(10.0F)}, 12.0F, colMuted, label);
  const auto alpha = [opacity](int a) {
    return static_cast<int>(static_cast<float>(a) * opacity);
  };
  const float midY = min.y + height * 0.55F;
  // The stick: a ring with a soft disc and a knob.
  const float stickRadius = f.d(38.0F) * scale;
  const ImVec2 stick{min.x + f.d(24.0F) + f.d(38.0F) * 1.3F, midY};
  list.AddCircleFilled(stick, stickRadius, IM_COL32(255, 255, 255, alpha(40)), 40);
  list.AddCircle(stick, stickRadius, IM_COL32(255, 255, 255, alpha(140)), 40, f.d(2.0F));
  list.AddCircleFilled(stick, stickRadius * 0.4F, IM_COL32(255, 255, 255, alpha(200)), 24);
  // The confirm button (big), the back button (smaller) beside it and the two pills at the top.
  const float bigRadius = f.d(30.0F) * scale;
  const ImVec2 big{max.x - f.d(24.0F) - f.d(30.0F) * 1.3F, midY};
  list.AddCircleFilled(big, bigRadius, IM_COL32(45, 212, 191, alpha(210)), 32);
  list.AddCircle(big, bigRadius, IM_COL32(255, 255, 255, alpha(170)), 32, f.d(2.0F));
  const float backRadius = f.d(19.0F) * scale;
  const ImVec2 back{big.x - bigRadius - backRadius - f.d(10.0F), midY + f.d(4.0F)};
  list.AddCircleFilled(back, backRadius, IM_COL32(240, 106, 106, alpha(200)), 24);
  list.AddCircle(back, backRadius, IM_COL32(255, 255, 255, alpha(170)), 24, f.d(2.0F));
  const float pillW = f.d(34.0F) * scale;
  const float pillH = f.d(15.0F) * scale;
  const float pillX = min.x + width * 0.5F - pillW - f.d(4.0F);
  for (int i = 0; i < 2; ++i) {
    const float x = pillX + static_cast<float>(i) * (pillW + f.d(8.0F));
    list.AddRectFilled({x, midY - f.d(34.0F) * scale}, {x + pillW, midY - f.d(34.0F) * scale + pillH},
                       IM_COL32(255, 255, 255, alpha(150)), pillH * 0.5F);
  }
  ImGui::SetCursorScreenPos({min.x, max.y + f.d(10.0F)});
  ImGui::Dummy({1.0F, 1.0F});
}

// The controller test: the pad's name, a chip for every button (lit while it is down), the last
// button pressed and a bar for each stick and trigger, from the platform's gamepad events.
void drawPadTest(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  const PadTest& pad = view.padTest;
  const float width = ImGui::GetContentRegionAvail().x;
  const float innerDp = width / f.unit - 32.0F;
  constexpr float ChipHeightDp = 32.0F;
  constexpr float ChipGapDp = 8.0F;
  constexpr float BarRowDp = 26.0F;
  const std::string title = tr("launcher.pad_test_title");
  std::string status;
  if (!pad.connected()) {
    status = tr("launcher.pad_test_none");
  } else if (!pad.last()) {
    status = pad.name() + " - " + tr("launcher.pad_test_waiting");
  } else {
    const std::array arguments{localization::TextArgument{
        .name = "button", .value = std::string{padButtonLabel(*pad.last(), pad.family())}}};
    status = pad.name() + " - " + tr("launcher.pad_test_last", arguments);
  }
  const std::string axesTitle = tr("launcher.pad_test_axes");
  const std::string remap = tr("launcher.pad_test_remap");
  const float statusHeight = measure(f, 13.0F, status, innerDp).y;
  const float remapHeight = measure(f, 12.0F, remap, innerDp).y;

  // Where each chip goes (measured first: the card's height depends on how many rows they take).
  struct Chip {
    ImVec2 min;
    ImVec2 max;
    platform::GamepadButton button;
    std::string label;
  };
  std::vector<Chip> chips;
  float x = 0.0F;
  float y = 0.0F;
  for (std::size_t i = 0; i < platform::GamepadButtonCount; ++i) {
    const auto button = static_cast<platform::GamepadButton>(i);
    std::string label{padButtonLabel(button, pad.family())};
    const float chipDp = measure(f, 13.0F, label).x / f.unit + 24.0F;
    if (x > 0.0F && x + chipDp > innerDp) {
      x = 0.0F;
      y += ChipHeightDp + ChipGapDp;
    }
    chips.push_back({{x, y}, {x + chipDp, y + ChipHeightDp}, button, std::move(label)});
    x += chipDp + ChipGapDp;
  }
  const float chipsDp = y + ChipHeightDp;
  const float axesDp = static_cast<float>(platform::GamepadAxisCount) * BarRowDp;
  const float height = f.d(16.0F + 20.0F + 6.0F) + statusHeight + f.d(14.0F + chipsDp + 16.0F) +
                       measure(f, 13.0F, axesTitle).y + f.d(8.0F + axesDp + 10.0F) + remapHeight +
                       f.d(14.0F);
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max{min.x + width, min.y + height};
  ImDrawList& list = drawList();
  list.AddRectFilled(min, max, colRow, f.d(14.0F));
  list.AddRect(min, max, colBorder, f.d(14.0F), 0, f.d(1.0F));
  float top = min.y + f.d(16.0F);
  const float left = min.x + f.d(16.0F);
  drawText(f, {left, top}, 14.5F, colText, title);
  top += f.d(20.0F + 6.0F);
  drawText(f, {left, top}, 13.0F, pad.connected() ? colTeal : colMuted, status, innerDp);
  top += statusHeight + f.d(14.0F);
  for (const Chip& chip : chips) {
    const bool lit = pad.down(chip.button);
    const ImVec2 a{left + f.d(chip.min.x), top + f.d(chip.min.y)};
    const ImVec2 b{left + f.d(chip.max.x), top + f.d(chip.max.y)};
    list.AddRectFilled(a, b, lit ? colTeal : colPill, f.d(ChipHeightDp * 0.5F));
    list.AddRect(a, b, lit ? colTeal : colBorderStrong, f.d(ChipHeightDp * 0.5F), 0, f.d(1.0F));
    drawTextCentered(f, {(a.x + b.x) * 0.5F, (a.y + b.y) * 0.5F}, 13.0F, lit ? colOnTeal : colText,
                     chip.label);
  }
  top += f.d(chipsDp + 16.0F);
  drawText(f, {left, top}, 13.0F, colTextSoft, axesTitle);
  top += measure(f, 13.0F, axesTitle).y + f.d(8.0F);
  const float labelWidth = f.d(std::min(120.0F, innerDp * 0.35F));
  const float barLeft = left + labelWidth + f.d(8.0F);
  const float barRight = max.x - f.d(16.0F) - f.d(46.0F);
  for (std::size_t i = 0; i < platform::GamepadAxisCount; ++i) {
    const auto axis = static_cast<platform::GamepadAxis>(i);
    const float value = pad.axis(axis);
    const float rowTop = top + f.d(BarRowDp) * static_cast<float>(i);
    const float centreY = rowTop + f.d(BarRowDp) * 0.5F;
    const std::string label{padAxisLabel(axis)};
    drawText(f, {left, centreY - measure(f, 12.0F, label).y * 0.5F}, 12.0F, colMuted, label);
    list.AddRectFilled({barLeft, centreY - f.d(4.0F)}, {barRight, centreY + f.d(4.0F)}, colTrackOff,
                       f.d(4.0F));
    // Sticks run from -1 to 1 (the bar fills from the middle); triggers from 0 to 1 (from the left).
    const bool trigger = axis == platform::GamepadAxis::LeftTrigger ||
                         axis == platform::GamepadAxis::RightTrigger;
    const float span = barRight - barLeft;
    const float origin = trigger ? barLeft : barLeft + span * 0.5F;
    const float end = trigger ? barLeft + span * std::clamp(value, 0.0F, 1.0F)
                              : barLeft + span * (0.5F + 0.5F * value);
    list.AddRectFilled({std::min(origin, end), centreY - f.d(4.0F)},
                       {std::max(origin, end), centreY + f.d(4.0F)}, colTeal, f.d(4.0F));
    const std::string number = std::format("{:+.2f}", value);
    drawText(f, {max.x - f.d(16.0F) - measure(f, 12.0F, number).x, centreY - measure(f, 12.0F, number).y * 0.5F},
             12.0F, colTextSoft, number);
  }
  top += f.d(axesDp + 10.0F);
  drawText(f, {left, top}, 12.0F, colMuted, remap, innerDp);
  ImGui::SetCursorScreenPos({min.x, max.y + f.d(10.0F)});
  ImGui::Dummy({1.0F, 1.0F});
}

// Controls: the on-screen buttons' size and opacity with a preview, and the controller test.
void drawControlsSection(const Frame& f, LauncherView& view) {
  Texts& tr = view.tr;
  UserSettings& settings = view.settings;
  const int size = touchScalePercent(settings.touchScale);
  const SettingsRow sizeRow = settingsRow(f, tr("launcher.touch_size"), tr("launcher.touch_size_hint"),
                                          220.0F, 64.0F, colBorder);
  if (std::exchange(view.focusFirst, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  if (const auto value = launcherSlider(f, "##touch_size", sizeRow.controlRightCentre, 220.0F,
                                        static_cast<float>(size), static_cast<float>(TouchScaleMin),
                                        static_cast<float>(TouchScaleMax),
                                        static_cast<float>(TouchScaleStep), std::format("{} %", size))) {
    const int picked = static_cast<int>(std::lround(*value));
    if (picked != size) {
      settings.touchScale = picked;
      view.save();
    }
  }
  endRow(f, sizeRow);
  const int opacity = touchOpacityPercent(settings.touchOpacity);
  const SettingsRow opacityRow = settingsRow(f, tr("launcher.touch_opacity"),
                                             tr("launcher.touch_opacity_hint"), 220.0F, 64.0F, colBorder);
  if (const auto value = launcherSlider(f, "##touch_opacity", opacityRow.controlRightCentre, 220.0F,
                                        static_cast<float>(opacity), static_cast<float>(TouchOpacityMin),
                                        static_cast<float>(TouchOpacityMax),
                                        static_cast<float>(TouchOpacityStep), std::format("{} %", opacity))) {
    const int picked = static_cast<int>(std::lround(*value));
    if (picked != opacity) {
      settings.touchOpacity = picked;
      view.save();
    }
  }
  endRow(f, opacityRow);
  drawTouchPreview(f, view);
  drawStatusLine(f, tr("launcher.touch_note"), colMuted);
  drawPadTest(f, view);
}

// ---- The notification permission ----

// The Updates section's row: whether Android lets the game show notifications and the button that
// asks (after the explanation) or opens the system settings once the player has said no.
void drawNotificationRow(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  const NotificationStep step = notificationStep(view.notifyAllowed, view.notifyRefused);
  const char* hintKey = step == NotificationStep::Allowed ? "launcher.notify_hint_allowed"
                        : step == NotificationStep::Ask   ? "launcher.notify_hint_ask"
                                                          : "launcher.notify_hint_settings";
  if (step == NotificationStep::Allowed) {
    const SettingsRow row =
        settingsRow(f, tr("launcher.notify_title"), tr(hintKey), 0.0F, 56.0F, colBorder);
    endRow(f, row);
    return;
  }
  const std::string action =
      tr(step == NotificationStep::Ask ? "launcher.notify_allow" : "launcher.notify_open_settings");
  if (actionRow(f, "##notify", tr("launcher.notify_title"), tr(hintKey), action, Look::Outline,
                colBorder)) {
    if (step == NotificationStep::Ask) {
      view.notifyRequested = true;
      view.notifyFocus = true;
    } else {
      static_cast<void>(android::openNotificationSettings());
    }
  }
}

// Reads the permission again about once a second and finishes a request the system answered.
void pollNotifications(LauncherView& view) {
  const auto now = std::chrono::steady_clock::now();
  const bool answered = view.notifyAsking && !android::notificationRequestPending();
  if (!answered && now - view.notifyChecked < std::chrono::seconds{1}) {
    return;
  }
  view.notifyChecked = now;
  view.notifyAllowed = android::notificationsAllowed();
  if (answered) {
    view.notifyAsking = false;
    view.notifyRefused = !view.notifyAllowed;
  }
}

// ---- The Images section ----

std::filesystem::path imagesScratch(const LauncherView& view) {
  return (view.disc.userData ? *view.disc.userData : std::filesystem::path{}) / "images.tmp.zip";
}

void refreshImages(LauncherView& view) {
  ImagesTools& images = view.images;
  if (!view.disc.userData) {
    return;
  }
  images.count = customImageCount(*view.disc.userData);
  images.enabled = customImagesEnabled(*view.disc.userData);
  images.counted = true;
}

void startImagesDialog(LauncherView& view) {
  static std::array<SDL_DialogFileFilter, 1> zipFilter{
      SDL_DialogFileFilter{.name = "ZIP", .pattern = "zip"}};
  ImagesPick& pick = imagesPick();
  {
    const std::scoped_lock lock{pick.mutex};
    if (pick.open) {
      return;
    }
    pick.open = true;
    pick.uri.reset();
  }
  view.images.message.clear();
  view.images.bad = false;
  SDL_ShowOpenFileDialog(onImagesPicked, nullptr, view.window.sdlWindow(), zipFilter.data(),
                         static_cast<int>(zipFilter.size()), nullptr, false);
}

// Copies the picked .zip in and reads what it holds, on the job's thread.
void startImagesRead(LauncherView& view, const std::string& uri) {
  ImagesTools& images = view.images;
  images.scratch = imagesScratch(view);
  images.error.clear();
  images.preview = {};
  images.job = std::make_unique<ImagesJob>(
      [&images, uri] {
        if (const auto copied = android::copyUriToFile(uri, images.scratch); !copied) {
          images.error = copied.error().message;
          return;
        }
        auto read = inspectImagesZip(images.scratch);
        if (!read) {
          images.error = read.error().message;
          return;
        }
        images.preview = std::move(*read);
      },
      false);
}

void startImagesApply(LauncherView& view) {
  ImagesTools& images = view.images;
  const std::filesystem::path data = *view.disc.userData;
  images.error.clear();
  images.applied = 0;
  images.job = std::make_unique<ImagesJob>(
      [&images, data] {
        const auto copied = applyImagesZip(images.scratch, images.preview, data);
        if (copied) {
          images.applied = *copied;
        } else {
          images.error = copied.error().message;
        }
        std::error_code ignored;
        std::filesystem::remove(images.scratch, ignored);
      },
      true);
}

// Finishes the job that ended: after reading it asks the player to confirm, after copying it says
// how many images went in.
void pollImages(LauncherView& view) {
  const Texts& tr = view.tr;
  ImagesTools& images = view.images;
  {
    ImagesPick& pick = imagesPick();
    std::optional<std::string> uri;
    {
      const std::scoped_lock lock{pick.mutex};
      uri = std::exchange(pick.uri, std::nullopt);
    }
    if (uri && !images.job && view.disc.userData) {
      startImagesRead(view, *uri);
    }
  }
  if (!images.job || !images.job->finished) {
    return;
  }
  const bool applying = images.job->applying;
  images.job.reset();
  if (applying) {
    images.bad = !images.error.empty();
    if (images.bad) {
      images.message = withError(tr, "launcher.images_failed", images.error);
    } else {
      const std::array arguments{
          localization::TextArgument{.name = "count", .value = std::to_string(images.applied)}};
      images.message = tr("launcher.images_done", arguments);
    }
    refreshImages(view);
    return;
  }
  std::error_code ignored;
  if (!images.error.empty()) {
    std::filesystem::remove(images.scratch, ignored);
    images.bad = true;
    images.message = withError(tr, "launcher.images_failed", images.error);
  } else if (images.preview.usable.empty()) {
    std::filesystem::remove(images.scratch, ignored);
    images.bad = true;
    const std::array arguments{localization::TextArgument{
        .name = "rejected", .value = std::to_string(images.preview.rejected.size())}};
    images.message = tr("launcher.images_none", arguments);
  } else {
    images.confirmRequested = true;
    images.confirmFocus = true;
  }
}

void drawImagesSection(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  ImagesTools& images = view.images;
  if (!images.counted) {
    refreshImages(view);
  }
  if (!view.disc.userData) {
    const SettingsRow row = settingsRow(f, tr(sectionKey(view.section)),
                                        tr("launcher.images_unavailable"), 0.0F, 56.0F, colBorder);
    endRow(f, row);
    return;
  }
  const std::array arguments{
      localization::TextArgument{.name = "count", .value = std::to_string(images.count)}};
  const SettingsRow summary =
      settingsRow(f, tr("launcher.images_title"),
                  tr(images.count == 0 ? "launcher.images_none_loaded" : "launcher.images_loaded",
                     arguments),
                  0.0F, 56.0F, colBorder);
  endRow(f, summary);
  const bool busy = images.job != nullptr;
  if (std::exchange(view.focusFirst, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  if (actionRow(f, "##images_load", tr("launcher.images_load_title"),
                tr("launcher.images_load_hint"), tr("launcher.images_load"), Look::Outline,
                colTeal) &&
      !busy) {
    startImagesDialog(view);
  }
  if (busy) {
    drawStatusLine(
        f, tr(images.job->applying ? "launcher.images_copying" : "launcher.images_reading"),
        colTextSoft);
  }
  drawStatusLine(f, images.message, images.bad ? colDanger : colTeal);
  const SettingsRow useRow = settingsRow(f, tr("launcher.images_use"),
                                         tr("launcher.images_use_hint"), 60.0F, 64.0F, colBorder);
  if (switchControl(f, "##images_use", useRow.controlRightCentre, images.enabled)) {
    if (const auto set = setCustomImagesEnabled(*view.disc.userData, !images.enabled); set) {
      images.enabled = !images.enabled;
    }
  }
  endRow(f, useRow);
  if (images.count > 0 &&
      actionRow(f, "##images_remove", tr("launcher.images_remove_title"),
                tr("launcher.images_remove_hint"), tr("launcher.images_remove"), Look::Danger,
                colBorder) &&
      !busy) {
    images.removeRequested = true;
    images.removeFocus = true;
  }
}

void drawSettingsContent(const Frame& f, LauncherView& view) {
  Texts& tr = view.tr;
  UserSettings& settings = view.settings;
  switch (view.section) {
  case 0: {
    // General: the language and what this device offers.
    const auto current = std::ranges::find(view.choices, tr.language(), &LanguageChoice::code);
    std::vector<std::string> names;
    for (const LanguageChoice& choice : view.choices) {
      names.push_back(choice.name);
    }
    const SettingsRow row = settingsRow(f, tr("launcher.language"), tr("launcher.language_hint"),
                                        190.0F, 56.0F, colBorder);
    if (std::exchange(view.focusFirst, false)) {
      ImGui::SetKeyboardFocusHere();
    }
    if (const auto picked =
            chipCombo(f, "##language", row.controlRightCentre, 190.0F, names,
                      current != view.choices.end()
                          ? static_cast<int>(current - view.choices.begin())
                          : -1)) {
      const std::string& code = view.choices[static_cast<std::size_t>(*picked)].code;
      tr.load(code);
      settings.language = code;
      view.save();
    }
    endRow(f, row);

    // The requirements card: free space and graphics.
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 min = ImGui::GetCursorScreenPos();
    const float height = f.d(12.0F + 44.0F + 8.0F + 20.0F + 8.0F + 20.0F + 12.0F);
    ImDrawList& list = drawList();
    list.AddRectFilled(min, {min.x + width, min.y + height}, colRow, f.d(14.0F));
    list.AddRect(min, {min.x + width, min.y + height}, colBorder, f.d(14.0F), 0, f.d(1.0F));
    const std::string again = tr("launcher.check_again");
    const std::string requirements = tr("launcher.requirements");
    drawText(f, {min.x + f.d(16.0F), min.y + f.d(12.0F + 22.0F) - measure(f, 14.5F, requirements).y * 0.5F},
             14.5F, colText, requirements);
    const float againWidth = measure(f, 13.0F, again).x + f.d(16.0F);
    const ButtonSpec againSpec{
        .min = {min.x + width - f.d(10.0F) - againWidth, min.y + f.d(12.0F)},
        .max = {min.x + width - f.d(10.0F), min.y + f.d(12.0F + 44.0F)},
        .look = Look::Ghost,
        .textDp = 13.0F};
    if (launcherButton(f, "##check_again", againSpec, again)) {
      view.device.graphics = graphicsDescription(view.rhiDevice);
      view.device.freeBytes = freeSpace(view.contentFolder);
      view.disc.usedBytes = view.disc.userData ? installedContentBytes(*view.disc.userData) : 0;
    }
    const auto line = [&](float topDp, const std::string& label, const std::string& value) {
      const float y = min.y + f.d(topDp);
      drawText(f, {min.x + f.d(16.0F), y}, 13.0F, colTextSoft, label);
      const ImVec2 size = measure(f, 13.0F, value);
      drawText(f, {min.x + width - f.d(16.0F) - size.x, y}, 13.0F, colText, value);
    };
    line(12.0F + 44.0F + 8.0F, tr("launcher.free_space"), gigabytes(view.device.freeBytes));
    line(12.0F + 44.0F + 8.0F + 28.0F, tr("launcher.graphics"), view.device.graphics);
    ImGui::SetCursorScreenPos({min.x, min.y + height + f.d(10.0F)});
    ImGui::Dummy({1.0F, 1.0F});

    // Accessibility: the launcher's text size (three steps) and its high contrast colours.
    const SettingsRow sizeRow = settingsRow(f, tr("launcher.text_size"), tr("launcher.text_size_hint"),
                                            190.0F, 56.0F, colBorder);
    if (const auto picked = chipCombo(f, "##text_size", sizeRow.controlRightCentre, 190.0F,
                                      {tr("launcher.text.small"), tr("launcher.text.normal"),
                                       tr("launcher.text.large")},
                                      textSizeStep(settings.launcherTextSize))) {
      settings.launcherTextSize = *picked;
      view.save();
    }
    endRow(f, sizeRow);
    const SettingsRow contrastRow = settingsRow(f, tr("launcher.high_contrast"),
                                                tr("launcher.high_contrast_hint"), 60.0F, 64.0F, colBorder);
    const bool contrast = settings.launcherHighContrast.value_or(false);
    if (switchControl(f, "##high_contrast", contrastRow.controlRightCentre, contrast)) {
      settings.launcherHighContrast = !contrast;
      view.save();
    }
    endRow(f, contrastRow);
    break;
  }
  case 1: {
    // Updates: auto start, download when notified, the channel and the version.
    const SettingsRow autoRow = settingsRow(f, tr("launcher.auto_start"),
                                            tr("launcher.auto_start_hint"), 60.0F, 64.0F, colTeal);
    if (std::exchange(view.focusFirst, false)) {
      ImGui::SetKeyboardFocusHere();
    }
    const bool autoStart = settings.launcherAutoStart.value_or(false);
    if (switchControl(f, "##autostart", autoRow.controlRightCentre, autoStart)) {
      settings.launcherAutoStart = !autoStart;
      view.save();
    }
    endRow(f, autoRow);
    const SettingsRow noticeRow =
        settingsRow(f, tr("launcher.download_on_notice"), tr("launcher.download_on_notice_hint"),
                    60.0F, 64.0F, colBorder);
    const bool downloadOnNotice = settings.launcherDownloadOnNotice.value_or(true);
    if (switchControl(f, "##download_on_notice", noticeRow.controlRightCentre, downloadOnNotice)) {
      settings.launcherDownloadOnNotice = !downloadOnNotice;
      view.save();
      // Turning the notice on explains the permission it needs before Android asks for it.
      if (explainsNotifications(!downloadOnNotice, view.notifyAllowed)) {
        view.notifyRequested = true;
        view.notifyFocus = true;
      }
    }
    endRow(f, noticeRow);
    drawNotificationRow(f, view);
    const SettingsRow channelRow =
        settingsRow(f, tr("launcher.channel"), tr("launcher.channel_hint"), 150.0F, 56.0F,
                    colBorder);
    const bool beta = launcherChannel(settings.launcherChannel) == ChannelBeta;
    if (const auto picked =
            chipCombo(f, "##channel", channelRow.controlRightCentre, 150.0F,
                      {tr("launcher.channel.stable"), tr("launcher.channel.beta")}, beta ? 1 : 0)) {
      settings.launcherChannel = std::string{*picked == 1 ? ChannelBeta : ChannelStable};
      view.save();
    }
    endRow(f, channelRow);
    const std::array arguments{
        localization::TextArgument{.name = "version", .value = DWE_GAME_VERSION}};
    const SettingsRow versionRow = settingsRow(f, tr("launcher.version_row", arguments),
                                               tr("launcher.no_updates_yet"), 0.0F, 56.0F,
                                               colBorder);
    endRow(f, versionRow);
    const std::string notesTitle = tr("launcher.news_row", arguments);
    const SettingsRow notesRow =
        settingsRow(f, notesTitle, tr("launcher.news_body"), 0.0F, 56.0F, colBorder);
    endRow(f, notesRow);
    break;
  }
  case 2: {
    // Disc: the content's state and the way to read the disc again (the first start's flow).
    const char* hintKey = view.state == LauncherState::Install  ? "launcher.disc_missing"
                          : view.state == LauncherState::Update ? "launcher.disc_outdated"
                                                                : "launcher.disc_installed";
    const std::string action = tr("launcher.disc_read");
    const float buttonDp = measure(f, 14.0F, action).x / f.unit + 36.0F;
    const SettingsRow row =
        settingsRow(f, tr("launcher.disc_title"), tr(hintKey), buttonDp, 64.0F,
                    view.state == LauncherState::Play ? colBorder : colTeal);
    if (std::exchange(view.focusFirst, false)) {
      ImGui::SetKeyboardFocusHere();
    }
    const ButtonSpec spec{
        .min = {row.controlRightCentre.x - f.d(buttonDp), row.controlRightCentre.y - f.d(22.0F)},
        .max = {row.controlRightCentre.x, row.controlRightCentre.y + f.d(22.0F)},
        .look = Look::Outline,
        .textDp = 14.0F};
    if (launcherButton(f, "##read_disc", spec, action)) {
      view.chosen = LauncherChoice::Install;
    }
    endRow(f, row);
    drawDiscTools(f, view);
    if (view.eraseFrom && view.state != LauncherState::Install) {
      // Delete the installed content, in case it is corrupted: confirmed in a dialog first.
      const std::string eraseAction = tr("launcher.erase_button");
      const float eraseDp = measure(f, 14.0F, eraseAction).x / f.unit + 36.0F;
      const SettingsRow eraseRow = settingsRow(f, tr("launcher.erase_title"),
                                               tr("launcher.erase_hint"), eraseDp, 64.0F, colBorder);
      const ButtonSpec eraseSpec{.min = {eraseRow.controlRightCentre.x - f.d(eraseDp),
                                         eraseRow.controlRightCentre.y - f.d(22.0F)},
                                 .max = {eraseRow.controlRightCentre.x,
                                         eraseRow.controlRightCentre.y + f.d(22.0F)},
                                 .look = Look::Danger,
                                 .textDp = 14.0F};
      if (launcherButton(f, "##erase", eraseSpec, eraseAction)) {
        view.eraseRequested = true;
        view.eraseFocus = true;
      }
      endRow(f, eraseRow);
    }
    if (!view.eraseError.empty()) {
      const float widthDp = ImGui::GetContentRegionAvail().x / f.unit;
      const ImVec2 at = ImGui::GetCursorScreenPos();
      drawText(f, at, 13.0F, colDanger, view.eraseError, widthDp);
      ImGui::Dummy({1.0F, measure(f, 13.0F, view.eraseError, widthDp).y + f.d(10.0F)});
    }
    drawDiscExtras(f, view);
    break;
  }
  case 3:
    drawImagesSection(f, view);
    break;
  case 4:
    drawPerformanceSection(f, view);
    break;
  case 5:
    drawControlsSection(f, view);
    break;
  default: {
    // Images: nothing to set in this version yet.
    const SettingsRow row = settingsRow(f, tr(sectionKey(view.section)),
                                        tr("launcher.coming_later"), 0.0F, 56.0F, colBorder);
    endRow(f, row);
    break;
  }
  }
}

// A modal card with a title, a text and Cancel / Confirm, Cancel under the pad cursor. The caller
// owns the three flags: `requested` opens it, `open` says it is shown (so Back belongs to it) and
// `focus` puts the pad cursor on Cancel when it opens.
struct ConfirmDialog {
  const char* id;
  std::string title;
  std::string body;
  std::string cancel;
  std::string confirm;
  bool& requested;
  bool& open;
  bool& focus;
  Look confirmLook = Look::Danger;
};
enum class DialogAnswer { None, Cancel, Confirm };

DialogAnswer drawConfirmDialog(const Frame& f, const ConfirmDialog& dialog) {
  if (dialog.requested) {
    ImGui::OpenPopup(dialog.id);
    dialog.requested = false;
  }
  const float widthDp = std::min(440.0F, f.widthDp() - 32.0F);
  const float textDp = widthDp - 48.0F;
  const float titleHeight = measure(f, 18.0F, dialog.title, textDp).y;
  const float bodyHeight = measure(f, 13.5F, dialog.body, textDp).y;
  const float heightPx = f.d(24.0F + 12.0F + 44.0F + 48.0F) + titleHeight + bodyHeight;
  ImGui::SetNextWindowPos({f.origin.x + f.size.x * 0.5F, f.origin.y + f.size.y * 0.5F},
                          ImGuiCond_Always, {0.5F, 0.5F});
  ImGui::SetNextWindowSize({f.d(widthDp), heightPx});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, f.d(20.0F));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, f.d(1.0F));
  ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 170));
  dialog.open = ImGui::BeginPopupModal(dialog.id, nullptr,
                                       ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                                           ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar |
                                           ImGuiWindowFlags_NoSavedSettings);
  ImGui::PopStyleVar(3);
  ImGui::PopStyleColor();
  if (!dialog.open) {
    return DialogAnswer::None;
  }
  const ImVec2 origin = ImGui::GetWindowPos();
  drawText(f, {origin.x + f.d(24.0F), origin.y + f.d(24.0F)}, 18.0F, colText, dialog.title, textDp);
  drawText(f, {origin.x + f.d(24.0F), origin.y + f.d(24.0F + 12.0F) + titleHeight}, 13.5F,
           colTextSoft, dialog.body, textDp);
  const float top = origin.y + heightPx - f.d(24.0F + 48.0F);
  const float gap = f.d(12.0F);
  const float buttonWidth = (f.d(widthDp - 48.0F) - gap) * 0.5F;
  const ButtonSpec cancel{.min = {origin.x + f.d(24.0F), top},
                          .max = {origin.x + f.d(24.0F) + buttonWidth, top + f.d(48.0F)},
                          .look = Look::Secondary,
                          .textDp = 15.0F};
  if (std::exchange(dialog.focus, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  DialogAnswer answer = DialogAnswer::None;
  if (launcherButton(f, std::format("{}_cancel", dialog.id).c_str(), cancel, dialog.cancel)) {
    answer = DialogAnswer::Cancel;
  }
  const ButtonSpec confirm{.min = {cancel.max.x + gap, top},
                           .max = {cancel.max.x + gap + buttonWidth, top + f.d(48.0F)},
                           .look = dialog.confirmLook,
                           .textDp = 15.0F};
  if (launcherButton(f, std::format("{}_confirm", dialog.id).c_str(), confirm, dialog.confirm)) {
    answer = DialogAnswer::Confirm;
  }
  if (ImGui::IsKeyPressed(ImGuiKey_AppBack, false)) {
    answer = DialogAnswer::Cancel;
  }
  if (answer != DialogAnswer::None) {
    ImGui::CloseCurrentPopup();
  }
  ImGui::EndPopup();
  return answer;
}

// The confirmation of deleting the installed content: what goes, that it cannot be undone and
// Cancel / Delete. Deleting runs `erase`, which gives the problem text, or nothing when it worked.
void drawEraseDialog(const Frame& f, LauncherView& view,
                     const std::function<std::string()>& erase) {
  const Texts& tr = view.tr;
  const ConfirmDialog dialog{.id = "##erase",
                             .title = tr("launcher.erase_dialog_title"),
                             .body = tr("launcher.erase_dialog_body"),
                             .cancel = tr("launcher.erase_cancel"),
                             .confirm = tr("launcher.erase_confirm"),
                             .requested = view.eraseRequested,
                             .open = view.eraseOpen,
                             .focus = view.eraseFocus};
  if (drawConfirmDialog(f, dialog) == DialogAnswer::Confirm) {
    view.eraseError = erase();
    view.disc.usedBytes = view.disc.userData ? installedContentBytes(*view.disc.userData) : 0;
  }
}

// The confirmation of replacing the saves with the backup that was picked and checked.
void drawImportDialog(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  DiscTools& disc = view.disc;
  const std::array arguments{
      localization::TextArgument{.name = "files", .value = std::to_string(disc.importInfo.files)},
      localization::TextArgument{.name = "size", .value = formatSize(disc.importInfo.bytes)}};
  const ConfirmDialog dialog{.id = "##import",
                             .title = tr("launcher.import_dialog_title"),
                             .body = tr("launcher.import_dialog_body", arguments),
                             .cancel = tr("launcher.import_cancel"),
                             .confirm = tr("launcher.import_confirm"),
                             .requested = disc.importRequested,
                             .open = disc.importOpen,
                             .focus = disc.importFocus};
  switch (drawConfirmDialog(f, dialog)) {
  case DialogAnswer::Confirm:
    finishImport(view);
    break;
  case DialogAnswer::Cancel:
    cancelImport(view);
    break;
  case DialogAnswer::None:
    break;
  }
}

// The explanation shown before Android's own dialog; Continue asks for the permission.
void drawNotificationDialog(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  const ConfirmDialog dialog{.id = "##notify_dialog",
                             .title = tr("launcher.notify_dialog_title"),
                             .body = tr("launcher.notify_dialog_body"),
                             .cancel = tr("launcher.notify_cancel"),
                             .confirm = tr("launcher.notify_confirm"),
                             .requested = view.notifyRequested,
                             .open = view.notifyOpen,
                             .focus = view.notifyFocus,
                             .confirmLook = Look::Primary};
  if (drawConfirmDialog(f, dialog) == DialogAnswer::Confirm) {
    view.notifyAsking = android::requestNotificationPermission();
  }
}

// The confirmation of using the images a .zip holds, and of removing all of them.
void drawImagesDialogs(const Frame& f, LauncherView& view) {
  const Texts& tr = view.tr;
  ImagesTools& images = view.images;
  {
    const std::array arguments{
        localization::TextArgument{.name = "usable",
                                   .value = std::to_string(images.preview.usable.size())},
        localization::TextArgument{.name = "rejected",
                                   .value = std::to_string(images.preview.rejected.size())},
        localization::TextArgument{.name = "ignored",
                                   .value = std::to_string(images.preview.ignored)}};
    const ConfirmDialog dialog{.id = "##images_confirm",
                               .title = tr("launcher.images_dialog_title"),
                               .body = tr("launcher.images_dialog_body", arguments),
                               .cancel = tr("launcher.images_cancel"),
                               .confirm = tr("launcher.images_use_these"),
                               .requested = images.confirmRequested,
                               .open = images.confirmOpen,
                               .focus = images.confirmFocus,
                               .confirmLook = Look::Primary};
    switch (drawConfirmDialog(f, dialog)) {
    case DialogAnswer::Confirm:
      startImagesApply(view);
      break;
    case DialogAnswer::Cancel: {
      std::error_code ignored;
      std::filesystem::remove(images.scratch, ignored);
      break;
    }
    case DialogAnswer::None:
      break;
    }
  }
  const ConfirmDialog remove{.id = "##images_remove_dialog",
                             .title = tr("launcher.images_remove_dialog_title"),
                             .body = tr("launcher.images_remove_dialog_body"),
                             .cancel = tr("launcher.images_cancel"),
                             .confirm = tr("launcher.images_remove"),
                             .requested = images.removeRequested,
                             .open = images.removeOpen,
                             .focus = images.removeFocus};
  if (drawConfirmDialog(f, remove) == DialogAnswer::Confirm && view.disc.userData) {
    const auto removed = removeCustomImages(*view.disc.userData);
    images.bad = !removed;
    images.message = removed ? tr("launcher.images_removed")
                             : withError(tr, "launcher.images_failed", removed.error().message);
    refreshImages(view);
  }
}

// Ajustes.dc.html / Actualizaciones.dc.html: the title bar with Back, the section list on the left
// (a row of tabs on a tall window) and the section's content, scrollable when it does not fit.
void drawSettings(const Frame& f, LauncherView& view, bool tall,
                  const std::function<std::string()>& eraseContent) {
  ImDrawList& list = drawList();
  const float footer = view.pad ? FooterDp : 0.0F;
  const float bodyBottom = f.heightDp() - footer;
  list.AddRectFilled(f.at(0.0F, 0.0F), f.at(f.widthDp(), HeaderDp), colHeader);
  list.AddLine(f.at(0.0F, HeaderDp), f.at(f.widthDp(), HeaderDp), colBorder, f.d(1.0F));
  const ButtonSpec back{.min = f.at(12.0F, 4.0F),
                        .max = f.at(60.0F, 52.0F),
                        .look = Look::Round,
                        .icon = Icon::Back,
                        .iconDp = 22.0F,
                        .hideLabel = true};
  if (launcherButton(f, "##back", back, view.tr("launcher.back"))) {
    view.back = true;
  }
  const std::string title = view.tr("launcher.settings_title");
  const ImVec2 titleSize = measure(f, 19.0F, title);
  drawText(f, f.at(66.0F, (HeaderDp - titleSize.y / f.unit) * 0.5F), 19.0F, colText, title);

  float contentLeft = 0.0F;
  float contentTop = HeaderDp;
  if (!tall) {
    list.AddRectFilled(f.at(0.0F, HeaderDp), f.at(SettingsNavDp, bodyBottom), colNavPanel);
    list.AddLine(f.at(SettingsNavDp, HeaderDp), f.at(SettingsNavDp, bodyBottom), colBorder,
                 f.d(1.0F));
    // 52 dp a section; fewer when the list would not fit the window (a pad's footer takes room).
    const float navStep = std::min(52.0F, (bodyBottom - HeaderDp - 14.0F) / static_cast<float>(SectionCount));
    for (int i = 0; i < SectionCount; ++i) {
      const float y = HeaderDp + 10.0F + static_cast<float>(i) * navStep;
      const ButtonSpec spec{.min = f.at(10.0F, y),
                            .max = f.at(SettingsNavDp - 10.0F, y + navStep - 4.0F),
                            .look = i == view.section ? Look::NavSelected : Look::Nav,
                            .textDp = 14.5F,
                            .leftAligned = true};
      if (launcherButton(f, std::format("##section{}", i).c_str(), spec,
                         view.tr(sectionKey(i)))) {
        view.section = i;
      }
    }
    contentLeft = SettingsNavDp;
  } else {
    const float tabHeight = 56.0F;
    list.AddRectFilled(f.at(0.0F, HeaderDp), f.at(f.widthDp(), HeaderDp + tabHeight), colNavPanel);
    list.AddLine(f.at(0.0F, HeaderDp + tabHeight), f.at(f.widthDp(), HeaderDp + tabHeight),
                 colBorder, f.d(1.0F));
    const float tabWidth = (f.widthDp() - 20.0F - 4.0F * 4.0F) / static_cast<float>(SectionCount);
    for (int i = 0; i < SectionCount; ++i) {
      const float x = 10.0F + static_cast<float>(i) * (tabWidth + 4.0F);
      const ButtonSpec spec{.min = f.at(x, HeaderDp + 4.0F),
                            .max = f.at(x + tabWidth, HeaderDp + 52.0F),
                            .look = i == view.section ? Look::NavSelected : Look::Nav,
                            .textDp = 13.5F};
      if (launcherButton(f, std::format("##section{}", i).c_str(), spec,
                         view.tr(sectionKey(i)))) {
        view.section = i;
      }
    }
    contentTop = HeaderDp + tabHeight;
  }

  // The content: a child that scrolls when the section does not fit the screen.
  ImGui::SetCursorScreenPos(f.at(contentLeft, contentTop));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {f.d(24.0F), f.d(16.0F)});
  ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0F);
  ImGui::BeginChild("##content", {f.d(f.widthDp() - contentLeft), f.d(bodyBottom - contentTop)},
                    ImGuiChildFlags_NavFlattened | ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground);
  ImGui::PopStyleVar(2);
  drawSettingsContent(f, view);
  touch::scrollByDragging(f.d(DragThresholdDp));
  ImGui::EndChild();
  drawEraseDialog(f, view, eraseContent);
  drawImportDialog(f, view);
  drawNotificationDialog(f, view);
  drawImagesDialogs(f, view);
}

// ---- The automatic start ----

// Autoboot.dc.html: the title, the bar of the countdown, the step, Cancel and the note. There is
// no download yet, so the bar is the short countdown and the only step is entering the game.
void drawAutoStart(const Frame& f, LauncherView& view, float progress, bool& cancelled) {
  const Texts& tr = view.tr;
  drawBackdrop(f, 0.5F, 0.2F, false, true);
  const std::string title = tr("launcher.title");
  const std::string status = tr("launcher.starting");
  const std::string percent = std::format("{} %", static_cast<int>(progress * 100.0F));
  const std::string step = tr("launcher.autostart_step");
  const std::string cancel = tr("launcher.autostart_cancel");
  const std::string note = tr("launcher.autostart_note");
  const float barWidthDp = std::min(420.0F, f.widthDp() - 48.0F);
  const float total = 30.0F * 1.2F + 14.0F + 10.0F + 8.0F + 16.0F + 14.0F + 16.0F + 8.0F + 52.0F +
                      14.0F + 16.0F;
  float y = std::max(16.0F, (f.heightDp() - total) * 0.5F);
  const float midX = f.origin.x + f.size.x * 0.5F;
  drawTextCentered(f, f.at(f.widthDp() * 0.5F, y + 18.0F), 30.0F, colText, title);
  y += 30.0F * 1.2F + 14.0F;
  ImDrawList& list = drawList();
  const ImVec2 barMin = f.at((f.widthDp() - barWidthDp) * 0.5F, y);
  const ImVec2 barMax{barMin.x + f.d(barWidthDp), barMin.y + f.d(10.0F)};
  list.AddRectFilled(barMin, barMax, colPill, f.d(5.0F));
  list.AddRectFilled(barMin, {barMin.x + f.d(barWidthDp) * progress, barMax.y}, colTeal, f.d(5.0F));
  y += 10.0F + 8.0F;
  drawText(f, {barMin.x, f.at(0.0F, y).y}, 13.0F, colTextSoft, status);
  const ImVec2 percentSize = measure(f, 13.0F, percent);
  drawText(f, {barMax.x - percentSize.x, f.at(0.0F, y).y}, 13.0F, colTextSoft, percent);
  y += 16.0F + 14.0F;
  const ImVec2 stepSize = measure(f, 12.0F, step);
  const float stepX = midX - (f.d(17.0F) + stepSize.x) * 0.5F;
  const float stepY = f.at(0.0F, y + 8.0F).y;
  list.AddCircleFilled({stepX + f.d(5.0F), stepY}, f.d(5.0F), colTeal, 16);
  drawText(f, {stepX + f.d(17.0F), stepY - stepSize.y * 0.5F}, 12.0F, colText, step);
  y += 16.0F + 8.0F;
  const float cancelWidth = measure(f, 15.0F, cancel).x + f.d(56.0F);
  if (std::exchange(view.focusFirst, false)) {
    ImGui::SetKeyboardFocusHere();
  }
  const ButtonSpec spec{.min = {midX - cancelWidth * 0.5F, f.at(0.0F, y).y},
                        .max = {midX + cancelWidth * 0.5F, f.at(0.0F, y + 52.0F).y},
                        .look = Look::Secondary,
                        .textDp = 15.0F};
  if (launcherButton(f, "##cancel", spec, cancel) || view.back) {
    cancelled = true;
  }
  y += 52.0F + 14.0F;
  drawTextCentered(f, f.at(f.widthDp() * 0.5F, y + 8.0F), 12.0F, colMuted, note);
}

// ---- The disc screen with the launcher look (Instalar.dc.html) ----

// The file's name of a picked image: the picker names it by a document address
// (primary%3ADownload%2FGame.bin), so the text is decoded and cut after its last separator.
std::string imageDisplayName(std::string_view text) {
  const auto hex = [](char c) {
    return c >= '0' && c <= '9'   ? c - '0'
           : c >= 'a' && c <= 'f' ? c - 'a' + 10
           : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                  : -1;
  };
  std::string decoded;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '%' && i + 2 < text.size() && hex(text[i + 1]) >= 0 && hex(text[i + 2]) >= 0) {
      decoded.push_back(static_cast<char>(hex(text[i + 1]) * 16 + hex(text[i + 2])));
      i += 2;
    } else {
      decoded.push_back(text[i]);
    }
  }
  const std::size_t cut = decoded.find_last_of("/\\");
  return cut == std::string::npos ? decoded : decoded.substr(cut + 1);
}

// A text cut to `widthPx`: drawn inside a clip rect.
void drawClippedText(const Frame& f, ImVec2 pos, float widthPx, float dp, ImU32 color,
                     const std::string& text) {
  ImDrawList& list = drawList();
  list.PushClipRect(pos, {pos.x + widthPx, pos.y + f.d(dp) * 1.6F}, true);
  drawText(f, pos, dp, color, text);
  list.PopClipRect();
}

// The disc screen: the side bar, the status pill, the title, the chosen file, the progress with its
// phases and Stop while it works, the buttons and the "Before you start" panel. A tall window puts
// the panel under the column. Everything scrolls inside its area when it does not fit.
void drawAndroidInstall(platform::Window& window, AndroidInstall& v) {
  const float unit = pixelsPerDp(window);
  applyLauncherStyle(unit);
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->Pos);
  ImGui::SetNextWindowSize(viewport->Size);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
  ImGui::Begin("install", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                   ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::PopStyleVar(2);
  const Frame f{.origin = viewport->Pos,
                .size = viewport->Size,
                .unit = unit,
                .pad = v.pad.has_value(),
                .navVisible = ImGui::GetIO().NavVisible};
  const Texts& tr = v.tr;
  const bool tall = launcherLayout(viewport->Size.x, viewport->Size.y) == LauncherLayout::Tall;
  ImDrawList& list = drawList();

  // Backdrop: the glow and a dark fade from the left.
  const ImVec2 end{f.origin.x + f.size.x, f.origin.y + f.size.y};
  list.AddRectFilled(f.origin, end, colBackdrop);
  radialGradient(list, f.at(f.widthDp() * 0.88F, f.heightDp() * 0.15F),
                 {f.size.x * 0.9F, f.size.y * 1.2F}, IM_COL32(31, 85, 96, 255),
                 IM_COL32(16, 38, 43, 255), 0.48F, colBackdrop);
  const float mid = f.origin.x + f.size.x * 0.6F;
  list.AddRectFilledMultiColor(f.origin, {mid, end.y}, IM_COL32(11, 14, 16, 245),
                               IM_COL32(11, 14, 16, 209), IM_COL32(11, 14, 16, 209),
                               IM_COL32(11, 14, 16, 245));
  list.AddRectFilledMultiColor({mid, f.origin.y}, end, IM_COL32(11, 14, 16, 209),
                               IM_COL32(11, 14, 16, 153), IM_COL32(11, 14, 16, 153),
                               IM_COL32(11, 14, 16, 209));

  const float footer = v.pad ? FooterDp : 0.0F;
  const float bodyBottom = f.heightDp() - footer;
  const bool hasImage = !v.imagePath.empty();
  const std::string mainLabel = tr(hasImage ? "install.start" : "install.choose");
  float leftDp = 20.0F;
  if (!tall) {
    list.AddRectFilled(f.at(0.0F, 0.0F), f.at(SidebarDp, bodyBottom), colSidebar);
    list.AddLine(f.at(SidebarDp, 0.0F), f.at(SidebarDp, bodyBottom), colBorder, f.d(1.0F));
    drawLogo(f.at((SidebarDp - 40.0F) * 0.5F, 14.0F), f.d(40.0F));
    const float x0 = (SidebarDp - 72.0F) * 0.5F;
    const ButtonSpec home{.min = f.at(x0, 62.0F),
                          .max = f.at(x0 + 72.0F, 118.0F),
                          .look = Look::NavSelected,
                          .icon = Icon::Home,
                          .textDp = 11.0F,
                          .iconDp = 22.0F,
                          .iconAboveLabel = true};
    if (launcherButton(f, "##home", home, tr("launcher.nav_home")) && !v.working) {
      v.leave = true;
    }
    leftDp = SidebarDp + 32.0F;
  }
  const float rightDp = 28.0F;
  const float topDp = 18.0F;
  const float panelWidthDp = 250.0F;
  const float areaWidthDp = f.widthDp() - leftDp - rightDp;
  const float columnWidthDp = tall ? areaWidthDp : areaWidthDp - panelWidthDp - 24.0F;

  ImGui::SetCursorScreenPos(f.at(leftDp, topDp));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
  ImGui::PushStyleVar(ImGuiStyleVar_ChildBorderSize, 0.0F);
  ImGui::BeginChild("##install_area", {f.d(areaWidthDp), f.d(bodyBottom - topDp - 6.0F)},
                    ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoBackground);
  ImGui::PopStyleVar(2);
  const ImVec2 base = ImGui::GetCursorScreenPos();
  const auto at = [&](float xDp, float yDp) {
    return ImVec2{base.x + f.d(xDp), base.y + f.d(yDp)};
  };

  // The status pill.
  float y = 0.0F;
  const bool failed = !v.problem.empty();
  if (v.working) {
    const std::array arguments{localization::TextArgument{
        .name = "percent", .value = std::to_string(v.identifying ? 0 : v.percent)}};
    drawPill(f, at(0.0F, y), {{tr("install.reading", arguments), colTeal}}, Icon::None, 12.5F,
             colTealSoft, colTeal);
  } else if (failed) {
    drawPill(f, at(0.0F, y), {{tr("install.failed"), IM_COL32(240, 106, 106, 255)}}, Icon::None,
             12.5F, IM_COL32(240, 106, 106, 30), IM_COL32(240, 106, 106, 255));
  } else {
    drawPill(f, at(0.0F, y), {{tr("install.waiting"), colText}}, Icon::None, 12.5F, colPill,
             colBorder);
  }
  y += 32.0F + 14.0F;
  const std::string title =
      tr(v.working ? "install.title_working" : v.update ? "update_title" : "title");
  drawText(f, at(0.0F, y), 30.0F, colText, title);
  y += 30.0F * 1.2F + 14.0F;

  if (!v.working) {
    const std::string intro = tr(v.update ? "update_intro" : "intro");
    const float wrap = std::min(columnWidthDp, 560.0F);
    drawText(f, at(0.0F, y), 14.0F, colTextSoft, intro, wrap);
    y += measure(f, 14.0F, intro, wrap).y / unit + 14.0F;
  }

  // The chosen file.
  {
    const float rowHeight = 40.0F;
    const ImVec2 min = at(0.0F, y);
    const ImVec2 max = at(columnWidthDp, y + rowHeight);
    list.AddRectFilled(min, max, colPill, f.d(12.0F));
    list.AddRect(min, max, colBorder, f.d(12.0F), 0, f.d(1.0F));
    const std::string picked = hasImage ? imageDisplayName(v.imagePath) : std::string{};
    const std::string name = hasImage ? picked : tr("install.no_disc");
    const std::string extension =
        hasImage ? assets::pathText(std::filesystem::path{picked}.extension()) : std::string{};
    const ImVec2 extSize = measure(f, 12.0F, extension);
    const float textTop = min.y + (f.d(rowHeight) - f.d(13.0F) * 1.3F) * 0.5F;
    drawClippedText(f, {min.x + f.d(12.0F), textTop}, f.d(columnWidthDp - 36.0F) - extSize.x, 13.0F,
                    hasImage ? colText : colMuted, name);
    if (!extension.empty()) {
      drawText(f, {max.x - f.d(12.0F) - extSize.x, min.y + (f.d(rowHeight) - extSize.y) * 0.5F},
               12.0F, colMuted, extension);
    }
    y += rowHeight + 14.0F;
  }

  float columnEnd = y;
  if (v.working) {
    // The bar and its caption.
    const ImVec2 barMin = at(0.0F, y);
    const ImVec2 barMax = at(columnWidthDp, y + 12.0F);
    list.AddRectFilled(barMin, barMax, colPill, f.d(6.0F));
    const float barWidth = barMax.x - barMin.x;
    if (v.identifying) {
      const float phase = std::fmod(static_cast<float>(ImGui::GetTime()) * 0.8F, 1.0F);
      const float from = barMin.x + barWidth * phase * 0.75F;
      list.PushClipRect(barMin, barMax, true);
      list.AddRectFilled({from, barMin.y}, {from + barWidth * 0.25F, barMax.y}, colTeal,
                         f.d(6.0F));
      list.PopClipRect();
    } else {
      list.AddRectFilled(barMin,
                         {barMin.x + barWidth * static_cast<float>(v.percent) / 100.0F, barMax.y},
                         colTeal, f.d(6.0F));
    }
    y += 12.0F + 8.0F;
    const std::string caption =
        v.identifying ? tr("step.identify") : tr(std::format("step.{}", v.step));
    drawText(f, at(0.0F, y), 12.5F, colTextSoft, caption);
    const std::string percent = std::format("{} %", v.identifying ? 0 : v.percent);
    drawText(f, {barMax.x - measure(f, 12.5F, percent).x, base.y + f.d(y)}, 12.5F, colTextSoft,
             percent);
    y += 16.0F + 12.0F;
    // The phases: done, current, to do.
    constexpr std::array phases{"install.phase.disc", "install.phase.extract",
                                "install.phase.check", "install.phase.cook"};
    const int current = installPhase(v.identifying ? std::string_view{} : std::string_view{v.step});
    for (int i = 0; i < InstallPhaseCount; ++i) {
      const ImVec2 dot = at(8.0F, y + 8.0F);
      if (i < current) {
        drawIcon(Icon::Check, dot, f.d(16.0F), colMuted);
      } else if (i == current) {
        list.AddCircleFilled(dot, f.d(4.5F), colTeal, 16);
      } else {
        list.AddCircle(dot, f.d(4.5F), colMuted, 16, f.d(1.5F));
      }
      drawText(f, at(26.0F, y), 13.0F, i == current ? colText : colMuted,
               tr(phases[static_cast<std::size_t>(i)]));
      y += 13.0F * 1.3F + 7.0F;
    }
    y += 7.0F;
    // Stop, and the reassurance.
    if (std::exchange(v.focusFirst, false)) {
      ImGui::SetKeyboardFocusHere();
    }
    const std::string stop = tr("cancel");
    const float stopWidth = measure(f, 15.0F, stop).x + f.d(52.0F);
    const ButtonSpec stopSpec{.min = at(0.0F, y),
                              .max = {at(0.0F, y).x + stopWidth, at(0.0F, y + 52.0F).y},
                              .look = Look::Secondary,
                              .textDp = 15.0F};
    if (launcherButton(f, "##stop", stopSpec, stop)) {
      v.cancel = true;
    }
    const std::string note = tr("install.local_note");
    const float noteX = stopWidth / unit + 12.0F;
    const float noteWrap = std::max(120.0F, columnWidthDp - noteX);
    const float noteHeight = measure(f, 12.0F, note, noteWrap).y / unit;
    drawText(f, at(noteX, y + (52.0F - noteHeight) * 0.5F), 12.0F, colMuted, note, noteWrap);
    y += 52.0F;
    columnEnd = y;
  } else {
    if (failed) {
      const float wrap = std::min(columnWidthDp, 560.0F);
      drawText(f, at(0.0F, y), 13.0F, IM_COL32(240, 140, 130, 255), v.problem, wrap);
      y += measure(f, 13.0F, v.problem, wrap).y / unit + 14.0F;
    }
    if (std::exchange(v.focusFirst, false)) {
      ImGui::SetKeyboardFocusHere();
    }
    const float mainWidth = std::max(f.d(190.0F), measure(f, 19.0F, mainLabel).x + f.d(56.0F));
    const ButtonSpec mainSpec{.min = at(0.0F, y),
                              .max = {at(0.0F, y).x + mainWidth, at(0.0F, y + 60.0F).y},
                              .look = Look::Primary,
                              .textDp = 19.0F};
    if (launcherButton(f, "##start", mainSpec, mainLabel)) {
      (hasImage ? v.start : v.choose) = true;
    }
    const std::string back = tr("launcher.back");
    const float backX = mainSpec.max.x + f.d(12.0F);
    const ButtonSpec backSpec{.min = {backX, mainSpec.min.y},
                              .max = {backX + measure(f, 16.0F, back).x + f.d(48.0F),
                                      mainSpec.max.y},
                              .look = Look::Secondary,
                              .textDp = 16.0F};
    if (launcherButton(f, "##back_to_launcher", backSpec, back)) {
      v.leave = true;
    }
    y += 60.0F;
    columnEnd = y;
  }

  // The "Before you start" panel: beside the column, or under it on a tall window.
  {
    const float panelInnerWidth = (tall ? areaWidthDp : panelWidthDp) - 32.0F;
    const std::string space = tr("space");
    const std::array arguments{
        localization::TextArgument{.name = "free", .value = formatSize(v.freeBytes)},
        localization::TextArgument{.name = "needed", .value = formatSize(InstallNeededBytes)}};
    // The room the disc takes against what the phone really has (the install's own folder), and a
    // warning when it may not fit; reading the disc is still allowed.
    const std::string free = v.freeBytes > 0 ? tr("install.needs_free", arguments) : std::string{};
    const std::string low = lowFreeSpace(v.freeBytes) ? tr("install.low_space") : std::string{};
    const std::string formatsTitle = tr("install.panel_formats");
    const std::string formats = tr("install.formats");
    const std::string formatsNo = tr("install.formats_no");
    const std::string spaceTitle = tr("install.panel_space");
    const std::string other = tr("install.choose_other");
    const auto height = [&](float dp, const std::string& text) {
      return text.empty() ? 0.0F : measure(f, dp, text, panelInnerWidth).y / unit;
    };
    const bool showOther = hasImage && !v.working;
    const float panelHeight =
        14.0F * 2.0F + height(13.0F, spaceTitle) + 10.0F + height(12.5F, space) +
        (free.empty() ? 0.0F : 4.0F + height(12.5F, free)) +
        (low.empty() ? 0.0F : 4.0F + height(12.5F, low)) + 10.0F + 1.0F + 10.0F +
        height(13.0F, formatsTitle) + 10.0F + height(12.5F, formats) + 10.0F +
        height(12.0F, formatsNo) + (showOther ? 10.0F + 48.0F : 0.0F);
    const float panelX = tall ? 0.0F : columnWidthDp + 24.0F;
    const float panelY = tall ? columnEnd + 18.0F : 48.0F;
    const ImVec2 min = at(panelX, panelY);
    const ImVec2 max = at(panelX + (tall ? areaWidthDp : panelWidthDp), panelY + panelHeight);
    list.AddRectFilled(min, max, IM_COL32(20, 25, 28, 240), f.d(16.0F));
    list.AddRect(min, max, colBorder, f.d(16.0F), 0, f.d(1.0F));
    float py = panelY + 14.0F;
    const auto line = [&](float dp, ImU32 color, const std::string& text, float after) {
      if (text.empty()) {
        return;
      }
      drawText(f, at(panelX + 16.0F, py), dp, color, text, panelInnerWidth);
      py += measure(f, dp, text, panelInnerWidth).y / unit + after;
    };
    line(13.0F, colText, spaceTitle, 10.0F);
    line(12.5F, colTextSoft, space, free.empty() ? 10.0F : 4.0F);
    line(12.5F, colTextSoft, free, low.empty() ? 10.0F : 4.0F);
    line(12.5F, colDanger, low, 10.0F);
    list.AddLine(at(panelX + 16.0F, py), at(panelX + 16.0F + panelInnerWidth, py), colBorder,
                 f.d(1.0F));
    py += 1.0F + 10.0F;
    line(13.0F, colText, formatsTitle, 10.0F);
    line(12.5F, colTextSoft, formats, 10.0F);
    line(12.0F, colMuted, formatsNo, 10.0F);
    if (showOther) {
      const ButtonSpec otherSpec{.min = at(panelX + 16.0F, py),
                                 .max = at(panelX + 16.0F + panelInnerWidth, py + 48.0F),
                                 .look = Look::Outline,
                                 .textDp = 13.5F};
      if (launcherButton(f, "##other", otherSpec, other)) {
        v.choose = true;
      }
    }
    columnEnd = std::max(columnEnd, panelY + panelHeight);
  }
  ImGui::SetCursorScreenPos(at(0.0F, columnEnd + 12.0F));
  ImGui::Dummy({1.0F, 1.0F});
  touch::scrollByDragging(f.d(DragThresholdDp));
  ImGui::EndChild();

  if (v.pad) {
    std::vector<PadHint> hints;
    hints.push_back({std::string{acceptButtonName(*v.pad)}, colTeal, colOnTeal,
                     v.working ? tr("cancel") : mainLabel});
    if (!v.working) {
      hints.push_back({std::string{backButtonName(*v.pad)}, IM_COL32(240, 106, 106, 255),
                       IM_COL32(43, 4, 4, 255), tr("launcher.back")});
    }
    drawPadFooter(f, hints, tr("launcher.section"));
  }
  ImGui::End();
}

// One run of the launcher's screen: what the player chose. `autoStartCancelled` is kept by the
// caller so a cancelled countdown does not start again when the player comes back from the install.
core::Result<LauncherChoice>
runLauncherScreen(platform::Platform& platform, platform::Window& window, rhi::Device& device,
                  const std::optional<std::string>& language, UserSettings& settings,
                  const std::optional<std::filesystem::path>& settingsFile,
                  const std::filesystem::path& contentFolder,
                  const std::optional<std::filesystem::path>& eraseFrom, const DiscTools& tools,
                  LauncherState state, bool& autoStartCancelled) {
  const std::vector<LanguageChoice> choices = languageChoices();
  std::vector<std::string> available;
  for (const LanguageChoice& choice : choices) {
    available.push_back(choice.code);
  }
  const std::string startingLanguage =
      startLanguage(available, language, settings.language, platform::systemLanguage())
          .value_or(std::string{assets::ReferenceLanguage});
  auto session = ImGuiSession::create(window, device, startingLanguage);
  if (!session) {
    return std::unexpected{session.error()};
  }
  Texts tr;
  tr.load(startingLanguage);
  DeviceInfo info{.graphics = graphicsDescription(device), .freeBytes = freeSpace(contentFolder)};
  LauncherView view{.tr = tr,
                    .settings = settings,
                    .choices = choices,
                    .state = state,
                    .pad = std::nullopt,
                    .device = info,
                    .contentFolder = contentFolder,
                    .rhiDevice = device,
                    .window = window,
                    .save = [&] {
                      if (settingsFile) {
                        saveUserSettings(*settingsFile, settings);
                      }
                    },
                    .page = LauncherPage::Home,
                    .section = 0,
                    .focusFirst = true,
                    .back = false,
                    .chosen = std::nullopt,
                    .eraseFrom = eraseFrom,
                    .eraseRequested = false,
                    .eraseOpen = false,
                    .eraseFocus = false,
                    .eraseError = {},
                    .disc = {}};
  view.disc.userData = tools.userData;
  view.disc.saves = tools.saves;
  view.disc.logs = tools.logs;
  view.disc.usedBytes = view.disc.userData ? installedContentBytes(*view.disc.userData) : 0;

  // Deleting the installed content: the launcher goes back to the install state on success.
  const std::function<std::string()> eraseContent = [&]() -> std::string {
    if (!view.eraseFrom) {
      return {};
    }
    if (auto removed = content::removeInstalledContent(*view.eraseFrom); !removed) {
      const std::array arguments{
          localization::TextArgument{.name = "error", .value = removed.error().message}};
      return view.tr("launcher.erase_failed", arguments);
    }
    view.state = LauncherState::Install;
    view.device.freeBytes = freeSpace(view.contentFolder);
    return {};
  };
  const auto countdownStart = std::chrono::steady_clock::now();
  if (!autoStartCancelled &&
      launcherSkipsScreen(state, settings.launcherAutoStart.value_or(false))) {
    view.page = LauncherPage::AutoStart;
  }
  std::vector<platform::Event> events;
  const float unit = pixelsPerDp(window);
  for (;;) {
    events.clear();
    platform.pollEvents(events, [&](const SDL_Event& raw) { ImGui_ImplSDL3_ProcessEvent(&raw); });
    for (const platform::Event& event : events) {
      if (std::holds_alternative<platform::QuitRequested>(event)) {
        return LauncherChoice::Quit;
      }
      view.padTest.apply(event);
      if (const auto* connected = std::get_if<platform::GamepadConnected>(&event)) {
        view.pad = connected->family;
      } else if (std::holds_alternative<platform::GamepadDisconnected>(event)) {
        view.pad.reset();
      }
    }

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    const float textScale = textSizeFactor(textSizeStep(settings.launcherTextSize));
    applyPalette(settings.launcherHighContrast.value_or(false));
    applyLauncherStyle(unit, textScale);
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::Begin("launcher", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);

    const Frame frame{.origin = viewport->Pos,
                      .size = viewport->Size,
                      .unit = unit,
                      .pad = view.pad.has_value(),
                      .navVisible = ImGui::GetIO().NavVisible,
                      .text = textScale};
    const bool tall = launcherLayout(viewport->Size.x, viewport->Size.y) == LauncherLayout::Tall;
    // With the delete dialog open, Back belongs to the dialog.
    pollDiscTools(view);
    pollNotifications(view);
    pollImages(view);
    view.back = !view.eraseOpen && !view.disc.importOpen && !view.notifyOpen &&
                             !view.images.confirmOpen && !view.images.removeOpen && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                                    ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false) ||
                                    ImGui::IsKeyPressed(ImGuiKey_AppBack, false));
    // LB / RB: between the sections of the page (the start screen has Home and Settings).
    const int step = (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) ? 1 : 0) -
                     (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) ? 1 : 0);

    switch (view.page) {
    case LauncherPage::Home: {
      if (tall) {
        drawHomeTall(frame, view);
      } else {
        drawHomeWide(frame, view);
      }
      if (view.pad) {
        drawPadFooter(frame, padHints(view), tr("launcher.section"));
        if (ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) {
          view.page = LauncherPage::Settings;
          view.focusFirst = true;
        }
      }
      if (step != 0) {
        view.page = LauncherPage::Settings;
        view.focusFirst = true;
      }
      // Android's own Back (and the pad's back button) on the start screen leaves the app.
      if (view.back && view.page == LauncherPage::Home) {
        view.chosen = LauncherChoice::Quit;
      }
      break;
    }
    case LauncherPage::Settings: {
      if (step != 0) {
        view.section = cycleSection(view.section, SectionCount, step);
        view.focusFirst = true;
      }
      drawSettings(frame, view, tall, eraseContent);
      if (view.pad) {
        drawPadFooter(frame, padHints(view), tr("launcher.section"));
      }
      if (view.back) {
        view.page = LauncherPage::Home;
        view.focusFirst = true;
      }
      break;
    }
    case LauncherPage::AutoStart: {
      const auto elapsed = std::chrono::steady_clock::now() - countdownStart;
      const float progress = std::min(
          1.0F, static_cast<float>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()) /
                    static_cast<float>(AutoStartDelay.count()));
      bool cancelled = false;
      drawAutoStart(frame, view, progress, cancelled);
      if (cancelled) {
        autoStartCancelled = true;
        view.page = LauncherPage::Home;
        view.focusFirst = true;
      } else if (progress >= 1.0F) {
        view.chosen = LauncherChoice::Play;
      }
      break;
    }
    }
    ImGui::End();
    ImGui::Render();

    if (view.chosen) {
      return *view.chosen;
    }
    const auto frameToDraw = device.beginFrame();
    if (!frameToDraw) {
      platform.waitForEvents(std::chrono::milliseconds{50});
      continue;
    }
    const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(colBackdrop);
    device.beginRendering(*frameToDraw,
                          {.red = clear.x, .green = clear.y, .blue = clear.z, .alpha = 1.0F});
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), frameToDraw->commands);
    device.endRendering(*frameToDraw);
    device.endFrame(*frameToDraw);
  }
}

} // namespace

core::Result<std::optional<std::filesystem::path>>
runLauncher(platform::Platform& platform, platform::Window& window, rhi::Device& device,
            const Options& options, UserSettings& settings,
            const std::optional<std::filesystem::path>& settingsFile) {
  bool autoStartCancelled = false;
  // The launcher deletes only the content a disc install left in the user data folder, never a
  // developer's ./content or one given with --content.
  std::optional<std::filesystem::path> eraseFrom;
  DiscTools tools;
  if (const auto userData =
          platform::userDataFolder(content::UserDataOrganization, content::UserDataApplication);
      userData) {
    tools.userData = *userData;
    tools.logs = *userData / "logs";
    // The game's log goes to a file too from here on, for "Share log" (an Android app has no
    // terminal; logcat is the other source).
    startLogFile(tools.logs);
    std::error_code error;
    if (std::filesystem::equivalent(options.content, *userData / content::InstalledContentFolderName,
                                    error)) {
      eraseFrom = *userData;
    }
  }
  if (const auto saves = savesFolder(options); saves) {
    tools.saves = *saves;
  }
  for (;;) {
    const bool installed = content::hasBasePack(options.content);
    const bool outdated = installed && needsFirstRun(options);
    const LauncherState state = launcherState(installed, outdated, contentUpdateAvailable());
    const auto choice = runLauncherScreen(platform, window, device, options.language, settings,
                                          settingsFile, options.content, eraseFrom, tools, state,
                                          autoStartCancelled);
    if (!choice) {
      return std::unexpected{choice.error()};
    }
    switch (*choice) {
    case LauncherChoice::Quit:
      return std::optional<std::filesystem::path>{};
    case LauncherChoice::Play:
      return std::optional{options.content};
    case LauncherChoice::Install:
      break;
    }
    // Install and Update both read the disc: the first start's screen, now with the launcher to
    // come back to when the player leaves it without installing.
    auto installedFolder = runFirstRun(platform, window, device, options.language);
    if (!installedFolder) {
      return std::unexpected{installedFolder.error()};
    }
    if (*installedFolder) {
      return installedFolder;
    }
    // The first start's screen saved the language the player chose there.
    if (settingsFile) {
      settings = loadUserSettings(*settingsFile);
    }
    autoStartCancelled = true;
  }
}

} // namespace dwe::app
