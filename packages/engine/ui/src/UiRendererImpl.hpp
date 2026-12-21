#pragma once

#include <Renderer.hpp>
#include <RhiBuffer.hpp>
#include <RhiPipeline.hpp>
#include <UiDrawList.hpp>
#include <UiRenderer.hpp>

#include <cstdint>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace dwe::ui {

// Geometry the backend compiled, in GPU buffers made once when it is compiled. Dropping it goes
// through the device's deferred destruction, so frames in flight can still draw it.
struct UiGeometry {
  rhi::Buffer vertices;
  rhi::Buffer indices;
  std::uint32_t indexCount = 0;
};

// The host's handles of one kind (1, 2, ...; 0 is none). A released handle keeps its value until
// the draw list submitted after the release is replaced too, so a list that still names it draws
// what it named; only then is its slot used again.
template <typename Value>
class HandleSlots {
public:
  std::uint32_t add(Value value) {
    if (!free_.empty()) {
      const std::uint32_t handle = free_.back();
      free_.pop_back();
      slots_[handle - 1] = std::move(value);
      return handle;
    }
    slots_.push_back(std::move(value));
    return static_cast<std::uint32_t>(slots_.size());
  }
  [[nodiscard]] const Value* find(std::uint32_t handle) const {
    return handle == 0 || handle > slots_.size() ? nullptr : &slots_[handle - 1];
  }
  void release(std::uint32_t handle) {
    if (find(handle) != nullptr) {
      released_.push_back(handle);
    }
  }
  // A new draw list replaced the last one: the handles released before the last one was submitted
  // are let go.
  void settle() {
    for (const std::uint32_t handle : settling_) {
      slots_[handle - 1] = Value{};
      free_.push_back(handle);
    }
    settling_ = std::exchange(released_, {});
  }

private:
  std::vector<Value> slots_;
  std::vector<std::uint32_t> free_;
  std::vector<std::uint32_t> released_;
  std::vector<std::uint32_t> settling_;
};

struct UiRenderer::Impl {
  render::Renderer* renderer = nullptr;
  rhi::GraphicsPipeline pipeline;
  // The backend's draws of its last update; it owns them until its next one.
  UiDrawList draws{};
  HandleSlots<std::shared_ptr<const UiGeometry>> geometries;
  HandleSlots<render::TextureId> textures;
  std::map<std::string, render::TextureId, std::less<>> borrowedTextures;
  // The handles given to borrowed textures, by name; destroying one leaves the texture alone.
  std::map<std::string, std::uint32_t, std::less<>> borrowedHandles;
  std::set<std::uint32_t> borrowed;
};

} // namespace dwe::ui
