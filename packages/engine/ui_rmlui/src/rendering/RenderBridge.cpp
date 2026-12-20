#include "rendering/RenderBridge.hpp"

namespace dwe::ui {
namespace {

UiRenderer::Impl* gpuOf(UiRenderer* renderer) {
  return renderer == nullptr ? nullptr : &renderer->impl();
}

} // namespace

RenderBridge::RenderBridge(TextureSources& sources, UiRenderer* renderer)
    : textures_{sources, gpuOf(renderer), handles_}, draws_{gpuOf(renderer), textures_} {}

void RenderBridge::beginFrame() {
  draws_.beginFrame();
  textures_.finishSmoothings();
}

Rml::CompiledGeometryHandle RenderBridge::CompileGeometry(Rml::Span<const Rml::Vertex> vertices,
                                                          Rml::Span<const int> indices) {
  const Rml::CompiledGeometryHandle handle = handles_.take();
  draws_.compile(handle, vertices, indices);
  return handle;
}

void RenderBridge::RenderGeometry(Rml::CompiledGeometryHandle geometry, Rml::Vector2f translation,
                                  Rml::TextureHandle texture) {
  draws_.record(geometry, translation, texture);
}

void RenderBridge::ReleaseGeometry(Rml::CompiledGeometryHandle geometry) {
  draws_.release(geometry);
}

Rml::TextureHandle RenderBridge::LoadTexture(Rml::Vector2i& dimensions, const Rml::String& source) {
  return textures_.load(dimensions, source);
}

Rml::TextureHandle RenderBridge::GenerateTexture(Rml::Span<const Rml::byte> source,
                                                 Rml::Vector2i dimensions) {
  return textures_.generate(source, dimensions);
}

void RenderBridge::ReleaseTexture(Rml::TextureHandle texture) {
  textures_.release(texture);
}

void RenderBridge::EnableScissorRegion(bool enable) {
  draws_.enableScissor(enable);
}

void RenderBridge::SetScissorRegion(Rml::Rectanglei region) {
  draws_.setScissor(region);
}

void RenderBridge::SetTransform(const Rml::Matrix4f* transform) {
  draws_.setTransform(transform);
}

} // namespace dwe::ui
