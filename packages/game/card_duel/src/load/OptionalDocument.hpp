#pragma once

#include <AssetsReadById.hpp>
#include <CoreError.hpp>
#include <VirtualFileSystem.hpp>

#include <string_view>
#include <type_traits>

namespace dwe::game::card_duel {

// A document a card pack may leave out, read with `parse`; empty when no mounted pack has it.
template <class Parse>
std::invoke_result_t<Parse, std::string_view>
readOptional(const assets::VirtualFileSystem& vfs, std::string_view asset, const Parse& parse) {
  auto id = assets::AssetId::parse(asset);
  if (!id) {
    return std::unexpected{id.error()};
  }
  if (vfs.resolve(*id) == nullptr) {
    return {};
  }
  auto text = assets::readDocumentText(vfs, asset);
  if (!text) {
    return std::unexpected{text.error()};
  }
  return parse(*text);
}

} // namespace dwe::game::card_duel
