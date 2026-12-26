#include <model/ModelDrawers.hpp>

#include <algorithm>

namespace dwe::render {

namespace {

// Hands every opaque and alpha-masked primitive of the frame to `record`. A model removed after its
// instance was submitted is skipped; an additive instance draws all of it with the translucent
// ones.
template <typename Record>
void drawOpaque(const ModelDrawSource& source, DrawContext& context, Record record) {
  if (context.pass() != Pass::Scene || source.frame.prepared().empty()) {
    return;
  }
  rhi::CommandList& commands = context.commands();
  setModelViewport(commands, source.frame.camera());
  ModelRecorder recorder = source.recorder(commands);
  for (const PreparedModel& instance : source.frame.prepared()) {
    const GpuModel* model = source.models.find(instance.model);
    if (model == nullptr || instance.additive) {
      continue;
    }
    for (const GpuPrimitive& primitive : model->primitives) {
      if (!model->materials[primitive.material].blend.translucent) {
        record(recorder, *model, instance, primitive);
      }
    }
  }
}

} // namespace

void ModelOpaqueDrawer::prepare(PrepareContext& context) {
  source_.frame.prepare(context.upload());
}

void ModelOpaqueDrawer::draw(DrawContext& context) {
  drawOpaque(source_, context,
             [](ModelRecorder& recorder, const GpuModel& model, const PreparedModel& instance,
                const GpuPrimitive& primitive) { recorder.record(model, instance, primitive); });
}

void ModelAgainDrawer::draw(DrawContext& context) {
  drawOpaque(source_, context,
             [](ModelRecorder& recorder, const GpuModel& model, const PreparedModel& instance,
                const GpuPrimitive& primitive) {
               if (instance.again > 0.0F) {
                 recorder.record(
                     model, instance, primitive,
                     {.mode = rhi::BlendMode::Alpha, .alpha = instance.again, .translucent = true});
               }
             });
}

void ModelTranslucentDrawer::draw(DrawContext& context) {
  if (context.pass() != Pass::Scene || source_.frame.prepared().empty()) {
    return;
  }
  collect();
  if (scratch_.empty()) {
    return;
  }
  // View space looks down -Z: the farthest instance has the lowest z and draws first. Within an
  // instance the primitives keep their order.
  std::ranges::stable_sort(scratch_, std::ranges::less{}, &Translucent::viewDepth);
  rhi::CommandList& commands = context.commands();
  setModelViewport(commands, source_.frame.camera());
  ModelRecorder recorder = source_.recorder(commands);
  for (const Translucent& item : scratch_) {
    recorder.record(*item.model, *item.instance, *item.primitive);
  }
}

void ModelTranslucentDrawer::collect() {
  scratch_.clear();
  for (const PreparedModel& instance : source_.frame.prepared()) {
    const GpuModel* model = source_.models.find(instance.model);
    if (model == nullptr || (!model->hasTranslucent && !instance.additive)) {
      continue;
    }
    for (const GpuPrimitive& primitive : model->primitives) {
      if (instance.additive || model->materials[primitive.material].blend.translucent) {
        scratch_.push_back({.viewDepth = instance.viewDepth,
                            .model = model,
                            .instance = &instance,
                            .primitive = &primitive});
      }
    }
  }
}

} // namespace dwe::render
