#include <CoreLog.hpp>
#include <SceneGrade.hpp>

#include <renderer/StretchPass.hpp>

namespace dwe::render {

Drawer* StretchPass::drawer() {
  if (!stretch_ && !failed_) {
    auto made = SceneGrade::create(*renderer_);
    if (!made) {
      core::logError("renderer: no render scale without a post pass ({})", made.error().message);
      failed_ = true;
      return nullptr;
    }
    stretch_ = std::move(*made);
  }
  return stretch_.get();
}

} // namespace dwe::render
