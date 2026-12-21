#include <ContractText.hpp>
#include <DweUiBackend.hpp>
#include <UiHostFiles.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <vector>

#include "table/RmlUiTable.hpp"

// The RmlUi backend's C table for addons and questions about the documents: the documents
// extension's exact calls and the core table's dev group.
namespace dwe::ui::rmlui_table {
namespace {

using Rect = UiInspection::Rect;

int failedWith(const Error& error, char* out, std::uint32_t cap) {
  ui_backend::writeError(error.message, out, cap);
  return 0;
}

int useAddon(dwe_ui_backend* backend, const dwe_ui_addon_desc* desc, bool plugin, char* error,
             std::uint32_t cap) {
  const Result<UiAddon> addon = addonOf(*desc);
  if (!addon) {
    return failedWith(addon.error(), error, cap);
  }
  AddonCalls& addons = self(backend).backend().addons();
  const Result<void> used = plugin ? addons.addUiPlugin(*addon) : addons.useUiAddon(*addon);
  return used ? 1 : failedWith(used.error(), error, cap);
}

constexpr dwe_ui_doc_addons_api DocAddons{
    .size = sizeof(dwe_ui_doc_addons_api),
    .use = [](dwe_ui_backend* backend, const dwe_ui_addon_desc* addon, char* error,
              std::uint32_t cap) { return useAddon(backend, addon, false, error, cap); },
    .use_default = [](dwe_ui_backend* backend) { self(backend).backend().addons().useDefaultUi(); },
    .current =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return written(self(backend).backend().addons().uiAddon(), out, cap);
        },
    .failures =
        [](const dwe_ui_backend* backend) {
          return static_cast<std::uint32_t>(self(backend).backend().addons().uiAddonFailures());
        },
    .add_plugin = [](dwe_ui_backend* backend, const dwe_ui_addon_desc* plugin, char* error,
                     std::uint32_t cap) { return useAddon(backend, plugin, true, error, cap); },
    .remove_plugins =
        [](dwe_ui_backend* backend) { self(backend).backend().addons().removeUiPlugins(); },
    .plugins =
        [](const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
          return writtenLines(self(backend).backend().addons().uiPlugins(), out, cap);
        }};

const InspectionCalls& inspectionOf(const dwe_ui_backend* backend) {
  return self(backend).backend().inspection();
}

int rectInto(const std::optional<Rect>& rect, dwe_ui_rect_f* out) {
  if (!rect) {
    return 0;
  }
  *out = {.left = rect->left, .top = rect->top, .right = rect->right, .bottom = rect->bottom};
  return 1;
}

std::uint32_t rectsInto(const std::vector<Rect>& rects, dwe_ui_rect_f* out, std::uint32_t cap) {
  const std::size_t shown = out == nullptr ? 0U : std::min<std::size_t>(rects.size(), cap);
  for (std::size_t at = 0; at < shown; ++at) {
    rectInto(rects[at], &out[at]);
  }
  return static_cast<std::uint32_t>(rects.size());
}

std::uint32_t overflows(const dwe_ui_backend* backend, dwe_ui_text_overflow* out,
                        std::uint32_t cap) {
  std::vector<UiInspection::TextOverflow>& found = self(backend).overflows();
  found = inspectionOf(backend).overflowingTexts();
  const std::size_t shown = out == nullptr ? 0U : std::min<std::size_t>(found.size(), cap);
  for (std::size_t at = 0; at < shown; ++at) {
    out[at] = {.document = sliceOf(found[at].document),
               .element = sliceOf(found[at].element),
               .text = sliceOf(found[at].text),
               .box = sliceOf(found[at].box),
               .overflow = found[at].overflow};
  }
  return static_cast<std::uint32_t>(found.size());
}

int center(const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element, float* x,
           float* y) {
  const std::optional<UiInspection::Point> point =
      inspectionOf(backend).elementCenter(viewOf(document), viewOf(element));
  if (!point) {
    return 0;
  }
  *x = point->x;
  *y = point->y;
  return 1;
}

constexpr dwe_ui_doc_inspect_api DocInspect{
    .size = sizeof(dwe_ui_doc_inspect_api),
    .focused =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, char* out, std::uint32_t cap) {
          return written(inspectionOf(backend).focusedElementId(viewOf(document)), out, cap);
        },
    .style =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_slice property, char* out, std::uint32_t cap) {
          return written(inspectionOf(backend).styleProperty(viewOf(document), viewOf(element),
                                                             viewOf(property)),
                         out, cap);
        },
    .text =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element, char* out,
           std::uint32_t cap) {
          return written(inspectionOf(backend).elementText(viewOf(document), viewOf(element)), out,
                         cap);
        },
    .has_class =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_slice name) {
          return inspectionOf(backend).elementHasClass(viewOf(document), viewOf(element),
                                                       viewOf(name))
                     ? 1
                     : 0;
        },
    .center = center,
    .shown =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element) {
          return inspectionOf(backend).elementShown(viewOf(document), viewOf(element)) ? 1 : 0;
        },
    .overflows = overflows,
    .rect =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_rect_f* out) {
          return rectInto(inspectionOf(backend).elementRect(viewOf(document), viewOf(element)),
                          out);
        },
    .drawn_rect =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_rect_f* out) {
          return rectInto(inspectionOf(backend).elementDrawnRect(viewOf(document), viewOf(element)),
                          out);
        },
    .drawn_rects =
        [](const dwe_ui_backend* backend, dwe_ui_slice except, dwe_ui_rect_f* out,
           std::uint32_t cap) {
          return rectsInto(inspectionOf(backend).drawnRects(viewOf(except)), out, cap);
        },
    .drawn_rects_in =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_rect_f* out,
           std::uint32_t cap) {
          return rectsInto(inspectionOf(backend).drawnRectsIn(viewOf(document)), out, cap);
        },
    .drawn_rects_of =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_rect_f* out, std::uint32_t cap) {
          return rectsInto(inspectionOf(backend).drawnRectsOf(viewOf(document), viewOf(element)),
                           out, cap);
        },
    .drawn_rects_around =
        [](const dwe_ui_backend* backend, dwe_ui_slice document, dwe_ui_slice element,
           dwe_ui_rect_f* out, std::uint32_t cap) {
          return rectsInto(
              inspectionOf(backend).drawnRectsAround(viewOf(document), viewOf(element)), out, cap);
        }};

int coreUse(dwe_ui_backend* backend, const char* folder, std::uint32_t length, char* error,
            std::uint32_t cap) {
  const std::string name{viewOf(folder, length)};
  const auto manifest = AssetId::parse(name + "/" + std::string{UiAddonManifest});
  if (!manifest) {
    return failedWith(manifest.error(), error, cap);
  }
  const HostFiles files{self(backend).host()};
  const Result<HostBytes> bytes = files.borrow(*manifest);
  if (!bytes) {
    return failedWith(bytes.error(), error, cap);
  }
  const Result<UiAddon> addon = parseUiAddon(bytes->text(), name);
  if (!addon) {
    return failedWith(addon.error(), error, cap);
  }
  const Result<void> used = self(backend).backend().addons().useUiAddon(*addon);
  return used ? 1 : failedWith(used.error(), error, cap);
}

constexpr dwe_ui_addon_api CoreAddons{
    .size = sizeof(dwe_ui_addon_api), .use = coreUse, .use_default = [](dwe_ui_backend* backend) {
      self(backend).backend().addons().useDefaultUi();
    }};

dwe_ui_rect wholeRect(const Rect& rect) {
  return {.left = static_cast<std::int32_t>(std::lround(rect.left)),
          .top = static_cast<std::int32_t>(std::lround(rect.top)),
          .right = static_cast<std::int32_t>(std::lround(rect.right)),
          .bottom = static_cast<std::int32_t>(std::lround(rect.bottom))};
}

std::uint32_t overflowingJson(const dwe_ui_backend* backend, char* out, std::uint32_t cap) {
  std::string json = "[";
  for (const UiInspection::TextOverflow& found : inspectionOf(backend).overflowingTexts()) {
    json += std::format(
        "{}{{\"document\":{},\"element\":{},\"text\":{},\"box\":{},\"overflow\":{}}}",
        json.size() > 1 ? "," : "", jsonString(found.document), jsonString(found.element),
        jsonString(found.text), jsonString(found.box), found.overflow);
  }
  return written(json + "]", out, cap);
}

int coreEval(dwe_ui_backend* backend, const char* screen, const char* function,
             const char* argument, char* error, std::uint32_t cap) {
  const std::string passed{viewOf(argument)};
  const std::vector<std::string> arguments =
      passed.empty() ? std::vector<std::string>{} : std::vector<std::string>{passed};
  const Result<void> called =
      self(backend).backend().screens().callScript(viewOf(screen), viewOf(function), arguments);
  return called ? 1 : failedWith(called.error(), error, cap);
}

constexpr dwe_ui_dev_api CoreDev{
    .size = sizeof(dwe_ui_dev_api),
    .reload_changed =
        [](dwe_ui_backend* backend) { self(backend).backend().screens().reloadChanged(); },
    .element_rect =
        [](const dwe_ui_backend* backend, const char* screen, const char* id, dwe_ui_rect* out) {
          const std::optional<Rect> rect =
              inspectionOf(backend).elementRect(viewOf(screen), viewOf(id));
          if (rect) {
            *out = wholeRect(*rect);
          }
          return rect ? 1 : 0;
        },
    .drawn_rects =
        [](const dwe_ui_backend* backend, const char* except, dwe_ui_rect* out, std::uint32_t cap) {
          const std::vector<Rect> rects = inspectionOf(backend).drawnRects(viewOf(except));
          const std::size_t shown = out == nullptr ? 0U : std::min<std::size_t>(rects.size(), cap);
          for (std::size_t at = 0; at < shown; ++at) {
            out[at] = wholeRect(rects[at]);
          }
          return static_cast<std::uint32_t>(rects.size());
        },
    .text =
        [](const dwe_ui_backend* backend, const char* screen, const char* id, char* out,
           std::uint32_t cap) {
          return written(inspectionOf(backend).elementText(viewOf(screen), viewOf(id)), out, cap);
        },
    .overflowing_texts = overflowingJson,
    .eval = coreEval};

} // namespace

const dwe_ui_doc_addons_api& documentAddons() {
  return DocAddons;
}

const dwe_ui_doc_inspect_api& documentInspect() {
  return DocInspect;
}

const dwe_ui_addon_api& coreAddons() {
  return CoreAddons;
}

const dwe_ui_dev_api& coreDev() {
  return CoreDev;
}

} // namespace dwe::ui::rmlui_table
