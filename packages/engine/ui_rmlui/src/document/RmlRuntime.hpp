#pragma once

#include <ScriptVm.hpp>
#include <UiBackend.hpp>
#include <UiBackendEntry.hpp>
#include <UiHostTypes.hpp>

#include <RmlUi/Core/Context.h>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <string_view>

#include "code_trust.hpp"
#include "fonts/UiFonts.hpp"
#include "original_box.hpp"
#include "rendering/RenderBridge.hpp"
#include "rml_interfaces.hpp"
#include "scripting/Scripting.hpp"

namespace dwe::ui {

// The name of the RmlUi context the documents live in.
inline constexpr std::string_view UiContextName = "dwe";

// RmlUi and what the UI installs in it: the clock, the files (judged by the code trust), the
// textures and their sources, the documents' Lua, the fonts, the original look's box border
// (`decorator: original-box`, which outlives Rml::Shutdown as the font engine does) and the
// context the documents live in.
struct RmlRuntime {
  RmlRuntime(const BackendDesc& desc, std::unique_ptr<script::ScriptVm> scripts)
      : vm{std::move(scripts)}, system{*desc.host}, trust{*desc.host}, files{*desc.host, trust},
        sources{desc.host->files}, render{sources, desc.host->gfx, desc.host->log},
        fonts{desc.host->log} {}

  // Installs the interfaces, starts RmlUi and registers the original box's decorator.
  [[nodiscard]] Result<void> start();
  // Gives an image the app made a new source, in place of the one it had (Ui::setGeneratedImage).
  std::string setGeneratedImage(std::string_view name, Image image);

  std::unique_ptr<script::ScriptVm> vm;
  SystemInterface system;
  CodeTrust trust;
  FileInterface files;
  TextureSources sources;
  RenderBridge render;
  std::unique_ptr<Scripting> scripting;
  UiFonts fonts;
  std::unique_ptr<OriginalBoxInstancer> originalBox;
  Rml::Context* context = nullptr;
  // The images the app made: the source each name shows now.
  std::map<std::string, std::string, std::less<>> appImages;
  int appImageGeneration = 0;
};

} // namespace dwe::ui
