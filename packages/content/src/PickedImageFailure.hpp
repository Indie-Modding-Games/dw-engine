#pragma once

#include <PickedImageProblem.hpp>

#include <string>

namespace dwe::content {

struct PickedImageFailure {
  PickedImageProblem problem = PickedImageProblem::CannotStage;
  std::string message;
};

} // namespace dwe::content
