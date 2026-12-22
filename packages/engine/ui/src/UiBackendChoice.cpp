#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <FileSystem.hpp>
#include <UiAddon.hpp>
#include <UiBackendChoice.hpp>
#include <UiTableBackend.hpp>
#include <VirtualFileSystem.hpp>

#include <algorithm>
#include <format>
#include <utility>
#include <vector>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#define DWE_UI_OPENS_LIBRARIES 1
#elif __has_include(<dlfcn.h>)
#include <dlfcn.h>
#define DWE_UI_OPENS_LIBRARIES 1
#else
#define DWE_UI_OPENS_LIBRARIES 0
#endif

namespace dwe::ui {
namespace {

constexpr std::string_view EntrySymbol = "dwe_ui_backend_entry";

Error failure(std::string message) {
  return Error{std::move(message)};
}

#if defined(_WIN32)
Result<std::shared_ptr<void>> loadLibrary(const std::filesystem::path& file) {
  HMODULE library = LoadLibraryW(file.c_str());
  if (library == nullptr) {
    return std::unexpected{failure(std::format("{} does not load (error {})", file.string(),
                                               static_cast<unsigned long>(GetLastError())))};
  }
  return std::shared_ptr<void>{library,
                               [](void* opened) { FreeLibrary(static_cast<HMODULE>(opened)); }};
}

auto findSymbol(void* library, const char* name) {
  return GetProcAddress(static_cast<HMODULE>(library), name);
}
#elif DWE_UI_OPENS_LIBRARIES
Result<std::shared_ptr<void>> loadLibrary(const std::filesystem::path& file) {
  void* library = dlopen(file.c_str(), RTLD_NOW | RTLD_LOCAL);
  if (library == nullptr) {
    const char* why = dlerror();
    return std::unexpected{failure(why != nullptr ? std::string{why} : file.string())};
  }
  return std::shared_ptr<void>{library, [](void* opened) { dlclose(opened); }};
}

auto findSymbol(void* library, const char* name) {
  return dlsym(library, name);
}
#endif

#if DWE_UI_OPENS_LIBRARIES
Result<BackendPlugin> openLibrary(const std::filesystem::path& file) {
  Result<std::shared_ptr<void>> library = loadLibrary(file);
  if (!library) {
    return std::unexpected{std::move(library.error())};
  }
  const auto found = findSymbol(library->get(), EntrySymbol.data());
  if (found == nullptr) {
    return std::unexpected{failure(std::format("{} has no {}", file.string(), EntrySymbol))};
  }
  return BackendPlugin{.entry = reinterpret_cast<dwe_ui_backend_entry_fn>(found),
                       .library = std::move(*library)};
}
#endif

// A wish names a library file when it has a dot or a slash; else it is a linked backend's name.
bool namesFile(std::string_view backend) {
  return backend.find_first_of("./\\") != std::string_view::npos;
}

Result<BackendPlugin> pluginOf(const BackendWish& wish) {
  if (!wish.plugins) {
    return std::unexpected{
        failure("this build opens no backend libraries (DWE_UI_PLUGINS is off)")};
  }
  const std::filesystem::path relative{wish.backend};
  if (relative.is_absolute() || relative.has_root_name() ||
      std::ranges::any_of(relative,
                          [](const std::filesystem::path& part) { return part == ".."; })) {
    return std::unexpected{failure("a backend file stays inside the addon's folder")};
  }
  if (wish.folder.empty()) {
    return std::unexpected{failure("the addon is not in a folder, where a library can be opened")};
  }
  const std::filesystem::path file = wish.folder / relative;
  if (std::error_code error; !std::filesystem::is_regular_file(file, error)) {
    return std::unexpected{failure(std::format("{} is missing", file.string()))};
  }
  return openBackendPlugin(file);
}

Result<BackendPlugin> wishedEntry(std::span<const LinkedBackend> linked, const BackendWish& wish) {
  if (namesFile(wish.backend)) {
    return pluginOf(wish);
  }
  const auto found =
      std::ranges::find(linked, std::string_view{wish.backend}, &LinkedBackend::name);
  if (found == linked.end()) {
    return std::unexpected{failure("this build has no backend of that name")};
  }
  return BackendPlugin{.entry = found->entry, .library = {}};
}

} // namespace

Result<BackendPlugin> openBackendPlugin(const std::filesystem::path& file) {
#if DWE_UI_OPENS_LIBRARIES
  return openLibrary(file);
#else
  return std::unexpected{
      failure(std::format("this platform opens no libraries: {}", file.string()))};
#endif
}

BackendWish backendWishOf(const assets::VirtualFileSystem& files, const UiAddon& addon) {
  BackendWish wish{
      .backend = addon.backend, .folder = {}, .assets = addon.folder, .plugins = false};
  const auto manifest = assets::AssetId::parse(addon.folder + "/" + std::string{UiAddonManifest});
  const assets::AssetSource* source = manifest ? files.resolve(*manifest) : nullptr;
  if (source != nullptr &&
      dynamic_cast<const assets::DiskFileSystem*>(files.packOf(*source).fileSystem) != nullptr) {
    wish.folder = source->file.parent_path();
  }
  return wish;
}

BackendCreate chooseBackend(std::span<const LinkedBackend> linked, const BackendWish& wish,
                            std::function<void(std::string_view)> warn) {
  if (!warn) {
    warn = [](std::string_view line) { core::logWarning("{}", line); };
  }
  return [linked = std::vector(linked.begin(), linked.end()), wish,
          warn = std::move(warn)](const BackendDesc& desc) -> Result<std::unique_ptr<Backend>> {
    if (linked.empty()) {
      return std::unexpected{failure("the game links no UI backend (DWE_UI_BACKENDS is empty)")};
    }
    const LinkedBackend& fallback = linked.front();
    const BackendPack pack{.choice = wish.backend, .folder = wish.assets};
    if (wish.backend.empty() || wish.backend == fallback.name) {
      return tableBackend(fallback.entry, {}, pack)(desc);
    }
    Result<BackendPlugin> wanted = wishedEntry(linked, wish);
    Result<std::unique_ptr<Backend>> made =
        wanted ? tableBackend(wanted->entry, wanted->library, pack)(desc)
               : Result<std::unique_ptr<Backend>>{std::unexpected{wanted.error()}};
    if (made) {
      return made;
    }
    warn(std::format("ui: the UI pack's backend {} is not used ({}); the built-in {} runs instead",
                     wish.backend, made.error().message, fallback.name));
    return tableBackend(fallback.entry)(desc);
  };
}

} // namespace dwe::ui
