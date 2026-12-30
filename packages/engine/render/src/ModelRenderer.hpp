#pragma once

#include <CoreError.hpp>
#include <CoreMath.hpp>
#include <ModelData.hpp>
#include <RenderCamera.hpp>
#include <RenderDrawer.hpp>
#include <Renderer.hpp>
#include <RhiPipeline.hpp>
#include <SlotMap.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

struct ModelParts;
class UpscaleCache;

// A light that shines the same way everywhere: the direction it travels, in world space, and its
// color.
struct DirectionalLight {
  glm::vec3 direction{0.0F, -1.0F, 0.0F};
  glm::vec3 color{0.0F};
};

// How models are lit, as the original lit them: an ambient color plus three directional lights (a
// map's lights). A sum of 1 leaves a texel as it is; more brightens it, up to twice.
struct ModelLighting {
  std::array<DirectionalLight, 3> lights{};
  glm::vec3 ambient{1.0F};
};

// A neutral light for tools and viewers: soft ambient and a key light from above and in front.
ModelLighting defaultModelLighting();

// A model added to a ModelRenderer: its slot and the slot's generation, so a handle kept after
// remove() never reaches a model added later in the same slot.
using ModelHandle = SlotKey;

// One model drawn once this frame: where (world transform) and in what pose (one matrix per joint
// of its skin, as animation::computeJointMatrices gives them; the model's rest pose when empty).
struct ModelInstance {
  ModelHandle model;
  glm::mat4 world{1.0F};
  std::span<const glm::mat4> joints;
  // Multiplies every material's base colour (the battle effects' object colours).
  glm::vec4 tint{1.0F};
  // Moves each texel that is not black this fraction of the way to white, per channel, before the
  // tint and the light: the original brightening a model's palette (evl.c:
  // EVL_brightenDigimonClut).
  glm::vec3 lift{0.0F};
  // How much of its hue each texel loses before the tint, 0 to 1: colours seen in a dim light.
  float pale = 0.0F;
  // Lights the edges of the model that face this way in the window, to the right and up, as
  // strongly as it is long, 0 to 1 (render::rimSide).
  glm::vec2 rim{0.0F};
  // Moves every texel coordinate by this many texels of each material's image, the image repeating
  // (the battle effects' UV animations, battle_effect.c: BTL_offsetEFEPrimitiveUVs).
  glm::vec2 texelOffset{0.0F};
  // How strongly again() draws it a second time, 0 to 1.
  float again = 0.0F;
  // Draws every material semi-transparent and added to what is behind (B + F), whatever its own
  // blend: a scene making a whole model a glow (endi.c: ENDI_setModelSemiTrans).
  bool additive = false;
};

// How a material is blended, from its alpha mode and the original's semi-transparency equation.
struct MaterialBlend {
  rhi::BlendMode mode = rhi::BlendMode::Opaque;
  // The alpha the equation uses: 0.5 makes Alpha the original's average, 0.25 makes Additive B +
  // F/4.
  float alpha = 1.0F;
  // Semi-transparent materials draw after the opaque ones, back to front, without writing depth.
  bool translucent = false;
};

MaterialBlend materialBlend(const assets::ModelMaterial& material);

// How the models' textures are sampled (an engine improvement, the setting texture_filter;
// docs/architecture/render.md). None changes a model's shape, size or animation.
enum class TextureFilter : std::uint8_t {
  // The original's texels, each a sharp square.
  Nearest,
  // Blended between texels, with mip maps (trilinear) and anisotropic filtering for textures seen
  // small or at an angle. Transparent texels take their drawn neighbours' colour, so no dark
  // fringe comes in at cut-out edges.
  Smooth,
  // Smooth, on the textures doubled at load by HD scenery's edge-directed upscaler
  // (scenery_upscale.hpp; alpha too, so cut-out edges are smooth lines): sharper lines inside a
  // texture than blending alone.
  Upscaled,
};

// Draws models in the scene pass: uploads each model once (vertices and indices in one buffer,
// textures in the bindless table) and draws the instances submitted for the frame with the camera
// and the lighting, skinned on the GPU (ADR 0021).
//
// It draws through two drawers, both for FrameDesc::scene: opaque() draws the opaque and
// alpha-masked primitives, and translucent() the semi-transparent ones, sorted back to front per
// instance by its origin's view-space depth, without writing depth. A game puts other scene drawers
// between them (background, opaque models, map layers, translucent models): the translucent parts
// must blend over everything opaque. opaque() must come first: its prepare() takes the instances
// submitted so far and uploads the frame's joints, and translucent() draws from what it prepared.
class ModelRenderer {
public:
  // The renderer must outlive the model renderer.
  static core::Result<std::unique_ptr<ModelRenderer>> create(Renderer& renderer);
  ~ModelRenderer();

  // Uploads a model; the data may be dropped afterwards. For load time: the vertices and indices go
  // up in one upload that waits for the GPU, while the textures are queued
  // (Renderer::queueTexture), so call it between frames for the model to draw in the next one.
  core::Result<ModelHandle> add(const assets::ModelData& model);
  // Frees a model and its textures. Its handle, and every copy of it, is rejected from then on.
  void remove(ModelHandle model);
  // Replaces a region of one of the model's images (its index in ModelData::images) with RGBA8
  // pixels (region.width * region.height * 4 bytes), queued like Renderer::queueTextureUpdate: the
  // frames after see it. Fails for a handle that is not live or an image the model lacks.
  core::Result<void> updateImage(ModelHandle model, std::size_t image, const rhi::Rect& region,
                                 std::span<const std::byte> pixels);
  // Changes how textures are sampled (TextureFilter; Upscaled by default) and uploads every
  // loaded model's textures again for it: they draw so from the next frames.
  void setTextureFilter(TextureFilter filter);
  [[nodiscard]] TextureFilter textureFilter() const;
  // Where upscaled textures are kept between runs (nothing: upscaled at every load).
  void setUpscaleCache(std::shared_ptr<const UpscaleCache> cache);
  // For models loaded while the game runs (the status portrait, the field): with Upscaled, a
  // model's textures go up smooth at once and are doubled on a thread of their own (a
  // TextureUpscaleJob), taken by pollTextures() once ready, so the upscale never holds a frame.
  // Off by default: add() uploads them upscaled, which is fine under a load's fade. Set it before
  // the first model.
  void setUpscaleInBackground(bool on);
  // Uploads the textures the background upscales finished (setUpscaleInBackground): the frames
  // after draw with them. Call it between frames, before submitting.
  void pollTextures();

  void setCamera(const Camera& camera);
  void setLighting(const ModelLighting& lighting);
  [[nodiscard]] const ModelLighting& lighting() const;
  // Draws the instance in the next frame; false (and nothing drawn) for a handle that is not live.
  // The joints are copied.
  bool submit(const ModelInstance& instance);
  // Forgets the instances submitted so far. The next frame takes them (opaque().prepare()), but a
  // frame that is not drawn (a minimised window) takes nothing: call this before submitting each
  // frame's instances.
  void clear();

  // The drawers for FrameDesc::scene, opaque first.
  [[nodiscard]] Drawer& opaque();
  [[nodiscard]] Drawer& translucent();
  // Optional, after something drawn over the models without depth (a mist): the opaque primitives
  // of the instances that ask for it once more, blended by ModelInstance::again, so that they stay
  // readable where nothing solid hides them.
  [[nodiscard]] Drawer& again();

private:
  explicit ModelRenderer(std::unique_ptr<ModelParts> parts);

  std::unique_ptr<ModelParts> parts_;
};

} // namespace dwe::render
