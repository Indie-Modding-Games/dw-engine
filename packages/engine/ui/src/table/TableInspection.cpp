#include <algorithm>
#include <array>
#include <string>

#include "table/TableCalls.hpp"

namespace dwe::ui {
namespace {

constexpr std::size_t MostRects = 256;

UiInspection::Rect rectOf(const dwe_ui_rect& rect) {
  return {.left = static_cast<float>(rect.left),
          .top = static_cast<float>(rect.top),
          .right = static_cast<float>(rect.right),
          .bottom = static_cast<float>(rect.bottom)};
}

} // namespace

std::string TableInspection::elementText(std::string_view document,
                                         std::string_view elementId) const {
  const dwe_ui_dev_api* dev = link_->api().dev;
  if (dev == nullptr || dev->text == nullptr) {
    return {};
  }
  const std::string screen{document};
  const std::string id{elementId};
  std::array<char, 1024> buffer{};
  const std::uint32_t length = dev->text(link_->backend(), screen.c_str(), id.c_str(),
                                         buffer.data(), static_cast<std::uint32_t>(buffer.size()));
  return {buffer.data(), std::min<std::size_t>(length, buffer.size())};
}

std::optional<UiInspection::Rect> TableInspection::elementRect(std::string_view document,
                                                               std::string_view elementId) const {
  const dwe_ui_dev_api* dev = link_->api().dev;
  if (dev == nullptr || dev->element_rect == nullptr) {
    return std::nullopt;
  }
  const std::string screen{document};
  const std::string id{elementId};
  dwe_ui_rect rect{};
  if (dev->element_rect(link_->backend(), screen.c_str(), id.c_str(), &rect) == 0) {
    return std::nullopt;
  }
  return rectOf(rect);
}

std::optional<UiInspection::Rect>
TableInspection::elementDrawnRect(std::string_view document, std::string_view elementId) const {
  return elementRect(document, elementId);
}

std::optional<UiInspection::Point>
TableInspection::elementCenter(std::string_view document, std::string_view elementId) const {
  const std::optional<UiInspection::Rect> rect = elementRect(document, elementId);
  if (!rect) {
    return std::nullopt;
  }
  return UiInspection::Point{.x = (rect->left + rect->right) / 2.0F,
                             .y = (rect->top + rect->bottom) / 2.0F};
}

bool TableInspection::elementShown(std::string_view document, std::string_view elementId) const {
  return elementRect(document, elementId).has_value();
}

std::vector<UiInspection::Rect> TableInspection::drawnRects(std::string_view exceptDocument) const {
  const dwe_ui_dev_api* dev = link_->api().dev;
  if (dev == nullptr || dev->drawn_rects == nullptr) {
    return {};
  }
  const std::string except{exceptDocument};
  std::array<dwe_ui_rect, MostRects> rects{};
  const std::uint32_t count = dev->drawn_rects(link_->backend(), except.c_str(), rects.data(),
                                               static_cast<std::uint32_t>(rects.size()));
  std::vector<UiInspection::Rect> drawn;
  for (std::size_t at = 0; at < std::min<std::size_t>(count, rects.size()); ++at) {
    drawn.push_back(rectOf(rects.at(at)));
  }
  return drawn;
}

} // namespace dwe::ui
