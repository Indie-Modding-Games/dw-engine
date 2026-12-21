#include <CoreMath.hpp>
#include <RenderCamera.hpp>
#include <UiRenderer.hpp>
#include <UiRendererImpl.hpp>
#include <dwe/shaders/rml.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>

namespace dwe::ui {
namespace {

constexpr std::array RmlAttributes{
    rhi::VertexAttribute{.location = 0,
                         .format = rhi::VertexFormat::Float2,
                         .offset = static_cast<std::uint32_t>(offsetof(UiVertex, position))},
    rhi::VertexAttribute{.location = 1,
                         .format = rhi::VertexFormat::Unorm8x4,
                         .offset = static_cast<std::uint32_t>(offsetof(UiVertex, colour))},
    rhi::VertexAttribute{.location = 2,
                         .format = rhi::VertexFormat::Float2,
                         .offset = static_cast<std::uint32_t>(offsetof(UiVertex, texCoord))},
};

// Mirrors Push in rml.slang.
struct RmlPush {
  glm::mat4 transform;
  glm::vec2 translation;
  std::uint32_t texture;
  std::uint32_t sharp;
};

// A scissor rectangle kept inside the target, as Vulkan requires.
rhi::Rect clampToTarget(const rhi::Rect& rect, rhi::Extent extent) {
  const auto width = static_cast<std::int64_t>(extent.width);
  const auto height = static_cast<std::int64_t>(extent.height);
  const std::int64_t left = std::clamp<std::int64_t>(rect.x, 0, width);
  const std::int64_t top = std::clamp<std::int64_t>(rect.y, 0, height);
  const std::int64_t right =
      std::clamp<std::int64_t>(std::int64_t{rect.x} + rect.width, left, width);
  const std::int64_t bottom =
      std::clamp<std::int64_t>(std::int64_t{rect.y} + rect.height, top, height);
  return {.x = static_cast<std::int32_t>(left),
          .y = static_cast<std::int32_t>(top),
          .width = static_cast<std::uint32_t>(right - left),
          .height = static_cast<std::uint32_t>(bottom - top)};
}

// The transform of a draw: its 4x4 one, or its 2D affine one (a b c d e f) as a 4x4 matrix.
glm::mat4 transformOf(const UiDrawItem& item) {
  glm::mat4 transform{1.0F};
  if ((item.flags & UiDrawXform4) != 0 && item.xform4 != nullptr) {
    std::memcpy(&transform, item.xform4, sizeof(transform));
    return transform;
  }
  const auto& affine = item.affine;
  transform[0][0] = affine[0];
  transform[0][1] = affine[1];
  transform[1][0] = affine[2];
  transform[1][1] = affine[3];
  transform[3][0] = affine[4];
  transform[3][1] = affine[5];
  return transform;
}

} // namespace

core::Result<std::unique_ptr<UiRenderer>> UiRenderer::create(render::Renderer& renderer) {
  auto pipeline = renderer.createPipeline(
      {
          .spirv = shaders::Rml,
          .vertex = {.stride = sizeof(UiVertex), .attributes = RmlAttributes},
          .blend = rhi::BlendMode::PremultipliedAlpha,
          .name = "ui",
      },
      render::Pass::Ui);
  if (!pipeline) {
    return std::unexpected{pipeline.error()};
  }
  auto impl = std::make_unique<Impl>(Impl{.renderer = &renderer,
                                          .pipeline = std::move(*pipeline),
                                          .draws = {},
                                          .geometries = {},
                                          .textures = {},
                                          .borrowedTextures = {},
                                          .borrowedHandles = {},
                                          .borrowed = {}});
  return std::unique_ptr<UiRenderer>{new UiRenderer{std::move(impl)}};
}

UiRenderer::UiRenderer(std::unique_ptr<Impl> impl) : impl_{std::move(impl)} {}

UiRenderer::~UiRenderer() = default;

std::size_t UiRenderer::drawCount() const {
  return impl_->draws.count;
}

core::Result<void> UiRenderer::bindTexture(std::string source, render::TextureId texture) {
  if (!source.starts_with("runtime/") || !impl_->renderer->textureExtent(texture)) {
    return core::fail("UI texture binding requires a runtime/ path and a live renderer texture");
  }
  if (!impl_->borrowedTextures.emplace(std::move(source), texture).second) {
    return core::fail("UI texture binding already exists");
  }
  return {};
}

void UiRenderer::draw(render::DrawContext& context) {
  if (impl_->draws.count == 0) {
    return;
  }
  rhi::CommandList& commands = context.commands();
  const rhi::Extent extent = context.extent();
  const glm::mat4 projection = render::pixelProjection(extent);
  const rhi::Rect whole{.x = 0, .y = 0, .width = extent.width, .height = extent.height};
  const render::TextureId white = impl_->renderer->whiteTexture();
  commands.bindPipeline(impl_->pipeline);
  for (const UiDrawItem& item : std::span{impl_->draws.draws, impl_->draws.count}) {
    const auto* geometry = impl_->geometries.find(item.geom);
    if (geometry == nullptr || *geometry == nullptr) {
      continue;
    }
    const rhi::Rect scissor =
        (item.flags & UiDrawScissor) != 0
            ? clampToTarget({.x = item.scissor[0],
                             .y = item.scissor[1],
                             .width = static_cast<std::uint32_t>(item.scissor[2]),
                             .height = static_cast<std::uint32_t>(item.scissor[3])},
                            extent)
            : whole;
    if (scissor.width == 0 || scissor.height == 0) {
      continue;
    }
    const render::TextureId* texture = impl_->textures.find(item.tex);
    commands.setScissor(scissor);
    commands.pushConstants(RmlPush{.transform = projection * transformOf(item),
                                   .translation = {item.translate[0], item.translate[1]},
                                   .texture = (texture != nullptr ? *texture : white).index,
                                   .sharp = (item.flags & UiDrawSharp) != 0 ? 1U : 0U});
    commands.bindVertexBuffer((*geometry)->vertices);
    commands.bindIndexBuffer((*geometry)->indices, rhi::IndexType::Uint32);
    commands.drawIndexed((*geometry)->indexCount);
  }
}

} // namespace dwe::ui
