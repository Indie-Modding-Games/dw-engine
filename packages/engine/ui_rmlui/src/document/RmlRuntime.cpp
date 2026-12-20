#include "document/RmlRuntime.hpp"

#include <UiHostTypes.hpp>

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/Factory.h>

#include <format>
#include <utility>

namespace dwe::ui {

Result<void> RmlRuntime::start() {
  Rml::SetSystemInterface(&system);
  Rml::SetFileInterface(&files);
  Rml::SetRenderInterface(&render);
  if (!Rml::Initialise()) {
    return fail("could not start RmlUi");
  }
  originalBox = std::make_unique<OriginalBoxInstancer>();
  Rml::Factory::RegisterDecoratorInstancer(OriginalBoxDecorator, originalBox.get());
  return {};
}

std::string RmlRuntime::setGeneratedImage(std::string_view name, Image image) {
  if (const auto shown = appImages.find(name); shown != appImages.end()) {
    Rml::ReleaseTexture(shown->second);
    sources.dropGenerated(shown->second.substr(GeneratedPrefix.size()));
    appImages.erase(shown);
  }
  const std::string generated = std::format("{}/{}", name, ++appImageGeneration);
  std::string source = std::string{GeneratedPrefix} + generated;
  sources.setGenerated(generated, std::move(image));
  appImages.emplace(std::string{name}, source);
  return source;
}

} // namespace dwe::ui
