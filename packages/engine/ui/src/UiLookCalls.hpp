#pragma once

#include <CoreError.hpp>
#include <UiBackendCalls.hpp>
#include <UiTextFont.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace dwe::ui {

// The setting that names the skin shown (ui.setting("ui_skin")).
inline constexpr std::string_view UiSkinSetting = "ui_skin";

// The calls UiLook forwards to the backend (Backend::look).
class LookCalls : public BackendCalls {
public:
  virtual void resize(int width, int height) = 0;
  virtual void setScale(float scale) = 0;
  [[nodiscard]] virtual float scale() const = 0;
  [[nodiscard]] virtual float dpRatio() const = 0;
  virtual void setTextFont(TextFont font) = 0;
  [[nodiscard]] virtual TextFont textFont() const = 0;
  [[nodiscard]] virtual bool fontsDraw(std::string_view text) const = 0;
  [[nodiscard]] virtual std::string_view language() const = 0;
  virtual void refreshTexts() = 0;
  [[nodiscard]] virtual std::vector<std::string> offeredSkins() const = 0;
  virtual core::Result<void> setSkin(std::string_view id) = 0;
  [[nodiscard]] virtual std::string_view skin() const = 0;
  [[nodiscard]] virtual std::vector<std::string> checkSkinDocuments() const = 0;
  virtual void setSmoothPictures(bool smooth) = 0;
};

} // namespace dwe::ui
