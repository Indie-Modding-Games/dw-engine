#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <set>
#include <string>
#include <utility>

#include "exe/TableReferences.hpp"

namespace dwe::formats::exe {

using core::YamlNode;

namespace {

using yaml::null;
using yaml::number;
using yaml::quoted;

} // namespace

YamlNode digimonDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.digimonData.size(); ++i) {
    const DigimonPara& para = tables.digimonData[i];
    const std::string where = std::format("DIGIMON_DATA[{}]", i);
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().digimon[i]));
    node.set("index", number(i));
    node.set("name", refs.text(para.name, where));
    node.set("file_name", i < tables.digimonFileNames.size()
                              ? refs.text(tables.digimonFileNames[i],
                                          std::format("PTR_DIGIMON_FILE_NAMES[{}]", i))
                              : null());
    node.set("bone_count", number(para.boneCount));
    node.set("radius", number(para.radius));
    node.set("height", number(para.height));
    node.set("type", number(para.type));
    node.set("level", number(para.level));
    YamlNode special = YamlNode::sequence();
    for (const std::uint8_t value : para.special) {
      special.append(value == NoneU8 ? null() : number(value));
    }
    node.set("special", std::move(special));
    node.set("drop_item",
             refs.reference<std::uint8_t>(refs.ids().items, para.dropItem, NoneU8, where));
    node.set("drop_chance", number(para.dropChance));
    YamlNode moveList = YamlNode::sequence();
    for (const std::uint8_t move : para.moves) {
      moveList.append(refs.reference<std::uint8_t>(refs.ids().moves, move, NoneU8, where));
    }
    node.set("moves", std::move(moveList));
    if (i < tables.conditionFxOffsets.size()) {
      const auto& point = tables.conditionFxOffsets[i];
      YamlNode conditionFx = YamlNode::mapping();
      conditionFx.set("node", number(point[3]));
      YamlNode offset = YamlNode::sequence();
      for (std::size_t axis = 0; axis < 3; ++axis) {
        offset.append(number(point.at(axis)));
      }
      conditionFx.set("offset", std::move(offset));
      node.set("condition_fx", std::move(conditionFx));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("digimon", std::move(list));
  return root;
}
YamlNode skeletonsDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.digimonSkeletons.size() && i < refs.ids().digimon.size();
       ++i) {
    YamlNode node = YamlNode::mapping();
    node.set("digimon", quoted(refs.ids().digimon[i]));
    node.set("index", number(i));
    YamlNode bones = YamlNode::sequence();
    for (const SkeletonBone& bone : tables.digimonSkeletons[i]) {
      YamlNode boneNode = YamlNode::mapping();
      boneNode.set("object", number(bone.objIndex));
      boneNode.set("parent", number(bone.parentIndex));
      bones.append(std::move(boneNode));
    }
    node.set("bones", std::move(bones));
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("skeletons", std::move(list));
  return root;
}
YamlNode movesDocument(const ExecutableTables& tables, TableReferences& refs) {
  YamlNode list = YamlNode::sequence();
  for (std::size_t i = 0; i < tables.moveData.size(); ++i) {
    const Move& move = tables.moveData[i];
    YamlNode node = YamlNode::mapping();
    node.set("id", quoted(refs.ids().moves[i]));
    node.set("index", number(i));
    node.set("name", i < tables.moveNames.size()
                         ? refs.text(tables.moveNames[i], std::format("MOVE_NAMES[{}]", i))
                         : null());
    node.set("distance", number(move.distance));
    node.set("power", number(move.power));
    node.set("mp_cost", number(move.mpCost));
    node.set("iframes", number(move.iframes));
    node.set("range", number(move.range));
    node.set("special", number(move.special));
    node.set("status", number(move.status));
    node.set("accuracy", number(move.accuracy));
    node.set("status_chance", number(move.statusChance));
    node.set("unknown_0d", number(move.unknown0D));
    node.set("unknown_0e", number(move.unknown0E));
    node.set("unknown_0f", number(move.unknown0F));
    if (i < tables.moveLearnChances.size()) {
      YamlNode chances = YamlNode::sequence();
      for (const std::uint8_t chance : tables.moveLearnChances[i]) {
        chances.append(number(chance));
      }
      node.set("learn_chances", std::move(chances));
    }
    list.append(std::move(node));
  }
  YamlNode root = YamlNode::mapping();
  root.set("moves", std::move(list));
  return root;
}

} // namespace dwe::formats::exe
