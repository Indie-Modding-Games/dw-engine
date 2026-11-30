#pragma once

#include <dwe/content/picked_image_problem.hpp>

#include <string>

namespace dwe::content {

struct PickedImageFailure {
  PickedImageProblem problem = PickedImageProblem::CannotStage;
  std::string message;
};

} // namespace dwe::content
