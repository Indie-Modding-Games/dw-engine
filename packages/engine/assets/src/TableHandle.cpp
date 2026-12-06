#include <TableHandle.hpp>

namespace dwe::assets {

CompositionGeneration CompositionGeneration::fresh() {
  return CompositionGeneration{std::make_shared<const Token>()};
}

} // namespace dwe::assets
