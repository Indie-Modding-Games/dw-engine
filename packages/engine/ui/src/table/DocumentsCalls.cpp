#include "table/DocumentsCalls.hpp"

#include <UiAddon.hpp>
#include <UiContractValue.hpp>

#include <array>
#include <ranges>

namespace dwe::ui {
namespace {

constexpr std::uint32_t DocErrorBytes = 512;

core::Result<void> failedWith(const std::array<char, DocErrorBytes>& error) {
  return std::unexpected{core::Error{std::string{error.data()}}};
}

// The arguments a screen is shown with as named C values that borrow their texts.
std::vector<dwe_ui_named_value> namedValues(const UiArguments& arguments) {
  std::vector<dwe_ui_named_value> made;
  made.reserve(arguments.size());
  for (const auto& [name, value] : arguments) {
    made.push_back({.name = sliceOf(name), .value = cValueOf(value)});
  }
  return made;
}

UiInspection::Rect rectOf(const dwe_ui_rect_f& rect) {
  return {.left = rect.left, .top = rect.top, .right = rect.right, .bottom = rect.bottom};
}

std::optional<UiInspection::Rect> rectFrom(int found, const dwe_ui_rect_f& rect) {
  return found != 0 ? std::optional{rectOf(rect)} : std::nullopt;
}

// A list of rects a call writes: asked once with room for a few, again when there are more.
template <class Call>
std::vector<UiInspection::Rect> rectsFrom(Call&& call) {
  std::vector<dwe_ui_rect_f> rects(64);
  const std::uint32_t count = call(rects.data(), static_cast<std::uint32_t>(rects.size()));
  if (count > rects.size()) {
    rects.resize(count);
    std::ignore = call(rects.data(), count);
  }
  rects.resize(count);
  std::vector<UiInspection::Rect> made;
  made.reserve(rects.size());
  std::ranges::transform(rects, std::back_inserter(made), rectOf);
  return made;
}

dwe_ui_marker_f docMarkerOf(const MinimapMarker& marker) {
  return {.x = marker.x, .z = marker.z, .facing_x = marker.facingX, .facing_z = marker.facingZ};
}

// An addon.yaml as the extension takes it; the slices borrow from the addon and the holder.
struct AddonDesc {
  explicit AddonDesc(const UiAddon& addon);

  std::vector<std::string_view> texts;
  std::vector<dwe_ui_slice> names;
  std::vector<dwe_ui_slice> documents;
  std::vector<dwe_ui_slice> extra;
  dwe_ui_addon_desc desc{};
};

dwe_ui_api_version versionOf(UiApiVersion version) {
  return {.major = version.major, .minor = version.minor, .patch = version.patch};
}

AddonDesc::AddonDesc(const UiAddon& addon) {
  for (const auto& [screen, document] : addon.screens) {
    names.push_back(sliceOf(screen));
    documents.push_back(sliceOf(document.str()));
  }
  for (const assets::AssetId& document : addon.documents) {
    extra.push_back(sliceOf(document.str()));
  }
  desc = {
      .size = sizeof(dwe_ui_addon_desc),
      .folder = sliceOf(addon.folder),
      .id = sliceOf(addon.id),
      .name = sliceOf(addon.name),
      .version = sliceOf(addon.version),
      .type = addon.type == UiAddonType::Plugin ? 1U : 0U,
      .ui_api = {.minimum = versionOf(addon.uiApi.minimum), .below = versionOf(addon.uiApi.below)},
      .screen_names = names.data(),
      .screen_documents = documents.data(),
      .screen_count = static_cast<std::uint32_t>(names.size()),
      .documents = extra.data(),
      .document_count = static_cast<std::uint32_t>(extra.size())};
}

} // namespace

std::vector<std::string> linesOf(std::string_view text) {
  std::vector<std::string> lines;
  if (text.empty()) {
    return lines;
  }
  for (const auto line : std::views::split(text, '\n')) {
    lines.emplace_back(line.begin(), line.end());
  }
  return lines;
}

bool documentsComplete(const dwe_ui_documents_api& docs) {
  return docs.size >= sizeof(dwe_ui_documents_api) && docs.frame != nullptr &&
         docs.screens != nullptr && docs.look != nullptr && docs.hud != nullptr &&
         docs.addons != nullptr && docs.inspect != nullptr;
}

core::Result<void> DocScreens::loadDocument(std::string_view name,
                                            const assets::AssetId& document) {
  std::array<char, DocErrorBytes> error{};
  if (calls_->load(link_->backend(), sliceOf(name), sliceOf(document.str()), error.data(),
                   DocErrorBytes) == 0) {
    return failedWith(error);
  }
  return {};
}

void DocScreens::showScreen(std::string_view screen, bool modal, const UiArguments& arguments) {
  const std::vector<dwe_ui_named_value> passed = namedValues(arguments);
  calls_->show(link_->backend(), sliceOf(screen), modal ? 1 : 0, passed.data(),
               static_cast<std::uint32_t>(passed.size()));
}

void DocScreens::hideScreen(std::string_view screen) {
  calls_->hide(link_->backend(), sliceOf(screen));
}

bool DocScreens::isScreenOpen(std::string_view screen) const {
  return calls_->is_open(link_->backend(), sliceOf(screen)) != 0;
}

void DocScreens::mapScreen(std::string_view screen, std::string_view document) {
  calls_->map(link_->backend(), sliceOf(screen), sliceOf(document));
}

void DocScreens::clearScreenMap() {
  calls_->clear_map(link_->backend());
}

std::string_view DocScreens::screenDocument(std::string_view screen) const {
  std::string document = textFrom([&](char* out, std::uint32_t cap) {
    return calls_->document_of(link_->backend(), sliceOf(screen), out, cap);
  });
  auto [at, added] = documents_.try_emplace(std::string{screen}, document);
  if (!added) {
    at->second = std::move(document);
  }
  return at->second;
}

void DocScreens::setMenuDocument(std::string_view name) {
  calls_->set_menu(link_->backend(), sliceOf(name));
}

void DocScreens::setMenuShut(bool shut) {
  calls_->set_menu_shut(link_->backend(), shut ? 1 : 0);
}

void DocScreens::reloadChanged() {
  calls_->reload_changed(link_->backend());
}

core::Result<void> DocScreens::callScript(std::string_view document, std::string_view function,
                                          std::span<const std::string> arguments) {
  std::vector<dwe_ui_slice> passed;
  passed.reserve(arguments.size());
  for (const std::string& argument : arguments) {
    passed.push_back(sliceOf(argument));
  }
  std::array<char, DocErrorBytes> error{};
  if (calls_->call_script(link_->backend(), sliceOf(document), sliceOf(function), passed.data(),
                          static_cast<std::uint32_t>(passed.size()), error.data(),
                          DocErrorBytes) == 0) {
    return failedWith(error);
  }
  return {};
}

void DocLook::resize(int width, int height) {
  calls_->resize(link_->backend(), width, height);
}

void DocLook::setScale(float scale) {
  calls_->set_scale(link_->backend(), scale);
}

float DocLook::scale() const {
  return calls_->scale(link_->backend());
}

float DocLook::dpRatio() const {
  return calls_->dp_ratio(link_->backend());
}

void DocLook::setTextFont(TextFont font) {
  calls_->set_text_font(link_->backend(), static_cast<std::uint32_t>(font));
}

TextFont DocLook::textFont() const {
  return static_cast<TextFont>(calls_->text_font(link_->backend()));
}

bool DocLook::fontsDraw(std::string_view text) const {
  return calls_->fonts_draw(link_->backend(), sliceOf(text)) != 0;
}

std::string_view DocLook::language() const {
  language_ = textFrom([this](char* out, std::uint32_t cap) {
    return calls_->language(link_->backend(), out, cap);
  });
  return language_;
}

void DocLook::refreshTexts() {
  calls_->refresh_texts(link_->backend());
}

std::vector<std::string> DocLook::offeredSkins() const {
  return linesOf(textFrom(
      [this](char* out, std::uint32_t cap) { return calls_->skins(link_->backend(), out, cap); }));
}

core::Result<void> DocLook::setSkin(std::string_view id) {
  std::array<char, DocErrorBytes> error{};
  if (calls_->set_skin(link_->backend(), sliceOf(id), error.data(), DocErrorBytes) == 0) {
    return failedWith(error);
  }
  return {};
}

std::string_view DocLook::skin() const {
  skin_ = textFrom(
      [this](char* out, std::uint32_t cap) { return calls_->skin(link_->backend(), out, cap); });
  return skin_;
}

std::vector<std::string> DocLook::checkSkinDocuments() const {
  return linesOf(textFrom([this](char* out, std::uint32_t cap) {
    return calls_->check_skin_documents(link_->backend(), out, cap);
  }));
}

void DocLook::setSmoothPictures(bool smooth) {
  calls_->set_smooth_pictures(link_->backend(), smooth ? 1 : 0);
}

void DocHud::setMinimap(const MinimapGrid& grid, std::string_view mapNameKey) {
  std::vector<std::uint8_t> cells;
  cells.reserve(grid.cells.size());
  for (const MinimapCell cell : grid.cells) {
    cells.push_back(static_cast<std::uint8_t>(cell));
  }
  const dwe_ui_minimap_picture picture = pictureOf(grid.picture);
  const dwe_ui_minimap_f made{.size = sizeof(dwe_ui_minimap_f),
                              .columns = grid.columns,
                              .rows = grid.rows,
                              .cells = cells.data(),
                              .cell_size = grid.cellSize,
                              .origin_x = grid.originX,
                              .origin_z = grid.originZ,
                              .picture = grid.picture.empty() ? nullptr : &picture};
  calls_->minimap(link_->backend(), &made, sliceOf(mapNameKey));
}

void DocHud::setMinimapMarkers(const MinimapMarker& player,
                               const std::optional<MinimapMarker>& partner,
                               std::span<const MinimapMarker> enemies,
                               std::span<const MinimapMarker> items) {
  sendMarkers(docMarkerOf, player, partner, enemies, items,
              [&](auto... markers) { calls_->markers(link_->backend(), markers...); });
}

void DocHud::setMinimapMarks(std::span<const MinimapMark> marks) {
  if (calls_->size > offsetof(dwe_ui_doc_hud_api, minimap_marks) &&
      calls_->minimap_marks != nullptr) {
    const std::vector<dwe_ui_minimap_mark> made = marksOf(marks);
    calls_->minimap_marks(link_->backend(), made.data(), static_cast<std::uint32_t>(made.size()));
  }
}

std::string DocHud::setGeneratedImage(std::string_view name, assets::Image image) {
  const dwe_ui_image made = imageOf(image);
  return textFrom([&](char* out, std::uint32_t cap) {
    return calls_->image(link_->backend(), sliceOf(name), &made, out, cap);
  });
}

void DocHud::setSplit(const ScreenSplit& split) {
  calls_->split(link_->backend(), split.gameHeight, split.panelTop, split.panelHeight);
}

void DocHud::setPanelHome(std::string_view name) {
  calls_->panel_home(link_->backend(), sliceOf(name));
}

void DocHud::setTouchFan(bool open) {
  calls_->touch_fan(link_->backend(), open ? 1 : 0);
}

core::Result<void> DocAddons::useUiAddon(const UiAddon& addon) {
  const AddonDesc desc{addon};
  std::array<char, DocErrorBytes> error{};
  if (calls_->use(link_->backend(), &desc.desc, error.data(), DocErrorBytes) == 0) {
    return failedWith(error);
  }
  return {};
}

void DocAddons::useDefaultUi() {
  calls_->use_default(link_->backend());
}

std::string_view DocAddons::uiAddon() const {
  addon_ = textFrom(
      [this](char* out, std::uint32_t cap) { return calls_->current(link_->backend(), out, cap); });
  return addon_;
}

std::size_t DocAddons::uiAddonFailures() const {
  return calls_->failures(link_->backend());
}

core::Result<void> DocAddons::addUiPlugin(const UiAddon& plugin) {
  const AddonDesc desc{plugin};
  std::array<char, DocErrorBytes> error{};
  if (calls_->add_plugin(link_->backend(), &desc.desc, error.data(), DocErrorBytes) == 0) {
    return failedWith(error);
  }
  return {};
}

void DocAddons::removeUiPlugins() {
  calls_->remove_plugins(link_->backend());
}

std::vector<std::string> DocAddons::uiPlugins() const {
  return linesOf(textFrom([this](char* out, std::uint32_t cap) {
    return calls_->plugins(link_->backend(), out, cap);
  }));
}

void DocAddons::setAddonCommandFilter(std::function<bool(std::string_view)> filter) {
  link_->store->outbox().setAddonFilter(std::move(filter));
}

std::string DocInspection::focusedElementId(std::string_view document) const {
  return textFrom([&](char* out, std::uint32_t cap) {
    return calls_->focused(link_->backend(), sliceOf(document), out, cap);
  });
}

std::string DocInspection::styleProperty(std::string_view document, std::string_view elementId,
                                         std::string_view property) const {
  return textFrom([&](char* out, std::uint32_t cap) {
    return calls_->style(link_->backend(), sliceOf(document), sliceOf(elementId), sliceOf(property),
                         out, cap);
  });
}

std::string DocInspection::elementText(std::string_view document,
                                       std::string_view elementId) const {
  return textFrom([&](char* out, std::uint32_t cap) {
    return calls_->text(link_->backend(), sliceOf(document), sliceOf(elementId), out, cap);
  });
}

bool DocInspection::elementHasClass(std::string_view document, std::string_view elementId,
                                    std::string_view className) const {
  return calls_->has_class(link_->backend(), sliceOf(document), sliceOf(elementId),
                           sliceOf(className)) != 0;
}

std::optional<UiInspection::Point> DocInspection::elementCenter(std::string_view document,
                                                                std::string_view elementId) const {
  UiInspection::Point point{.x = 0.0F, .y = 0.0F};
  if (calls_->center(link_->backend(), sliceOf(document), sliceOf(elementId), &point.x, &point.y) ==
      0) {
    return std::nullopt;
  }
  return point;
}

bool DocInspection::elementShown(std::string_view document, std::string_view elementId) const {
  return calls_->shown(link_->backend(), sliceOf(document), sliceOf(elementId)) != 0;
}

std::vector<UiInspection::TextOverflow> DocInspection::overflowingTexts() const {
  std::vector<dwe_ui_text_overflow> found(calls_->overflows(link_->backend(), nullptr, 0));
  found.resize(
      calls_->overflows(link_->backend(), found.data(), static_cast<std::uint32_t>(found.size())));
  std::vector<UiInspection::TextOverflow> made;
  made.reserve(found.size());
  for (const dwe_ui_text_overflow& each : found) {
    made.push_back({.document = std::string{each.document.data, each.document.length},
                    .element = std::string{each.element.data, each.element.length},
                    .text = std::string{each.text.data, each.text.length},
                    .box = std::string{each.box.data, each.box.length},
                    .overflow = each.overflow});
  }
  return made;
}

std::optional<UiInspection::Rect> DocInspection::elementRect(std::string_view document,
                                                             std::string_view elementId) const {
  dwe_ui_rect_f rect{};
  return rectFrom(calls_->rect(link_->backend(), sliceOf(document), sliceOf(elementId), &rect),
                  rect);
}

std::optional<UiInspection::Rect>
DocInspection::elementDrawnRect(std::string_view document, std::string_view elementId) const {
  dwe_ui_rect_f rect{};
  return rectFrom(
      calls_->drawn_rect(link_->backend(), sliceOf(document), sliceOf(elementId), &rect), rect);
}

std::vector<UiInspection::Rect> DocInspection::drawnRects(std::string_view exceptDocument) const {
  return rectsFrom([&](dwe_ui_rect_f* out, std::uint32_t cap) {
    return calls_->drawn_rects(link_->backend(), sliceOf(exceptDocument), out, cap);
  });
}

std::vector<UiInspection::Rect> DocInspection::drawnRectsIn(std::string_view document) const {
  return rectsFrom([&](dwe_ui_rect_f* out, std::uint32_t cap) {
    return calls_->drawn_rects_in(link_->backend(), sliceOf(document), out, cap);
  });
}

std::vector<UiInspection::Rect> DocInspection::drawnRectsOf(std::string_view document,
                                                            std::string_view elementId) const {
  return rectsFrom([&](dwe_ui_rect_f* out, std::uint32_t cap) {
    return calls_->drawn_rects_of(link_->backend(), sliceOf(document), sliceOf(elementId), out,
                                  cap);
  });
}

std::vector<UiInspection::Rect> DocInspection::drawnRectsAround(std::string_view document,
                                                                std::string_view elementId) const {
  return rectsFrom([&](dwe_ui_rect_f* out, std::uint32_t cap) {
    return calls_->drawn_rects_around(link_->backend(), sliceOf(document), sliceOf(elementId), out,
                                      cap);
  });
}

} // namespace dwe::ui
