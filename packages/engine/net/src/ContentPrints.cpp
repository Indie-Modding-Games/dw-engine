#include <ContentPrints.hpp>

namespace dwe::net {

ContentPrint printOf(const ContentPrints& own, std::string_view id) {
  const auto found = own.find(id);
  return found == own.end() ? ContentPrint{} : found->second;
}

PrintCheck checkPrint(const ContentPrints& own, std::string_view id, std::string_view print) {
  const std::string mine = printOf(own, id).print;
  if (mine == print) {
    return PrintCheck::Same;
  }
  return mine.empty() ? PrintCheck::Missing : PrintCheck::Differs;
}

} // namespace dwe::net
