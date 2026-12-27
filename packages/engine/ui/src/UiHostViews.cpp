#include <UiHostFiles.hpp>
#include <UiHostGfx.hpp>
#include <UiHostInput.hpp>
#include <UiHostText.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <utility>

namespace dwe::ui {
namespace {

std::uint32_t lengthOf(std::string_view text) {
  return static_cast<std::uint32_t>(text.size());
}

std::string_view viewOf(const char* data, std::uint32_t length) {
  return data == nullptr ? std::string_view{} : std::string_view{data, length};
}

// A text the host writes into the caller's buffer: once into a stack buffer, and again into one of
// the right size when it did not fit.
template <typename Write>
std::string hostString(Write write) {
  std::array<char, 512> buffer{};
  const std::uint32_t needed = write(buffer.data(), static_cast<std::uint32_t>(buffer.size()));
  if (needed <= buffer.size()) {
    return {buffer.data(), needed};
  }
  std::string text(needed, '\0');
  text.resize(write(text.data(), needed));
  return text;
}

const std::uint8_t* bytesOf(std::span<const std::byte> bytes) {
  return reinterpret_cast<const std::uint8_t*>(bytes.data());
}

} // namespace

Error hostError(const HostTables& host) {
  std::uint32_t length = 0;
  const char* message = host.last_error(host.user, &length);
  return Error{std::string{viewOf(message, length)}};
}

HostBytes& HostBytes::operator=(HostBytes&& other) noexcept {
  if (this != &other) {
    if (data_ != nullptr) {
      host_->files->release(host_->user, data_);
    }
    host_ = other.host_;
    data_ = std::exchange(other.data_, nullptr);
    size_ = other.size_;
  }
  return *this;
}

HostBytes::~HostBytes() {
  if (data_ != nullptr) {
    host_->files->release(host_->user, data_);
  }
}

Result<HostBytes> HostFiles::borrow(const AssetId& id) const {
  const std::uint8_t* data = nullptr;
  std::uint64_t bytes = 0;
  if (host_->files->read(host_->user, id.str().data(), lengthOf(id.str()), &data, &bytes) == 0) {
    return std::unexpected{hostError(*host_)};
  }
  return HostBytes{*host_, data, bytes};
}

Result<std::vector<std::byte>> HostFiles::read(const AssetId& id) const {
  auto lent = borrow(id);
  if (!lent) {
    return std::unexpected{lent.error()};
  }
  const std::span<const std::byte> bytes = lent->bytes();
  return std::vector<std::byte>(bytes.begin(), bytes.end());
}

std::optional<FileSource> HostFiles::find(const AssetId& id) const {
  HostFileSource source{};
  if (host_->files->find(host_->user, id.str().data(), lengthOf(id.str()), &source) == 0) {
    return std::nullopt;
  }
  return FileSource{.pack = std::string{viewOf(source.pack, source.pack_length)},
                    .file = std::string{viewOf(source.file, source.file_length)},
                    .fileName = std::string{viewOf(source.file_name, source.file_name_length)},
                    .extension = std::string{viewOf(source.extension, source.extension_length)}};
}

std::vector<AssetId> HostFiles::ids(std::string_view prefix) const {
  std::vector<AssetId> found;
  host_->files->list(
      host_->user, prefix.data(), lengthOf(prefix),
      [](void* each, const char* id, std::uint32_t length) {
        if (auto parsed = AssetId::parse(viewOf(id, length))) {
          static_cast<std::vector<AssetId>*>(each)->push_back(std::move(*parsed));
        }
      },
      &found);
  return found;
}

Result<void> HostFiles::checkEngineCode(std::uint32_t kind, const AssetId& id) const {
  if (host_->files->check_engine_code(host_->user, kind, id.str().data(), lengthOf(id.str())) ==
      0) {
    return std::unexpected{hostError(*host_)};
  }
  return {};
}

Result<void> HostFiles::checkEngineScript(const AssetId& id) const {
  return checkEngineCode(HostCodeScript, id);
}

Result<void> HostFiles::checkEngineDocument(const AssetId& id) const {
  return checkEngineCode(HostCodeDocument, id);
}

Result<DrawnImage> HostFiles::loadImage(const ImageReference& reference) const {
  const std::string text = imageReferenceText(reference);
  HostImage image{};
  if (host_->files->image_load(host_->user, text.data(), lengthOf(text), &image) == 0) {
    return std::unexpected{hostError(*host_)};
  }
  DrawnImage drawn{.pixels = {.width = image.width, .height = image.height, .pixels = {}},
                   .size = {.width = image.drawn_width, .height = image.drawn_height}};
  const std::size_t bytes = std::size_t{image.width} * image.height * BytesPerRgbaPixel;
  drawn.pixels.pixels.resize(bytes);
  if (bytes > 0) {
    std::memcpy(drawn.pixels.pixels.data(), image.rgba, bytes);
  }
  host_->files->image_release(host_->user, &image);
  return drawn;
}

Result<ImageSize> HostFiles::imageSize(const ImageReference& reference) const {
  const std::string text = imageReferenceText(reference);
  ImageSize size;
  if (host_->files->image_size(host_->user, text.data(), lengthOf(text), &size.width,
                               &size.height) == 0) {
    return std::unexpected{hostError(*host_)};
  }
  return size;
}

std::string HostText::text(std::string_view key, std::span<const TextArgument> arguments) const {
  constexpr std::size_t MostArguments = 32;
  std::array<HostTextArgument, MostArguments> passed{};
  const std::size_t count = std::min(arguments.size(), MostArguments);
  for (std::size_t index = 0; index < count; ++index) {
    const TextArgument& argument = arguments[index];
    passed.at(index) = {.name = argument.name.data(),
                        .name_length = lengthOf(argument.name),
                        .value = argument.value.data(),
                        .value_length = lengthOf(argument.value)};
  }
  return hostString([&](char* out, std::uint32_t capacity) {
    return host_->text->text(host_->user, key.data(), lengthOf(key), passed.data(),
                             static_cast<std::uint32_t>(count), out, capacity);
  });
}

std::string_view HostText::language() const {
  std::uint32_t length = 0;
  const char* language = host_->text->language(host_->user, &length);
  return viewOf(language, length);
}

std::vector<std::string> HostText::languages() const {
  std::vector<std::string> languages;
  const std::uint32_t count = host_->text->language_count(host_->user);
  languages.reserve(count);
  for (std::uint32_t index = 0; index < count; ++index) {
    std::uint32_t length = 0;
    const char* name = host_->text->language_name(host_->user, index, &length);
    languages.emplace_back(viewOf(name, length));
  }
  return languages;
}

std::string HostText::languageInUse() const {
  return hostString([this](char* out, std::uint32_t capacity) {
    return host_->text->language_in_use(host_->user, out, capacity);
  });
}

std::string HostText::upperCase(std::string_view text, std::string_view language) const {
  return hostString([&](char* out, std::uint32_t capacity) {
    return host_->text->upper_case(host_->user, text.data(), lengthOf(text), language.data(),
                                   lengthOf(language), out, capacity);
  });
}

std::string HostText::lowerCase(std::string_view text, std::string_view language) const {
  return hostString([&](char* out, std::uint32_t capacity) {
    return host_->text->lower_case(host_->user, text.data(), lengthOf(text), language.data(),
                                   lengthOf(language), out, capacity);
  });
}

std::string HostText::numberText(double value) const {
  return hostString([&](char* out, std::uint32_t capacity) {
    return host_->text->number_text(host_->user, value, out, capacity);
  });
}

bool HostInput::isDown(std::string_view action) const {
  return host_->input->is_down(host_->user, action.data(), lengthOf(action)) != 0;
}

bool HostInput::wasPressed(std::string_view action) const {
  return host_->input->was_pressed(host_->user, action.data(), lengthOf(action)) != 0;
}

DeviceInUse HostInput::deviceInUse() const {
  const HostInputTable& input = *host_->input;
  std::uint32_t length = 0;
  const char* family = input.gamepad_family(host_->user, &length);
  const bool counts =
      input.size > offsetof(HostInputTable, controls_revision) && input.controls_revision;
  return {.device = input.device(host_->user) == HostDeviceGamepad ? UiDevice::Gamepad
                                                                   : UiDevice::KeyboardMouse,
          .family = viewOf(family, length),
          .controls = counts ? input.controls_revision(host_->user) : 0};
}

std::string HostInput::promptLabel(std::string_view action) const {
  return hostString([&](char* out, std::uint32_t capacity) {
    return host_->input->prompt_label(host_->user, action.data(), lengthOf(action), out, capacity);
  });
}

PromptGlyph HostInput::promptGlyph(std::string_view action) const {
  HostPromptGlyph glyph{};
  host_->input->prompt_glyph(host_->user, action.data(), lengthOf(action), &glyph);
  return {.kind = static_cast<GlyphKind>(glyph.kind),
          .control = std::string{viewOf(glyph.control, glyph.control_length)},
          .label = std::string{viewOf(glyph.label, glyph.label_length)},
          .face = static_cast<FaceStyle>(glyph.face),
          .position = std::string{viewOf(glyph.position, glyph.position_length)},
          .shape = std::string{viewOf(glyph.shape, glyph.shape_length)},
          .touch = glyph.touch != 0,
          .symbol = std::string{viewOf(glyph.symbol, glyph.symbol_length)}};
}

Result<UiTextureId> HostGfx::createTexture(std::uint32_t width, std::uint32_t height,
                                           std::span<const std::byte> pixels,
                                           bool mipmapped) const {
  const HostGfxTable& gfx = *host_->gfx;
  const bool canMipmap =
      gfx.size > offsetof(HostGfxTable, texture_create_mipmapped) && gfx.texture_create_mipmapped;
  const auto create = mipmapped && canMipmap ? gfx.texture_create_mipmapped : gfx.texture_create;
  const HostTexture texture = create(host_->user, width, height, bytesOf(pixels));
  if (texture == 0) {
    return std::unexpected{hostError(*host_)};
  }
  return texture;
}

void HostGfx::destroyTexture(UiTextureId texture) const {
  host_->gfx->texture_destroy(host_->user, texture);
}

std::optional<BorrowedTexture> HostGfx::borrowedTexture(std::string_view source) const {
  HostBorrowedTexture lent{};
  if (host_->gfx->texture_named(host_->user, source.data(), lengthOf(source), &lent) == 0) {
    return std::nullopt;
  }
  return BorrowedTexture{.texture = lent.texture,
                         .width = static_cast<int>(lent.width),
                         .height = static_cast<int>(lent.height)};
}

Result<HostGeometry> HostGfx::compileGeometry(std::span<const std::byte> vertices,
                                              std::span<const int> indices) const {
  const HostGeometry geometry =
      host_->gfx->geometry_create(host_->user, reinterpret_cast<const UiVertex*>(vertices.data()),
                                  static_cast<std::uint32_t>(vertices.size() / sizeof(UiVertex)),
                                  indices.data(), static_cast<std::uint32_t>(indices.size()));
  if (geometry == 0) {
    return std::unexpected{hostError(*host_)};
  }
  return geometry;
}

void HostGfx::releaseGeometry(HostGeometry geometry) const {
  host_->gfx->geometry_release(host_->user, geometry);
}

ImageSmoothing HostGfx::smoothing() const {
  return [host = host_](std::uint32_t width, std::uint32_t height, std::vector<std::byte> pixels,
                        std::uint32_t doublings) {
    std::vector<std::byte> grown(pixels.size() << (2U * doublings));
    if (host->gfx->smooth(host->user, width, height, bytesOf(pixels), doublings,
                          reinterpret_cast<std::uint8_t*>(grown.data())) == 0) {
      grown.clear();
    }
    return grown;
  };
}

void HostGfx::setCursor(const std::optional<UiCursor>& cursor) const {
  if (!cursor) {
    host_->gfx->cursor(host_->user, nullptr, 0, 0);
    return;
  }
  const HostImage image{.size = sizeof(HostImage),
                        .width = cursor->image.width,
                        .height = cursor->image.height,
                        .rgba = bytesOf(cursor->image.pixels),
                        .drawn_width = cursor->image.width,
                        .drawn_height = cursor->image.height};
  host_->gfx->cursor(host_->user, &image, cursor->hotX, cursor->hotY);
}

} // namespace dwe::ui
