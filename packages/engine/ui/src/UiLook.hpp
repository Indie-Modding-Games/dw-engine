#pragma once

#include <CoreError.hpp>
#include <UiBackendCalls.hpp>
#include <UiTextFont.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::render {
class UpscaleCache;
} // namespace dwe::render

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
  virtual void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache) = 0;
};

// How the Ui looks: its size and scale, its skin, its fonts and the language of its texts.
class UiLook {
public:
  // Resizes the UI to the window, in pixels.
  void resize(int width, int height);

  // The range of the player's UI scale option.
  static constexpr float MinScale = 0.5F;
  static constexpr float MaxScale = 3.0F;

  // Changes the player's UI scale option (1 = default). Values outside [MinScale, MaxScale] are
  // clamped to it; a value that is not a number is ignored.
  void setScale(float scale);
  [[nodiscard]] float scale() const;

  // Pixels per dp: the window's height against the 720 pixels the UI is designed at (its width
  // against 960 when that is smaller), times the scale option.
  [[nodiscard]] float dpRatio() const;

  // Changes what "original look" text (font-family original-look, ui/fonts/original_look.yaml)
  // draws with, and lays out and draws the documents again with it. Without the original bitmap
  // font in the packs, the original choice draws with the modern font.
  void setTextFont(TextFont font);
  // The player's choice; the packs' default until one is made.
  [[nodiscard]] TextFont textFont() const;
  [[nodiscard]] bool fontsDraw(std::string_view text) const;
  [[nodiscard]] std::string_view language() const;

  // Shows every text again after the catalog's language changed: the elements with a
  // TextKeyAttribute, the map's name, and whatever the shown documents' on_language handlers write.
  void refreshTexts();

  // The ids of the skins the player picks from (ui/skins/<id>/skin.yaml, a mod adds one by adding
  // its folder), without the hidden ones.
  [[nodiscard]] std::vector<std::string> offeredSkins() const;

  // Gives every document the look of a skin at once: documents keep their state, focus and scripts,
  // and only a screen whose document the skin replaces loads again. Starts with the packs' default
  // (ui/ui_skin.yaml). Fails, keeping the look, for a skin the packs do not offer.
  core::Result<void> setSkin(std::string_view id);
  // The skin shown; empty when the packs offer none.
  [[nodiscard]] std::string_view skin() const;
  // The documents the skin shown puts classes on (document_classes) that are not loaded, each
  // logged as a warning. The game calls it once its documents are loaded; a switch checks again,
  // unless no document is loaded yet.
  [[nodiscard]] std::vector<std::string> checkSkinDocuments() const;

  // Whether the skins' pictures that may be smoothed (skin.yaml `upscale: smooth`, the title's) are
  // drawn smoothed by the texture upscaler, as the field's models are with the texture filter
  // «upscaled». Every document takes the change at once. Off until set.
  void setSmoothPictures(bool smooth);
  // Where smoothed pictures keep their upscaled pixels, so each is upscaled once.
  void setUpscaleCache(std::shared_ptr<const render::UpscaleCache> cache);

protected:
  explicit UiLook(LookCalls& calls) : calls_{calls} {}

private:
  LookCalls& calls_;
};

} // namespace dwe::ui
