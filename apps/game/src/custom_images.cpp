#include "custom_images.hpp"

#include <dwe/assets/file_system.hpp>
#include <dwe/content/zip_archive.hpp>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>

namespace dwe::app {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view PackFolder = "pack";
constexpr std::string_view IncomingFolder = "incoming";
constexpr std::string_view StateFile = "state.json";
constexpr std::string_view ManifestFile = "pack.yaml";
// The desktop launcher's manifest, byte for byte (custom_images/pack.yaml).
constexpr std::string_view Manifest =
    "id: custom_images\n"
    "version: 1.0.0\n"
    "layer: user\n"
    "name:\n"
    "  en: \"Custom images\"\n"
    "  es: \"Im\xC3\xA1genes personalizadas\"\n"
    "description:\n"
    "  en: \"The images the player loaded in the launcher, made from their own disc.\"\n"
    "  es: \"Las im\xC3\xA1genes que el jugador carg\xC3\xB3 en el lanzador, hechas a partir de su "
    "propio disco.\"\n";
constexpr std::string_view PngExtension = ".png";
constexpr std::string_view BackgroundPrefix = "background_";
constexpr std::string_view PaletteSuffix = "_palette";
// The limits of a .zip of images: far above the content add-ons' (zip_archive.hpp), as the launcher
// on the desktop reads them (256 MB a file, 20,000 files).
constexpr content::ZipLimits ImageZipLimits{.maxArchiveBytes = 2ULL * 1024 * 1024 * 1024,
                                            .maxExpandedBytes = 4ULL * 1024 * 1024 * 1024,
                                            .maxEntries = 20000,
                                            .maxDepth = 16,
                                            .maxRatio = 1000,
                                            .ratioFloor = 1024ULL * 1024};
constexpr std::uint64_t MaxImageBytes = 256ULL * 1024 * 1024;
constexpr char Backslash = static_cast<char>(92);

std::string lower(std::string_view text) {
  std::string out{text};
  std::ranges::transform(out, out.begin(),
                         [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return out;
}

std::vector<std::string_view> split(std::string_view text) {
  std::vector<std::string_view> parts;
  while (!text.empty()) {
    const std::size_t slash = text.find('/');
    const std::string_view part = text.substr(0, slash);
    if (!part.empty()) {
      parts.push_back(part);
    }
    text = slash == std::string_view::npos ? std::string_view{} : text.substr(slash + 1);
  }
  return parts;
}

bool endsWith(std::string_view text, std::string_view tail) {
  return text.size() >= tail.size() && text.substr(text.size() - tail.size()) == tail;
}

bool allDigits(std::string_view text) {
  return !text.empty() &&
         std::ranges::all_of(text, [](unsigned char c) { return std::isdigit(c) != 0; });
}

fs::path root(const fs::path& data) {
  return data / CustomImagesFolder;
}

core::Result<void> writeFile(const fs::path& file, std::span<const std::byte> bytes) {
  std::ofstream stream{file, std::ios::binary | std::ios::trunc};
  stream.write(reinterpret_cast<const char*>(bytes.data()),
               static_cast<std::streamsize>(bytes.size()));
  stream.close();
  if (!stream) {
    return core::fail(std::format("cannot write {}", assets::pathText(file)));
  }
  return {};
}

core::Result<void> writeText(const fs::path& file, std::string_view text) {
  return writeFile(file, std::as_bytes(std::span{text.data(), text.size()}));
}

} // namespace

std::optional<std::string> imageTarget(std::string_view name) {
  std::string path = lower(name);
  std::ranges::replace(path, Backslash, '/');
  const std::vector<std::string_view> parts = split(path);
  const auto start = std::ranges::find_if(
      parts, [](std::string_view part) { return part == "map" || part == "texture"; });
  if (start == parts.end() || !endsWith(parts.back(), PngExtension)) {
    return std::nullopt;
  }
  const std::string_view stem = parts.back().substr(0, parts.back().size() - PngExtension.size());
  const auto depth = static_cast<std::size_t>(parts.end() - start);
  if (*start == "map") {
    // map/<map>/background_<variant>.png
    if (depth != 3 || !stem.starts_with(BackgroundPrefix) ||
        stem.size() == BackgroundPrefix.size()) {
      return std::nullopt;
    }
  } else {
    // texture/.../<image>_palette<N>.png
    const std::size_t at = stem.rfind(PaletteSuffix);
    if (depth < 2 || at == std::string_view::npos || at == 0 ||
        !allDigits(stem.substr(at + PaletteSuffix.size()))) {
      return std::nullopt;
    }
  }
  std::string target;
  for (auto part = start; part != parts.end(); ++part) {
    target += (target.empty() ? "" : "/");
    target += *part;
  }
  return target;
}

std::optional<PngSize> pngSize(std::span<const std::byte> bytes) {
  constexpr std::size_t HeaderBytes = 24;
  constexpr std::array<unsigned char, 8> Signature{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (bytes.size() < HeaderBytes) {
    return std::nullopt;
  }
  const auto at = [&](std::size_t index) { return static_cast<unsigned char>(bytes[index]); };
  for (std::size_t i = 0; i < Signature.size(); ++i) {
    if (at(i) != Signature[i]) {
      return std::nullopt;
    }
  }
  if (at(12) != 'I' || at(13) != 'H' || at(14) != 'D' || at(15) != 'R') {
    return std::nullopt;
  }
  const auto number = [&](std::size_t index) {
    return (static_cast<std::uint32_t>(at(index)) << 24U) |
           (static_cast<std::uint32_t>(at(index + 1)) << 16U) |
           (static_cast<std::uint32_t>(at(index + 2)) << 8U) |
           static_cast<std::uint32_t>(at(index + 3));
  };
  const PngSize size{.width = number(16), .height = number(20)};
  if (size.width == 0 || size.height == 0) {
    return std::nullopt;
  }
  return size;
}

core::Result<ImageImport> inspectImagesZip(const fs::path& archive) {
  auto zip = content::ZipArchive::open(archive, ImageZipLimits);
  if (!zip) {
    return std::unexpected{zip.error()};
  }
  ImageImport import;
  std::set<std::string> taken;
  for (const content::ZipEntry& entry : zip->entries()) {
    if (!endsWith(lower(entry.name), PngExtension)) {
      ++import.ignored;
      continue;
    }
    const auto target = imageTarget(entry.name);
    if (!target) {
      import.rejected.push_back({entry.name, ImageProblem::UnknownName});
      continue;
    }
    if (!taken.insert(*target).second) {
      import.rejected.push_back({entry.name, ImageProblem::Duplicate});
      continue;
    }
    if (entry.size > MaxImageBytes) {
      import.rejected.push_back({entry.name, ImageProblem::TooBig});
      continue;
    }
    const auto bytes = zip->read(entry);
    const auto size = bytes ? pngSize(*bytes) : std::nullopt;
    if (!size) {
      import.rejected.push_back({entry.name, ImageProblem::NotPng});
    } else if (size->width > MaxImageSide || size->height > MaxImageSide) {
      import.rejected.push_back({entry.name, ImageProblem::TooBig});
    } else {
      import.usable.push_back({entry.name, *target, size->width, size->height});
    }
  }
  return import;
}

core::Result<std::size_t> applyImagesZip(const fs::path& archive, const ImageImport& import,
                                         const fs::path& data) {
  auto zip = content::ZipArchive::open(archive, ImageZipLimits);
  if (!zip) {
    return std::unexpected{zip.error()};
  }
  const fs::path pack = customImagesPack(data);
  const fs::path incoming = root(data) / IncomingFolder;
  std::error_code error;
  fs::create_directories(pack, error);
  fs::create_directories(incoming, error);
  if (error) {
    return core::fail(std::format("cannot create {}: {}", assets::pathText(pack), error.message()));
  }
  if (!fs::is_regular_file(pack / ManifestFile, error)) {
    if (auto written = writeText(pack / ManifestFile, Manifest); !written) {
      return std::unexpected{written.error()};
    }
  }
  std::size_t copied = 0;
  for (const ImageFile& file : import.usable) {
    const content::ZipEntry* entry = zip->find(file.name);
    if (entry == nullptr) {
      return core::fail(std::format("{} is not in the archive any more", file.name));
    }
    auto bytes = zip->read(*entry);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    std::string flat = file.target;
    std::ranges::replace(flat, '/', '_');
    const fs::path temporary = incoming / flat;
    if (auto written = writeFile(temporary, *bytes); !written) {
      return std::unexpected{written.error()};
    }
    const fs::path destination = pack / fs::path{file.target};
    fs::create_directories(destination.parent_path(), error);
    fs::rename(temporary, destination, error);
    if (error) {
      const std::string problem = error.message();
      fs::remove(temporary, error);
      return core::fail(std::format("cannot write {}: {}", assets::pathText(destination), problem));
    }
    ++copied;
  }
  return copied;
}

fs::path customImagesPack(const fs::path& data) {
  return root(data) / PackFolder;
}

std::size_t customImageCount(const fs::path& data) {
  std::error_code error;
  const fs::path pack = customImagesPack(data);
  if (!fs::is_directory(pack, error)) {
    return 0;
  }
  std::size_t count = 0;
  for (fs::recursive_directory_iterator it{pack, error}, end; !error && it != end;
       it.increment(error)) {
    if (it->is_regular_file(error) && lower(it->path().extension().string()) == PngExtension) {
      ++count;
    }
  }
  return count;
}

bool customImagesEnabled(const fs::path& data) {
  std::ifstream stream{root(data) / StateFile, std::ios::binary};
  const std::string text{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
  // {"enabled":false} turns it off; anything else (also a file that is missing) leaves it on.
  std::string compact;
  std::ranges::copy_if(text, std::back_inserter(compact), [](char c) { return c != ' '; });
  return compact.find("\"enabled\":false") == std::string::npos;
}

core::Result<void> setCustomImagesEnabled(const fs::path& data, bool enabled) {
  std::error_code error;
  fs::create_directories(root(data), error);
  const fs::path temporary = root(data) / "state.json.tmp";
  if (auto written = writeText(temporary, enabled ? "{\"enabled\":true}" : "{\"enabled\":false}");
      !written) {
    return written;
  }
  fs::rename(temporary, root(data) / StateFile, error);
  if (error) {
    return core::fail(std::format("cannot write {}: {}", StateFile, error.message()));
  }
  return {};
}

std::optional<fs::path> activeCustomImagesPack(const fs::path& data) {
  if (!customImagesEnabled(data) || customImageCount(data) == 0) {
    return std::nullopt;
  }
  return customImagesPack(data);
}

core::Result<void> removeCustomImages(const fs::path& data) {
  std::error_code error;
  fs::remove_all(customImagesPack(data), error);
  if (error) {
    return core::fail(std::format("cannot delete the images: {}", error.message()));
  }
  fs::remove_all(root(data) / IncomingFolder, error);
  return {};
}

} // namespace dwe::app
