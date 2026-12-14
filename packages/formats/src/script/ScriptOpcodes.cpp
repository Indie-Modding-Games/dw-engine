#include "script/ScriptOpcodes.hpp"

#include <algorithm>
#include <initializer_list>

namespace dwe::formats::script::disassembly {

namespace {

using enum ArgumentKind;

constexpr OpcodeInfo op(std::uint8_t code, std::string_view name, FlowRole flow,
                        std::initializer_list<Field> fields) {
  OpcodeInfo info{.code = code, .name = name, .flow = flow, .fieldCount = fields.size()};
  std::ranges::copy(fields, info.fields.begin());
  return info;
}

constexpr Field pad() {
  return {.kind = Pad, .name = ""};
}
constexpr Field u8(std::string_view name) {
  return {.kind = U8, .name = name};
}
constexpr Field u16(std::string_view name) {
  return {.kind = U16, .name = name};
}
constexpr Field s16(std::string_view name) {
  return {.kind = S16, .name = name};
}
constexpr Field s32(std::string_view name) {
  return {.kind = S32, .name = name};
}
constexpr Field pstat(std::string_view name = "pstat") {
  return {.kind = Pstat, .name = name};
}
constexpr Field trigger() {
  return {.kind = Trigger, .name = "trigger"};
}
constexpr Field entity(std::string_view name = "entity") {
  return {.kind = Entity, .name = name};
}
constexpr Field species(std::string_view name) {
  return {.kind = Species, .name = name};
}
constexpr Field label() {
  return {.kind = Label, .name = "target"};
}
constexpr Field wideSpecies(std::string_view name) {
  return {.kind = WideSpecies, .name = name};
}
constexpr Field wideRegister(std::string_view name = "register") {
  return {.kind = WideRegister, .name = name};
}

constexpr OpcodeInfo extended(std::uint8_t code, std::string_view name, FlowRole flow,
                              std::initializer_list<Field> fields) {
  OpcodeInfo info = op(code, name, flow, fields);
  info.extended = true;
  return info;
}

// The opcodes tickScript dispatches (0x10-0x3F, 0x46-0x58, 0x5A-0x5F, 0x64-0x7E, 0xFB-0xFF), named
// after include/dw/script.h. The layouts are the fixed operands; SET_SELECTION, SWITCH, IF,
// SHOW_TEXTBOX and DATA go on with variable parts that decodeInstruction reads.
constexpr std::array Opcodes = {
    op(0x10, "set_selection", FlowRole::Selection, {u8("count")}),
    op(0x11, "unused_11", FlowRole::Plain, {}),
    op(0x12, "unused_12", FlowRole::Plain, {pad()}),
    op(0x13, "jump_and_link", FlowRole::Call, {pad(), label()}),
    op(0x14, "jump_to_file_and_link", FlowRole::FileCall, {pad(), u16("script"), u16("section")}),
    op(0x15, "jump_return", FlowRole::Return, {pad()}),
    op(0x16, "jump_to", FlowRole::Jump, {pad(), label()}),
    op(0x17, "jump_to_file", FlowRole::FileJump, {pad(), u16("script"), u16("section")}),
    op(0x18, "switch", FlowRole::Switch, {pstat(), u16("count")}),
    op(0x19, "if", FlowRole::If, {pad()}),
    op(0x1A, "show_textbox", FlowRole::Plain, {pad()}),
    op(0x1B, "set_dialog_owner", FlowRole::Plain, {entity()}),
    op(0x1C, "set_trigger", FlowRole::Plain, {pad(), trigger()}),
    op(0x1D, "unset_trigger", FlowRole::Plain, {pad(), trigger()}),
    op(0x1E, "set_pstat", FlowRole::Plain, {pad(), pstat(), u8("value")}),
    op(0x1F, "add_to_pstat", FlowRole::Plain, {pad(), pstat(), u8("value")}),
    op(0x20, "reduce_pstat", FlowRole::Plain, {pad(), pstat(), u8("value")}),
    op(0x21, "store_map_id", FlowRole::Plain, {pstat()}),
    op(0x22, "store_digimon_type", FlowRole::Plain, {pstat()}),
    op(0x23, "set_inventory_size", FlowRole::Plain, {u8("size")}),
    op(0x24, "store_random", FlowRole::Plain, {pad(), pstat(), u8("max")}),
    op(0x25, "store_date", FlowRole::Plain, {pstat()}),
    op(0x26, "set_textbox_size", FlowRole::Plain, {entity(), u8("columns"), u8("rows")}),
    op(0x27, "fadeout_hud", FlowRole::Plain, {u8("box")}),
    op(0x28, "give_item", FlowRole::Plain, {pad(), u8("item"), u8("amount")}),
    op(0x29, "remove_item", FlowRole::Plain, {pad(), u8("item"), u8("amount")}),
    op(0x2A, "add_money", FlowRole::Plain, {pad(), s32("amount")}),
    op(0x2B, "reduce_money", FlowRole::Plain, {pad(), s32("amount")}),
    op(0x2C, "compare_date", FlowRole::Plain,
       {pstat(), trigger(), u8("compare"), u8("year"), u8("day"), u8("hour"), u8("minute"), pad()}),
    op(0x2D, "learn_move", FlowRole::Plain, {u8("move")}),
    op(0x2E, "unused_2e", FlowRole::Plain, {u8("unknown01")}),
    op(0x2F, "give_card", FlowRole::Plain, {u8("card")}),
    op(0x30, "take_card", FlowRole::Plain, {u8("card")}),
    op(0x31, "set_merit", FlowRole::Plain, {pad(), u16("merit")}),
    op(0x32, "add_merit", FlowRole::Plain, {pad(), u16("merit")}),
    op(0x33, "reduce_merit", FlowRole::Plain, {pad(), u16("merit")}),
    op(0x34, "set_stat", FlowRole::Plain, {u8("stat"), u16("value")}),
    op(0x35, "add_stat", FlowRole::Plain, {u8("stat"), u16("value")}),
    op(0x36, "reduce_stat", FlowRole::Plain, {u8("stat"), u16("value")}),
    op(0x37, "advance_to_date_at", FlowRole::Plain, {pstat()}),
    op(0x38, "add_minutes_to_date_at", FlowRole::Plain, {pstat(), s32("minutes")}),
    op(0x39, "add_minutes_to_date_at_2", FlowRole::Plain, {pstat(), s32("minutes")}),
    op(0x3A, "unused_3a", FlowRole::Plain, {pad(), u8("unknown02"), u8("unknown03")}),
    op(0x3B, "unused_3b", FlowRole::Plain, {pad(), u8("unknown02"), u8("unknown03")}),
    op(0x3C, "unused_3c", FlowRole::Plain, {pad(), u8("unknown02"), u8("unknown03")}),
    op(0x3D, "unused_3d", FlowRole::Plain, {u8("unknown01")}),
    op(0x3E, "unused_3e", FlowRole::Plain, {u8("unknown01")}),
    op(0x3F, "store_digimon_value", FlowRole::Plain,
       {pad(), pstat("source"), pstat("destination")}),
    op(0x46, "load_digimon", FlowRole::Plain, {species("digimon")}),
    op(0x47, "set_digimon", FlowRole::Plain, {u8("digimon"), u8("slot"), u8("autotalk")}),
    op(0x48, "unload_entity", FlowRole::Plain, {entity()}),
    op(0x49, "call_digimon_routine", FlowRole::Plain, {u8("routine")}),
    op(0x4A, "wait_for_entity", FlowRole::Plain, {entity()}),
    op(0x4B, "warp_to", FlowRole::MapChange, {u8("screen"), u8("exit"), u8("section")}),
    op(0x4C, "entity_look_at_entity", FlowRole::Plain, {pad(), entity(), entity("target_entity")}),
    op(0x4D, "entity_set_rotation", FlowRole::Plain, {entity(), s16("rotation")}),
    op(0x4E, "entity_walk_to", FlowRole::Plain,
       {entity(), s16("x"), s16("z"), u8("animation"), u8("unknown07")}),
    op(0x4F, "move_camera_to", FlowRole::Plain, {u8("speed"), s16("x"), s16("z")}),
    op(0x50, "move_camera_to_entity", FlowRole::Plain, {pad(), entity(), u8("speed")}),
    op(0x51, "entity_walk_to_entity", FlowRole::Plain,
       {entity(), u8("animation"), entity("target_entity")}),
    op(0x52, "entity_walk_to_with_camera", FlowRole::Plain,
       {entity(), s16("x"), s16("z"), u8("animation"), u8("unknown07")}),
    op(0x53, "entity_walk_to_entity_with_camera", FlowRole::Plain,
       {entity(), u8("animation"), entity("target_entity")}),
    op(0x54, "reset_entity_origin", FlowRole::Plain, {entity()}),
    op(0x55, "set_textbox_origin", FlowRole::Plain, {pad(), s16("x"), s16("y"), s16("z")}),
    op(0x56, "play_animation", FlowRole::Plain, {pad(), entity(), u8("animation")}),
    op(0x57, "set_obj_visibility", FlowRole::Plain, {pad(), u8("object"), u8("visible")}),
    op(0x58, "teleport", FlowRole::MapChange, {pstat()}),
    op(0x5A, "play_sound", FlowRole::Plain, {pad(), u8("bank"), u8("sound")}),
    op(0x5B, "unused_5b", FlowRole::Plain, {u8("unknown01")}),
    op(0x5C, "unused_5c", FlowRole::Plain, {u8("unknown01")}),
    op(0x5D, "set_bgm", FlowRole::Plain, {u8("track")}),
    op(0x5E, "stop_bgm", FlowRole::Plain, {u8("unknown01")}),
    op(0x5F, "unused_5f", FlowRole::Plain, {u8("unknown01")}),
    op(0x64, "call_routine", FlowRole::Plain, {u8("routine")}),
    op(0x65, "remove_condition", FlowRole::Plain, {u8("mask")}),
    op(0x66, "start_battle", FlowRole::Plain, {u8("unknown01")}),
    op(0x67, "delay", FlowRole::Plain, {pad(), u16("frames")}),
    op(0x68, "set_textbox_mode", FlowRole::Plain, {pad(), u8("mode"), u8("frames")}),
    op(0x69, "deal_damage", FlowRole::Plain, {pstat()}),
    op(0x6A, "set_autotalk", FlowRole::Plain, {pad(), entity(), u8("enabled")}),
    op(0x6B, "data", FlowRole::Data, {pad()}),
    op(0x6C, "entity_move_to", FlowRole::Plain,
       {entity(), s16("x"), s16("z"), u8("speed"), u8("unknown07")}),
    op(0x6D, "entity_move_to_entity", FlowRole::Plain,
       {entity(), entity("target_entity"), u8("speed")}),
    op(0x6E, "entity_move_to_with_camera", FlowRole::Plain,
       {entity(), s16("x"), s16("z"), u8("speed"), u8("unknown07")}),
    op(0x6F, "entity_move_to_entity_with_camera", FlowRole::Plain,
       {entity(), entity("target_entity"), u8("speed")}),
    op(0x70, "rotate_3d_object", FlowRole::Plain, {entity(), u8("unknown02"), u8("target")}),
    op(0x71, "move_object_to", FlowRole::Plain,
       {u8("slot"), entity(), u8("speed"), entity("target_entity"), pad(), s16("x"), s16("z")}),
    op(0x72, "entity_move_to_axis", FlowRole::Plain,
       {entity(), s16("position"), u8("axis"), u8("speed")}),
    op(0x73, "entity_move_to_axis_with_camera", FlowRole::Plain,
       {entity(), s16("position"), u8("axis"), u8("speed")}),
    op(0x74, "spawn_item", FlowRole::Plain, {u8("item"), s16("x"), s16("z")}),
    op(0x75, "spawn_chest", FlowRole::Plain,
       {u8("item"), s16("x"), s16("y"), s16("z"), s16("w"), trigger()}),
    op(0x76, "spawn_boulder", FlowRole::Plain, {u8("unknown01")}),
    op(0x77, "move_boulder", FlowRole::Plain, {u8("unknown01"), s16("x"), s16("z")}),
    op(0x78, "despawn_boulder", FlowRole::Plain, {u8("unknown01")}),
    op(0x79, "unload_digimon", FlowRole::Plain, {species("model")}),
    op(0x7A, "copy_pstat", FlowRole::Plain, {pad(), pstat("source"), pstat("destination")}),
    op(0x7B, "section_on_exit", FlowRole::Plain, {u8("section")}),
    op(0x7C, "set_rect_impassable", FlowRole::Plain,
       {u8("unknown01"), s16("x"), s16("z"), u8("width"), u8("height")}),
    op(0x7D, "spawn_sprite_at_location", FlowRole::Plain,
       {u8("sprite"), s16("x"), s16("y"), s16("z"), s16("w")}),
    op(0x7E, "spawn_sprite_at_entity", FlowRole::Plain, {entity(), u8("node"), u8("sprite")}),
    // ScriptDialect::Extended: the 16-bit twins of load_digimon, set_digimon, unload_digimon and
    // warp_to, the wide registers and the items laid once a day.
    extended(0x80, "load_digimon_wide", FlowRole::Plain, {pad(), wideSpecies("digimon")}),
    extended(0x81, "set_digimon_wide", FlowRole::Plain,
             {pad(), u16("digimon"), u8("slot"), u8("autotalk")}),
    extended(0x82, "unload_digimon_wide", FlowRole::Plain, {pad(), wideSpecies("model")}),
    extended(0x83, "warp_to_wide", FlowRole::MapChange,
             {pad(), u16("screen"), u8("exit"), u8("section")}),
    extended(0x8C, "set_wreg", FlowRole::Plain, {wideRegister(), u16("value")}),
    extended(0x8D, "store_digimon_type_wide", FlowRole::Plain, {wideRegister()}),
    extended(0x90, "copy_wreg", FlowRole::Plain,
             {pad(), wideRegister("source"), wideRegister("destination")}),
    extended(0x91, "add_to_wreg", FlowRole::Plain, {wideRegister(), u16("value")}),
    extended(0x92, "reduce_wreg", FlowRole::Plain, {wideRegister(), u16("value")}),
    extended(0x9F, "spawn_item_daily", FlowRole::Plain,
             {pad(), u16("item"), s16("x"), s16("z"), u16("pickup"), u16("screen")}),
    op(0xFB, "set_script", FlowRole::LoadScript, {pad(), u16("script"), u16("map")}),
    op(0xFC, "unused_fc", FlowRole::Plain, {}),
    op(0xFD, "unused_fd", FlowRole::Plain, {}),
    op(0xFE, "end_section", FlowRole::EndSection, {}),
    op(0xFF, "end_script", FlowRole::EndScript, {}),
};

} // namespace

const OpcodeInfo* findOpcode(std::uint8_t code) {
  const auto found = std::ranges::find(Opcodes, code, &OpcodeInfo::code);
  return found == Opcodes.end() ? nullptr : &*found;
}

const OpcodeInfo* findOpcode(std::string_view name) {
  const auto found = std::ranges::find(Opcodes, name, &OpcodeInfo::name);
  return found == Opcodes.end() ? nullptr : &*found;
}

std::vector<Field> conditionPayload(ConditionTest test) {
  switch (test) {
  case ConditionTest::Trigger:
    return {trigger()};
  case ConditionTest::Pstat:
    return {pstat(), u8("value")};
  case ConditionTest::GotoIfTrue:
  case ConditionTest::GotoIfFalse:
    return {label()};
  case ConditionTest::Stat:
    return {u8("stat"), u8("compare"), u16("value")};
  case ConditionTest::Card:
    return {u8("card"), u8("compare"), u16("value")};
  case ConditionTest::Move:
    return {u8("move"), u8("negate")};
  case ConditionTest::Condition:
    return {u8("mask"), u8("negate")};
  case ConditionTest::ItemCount:
    return {u8("item"), u8("compare"), u16("value")};
  case ConditionTest::Money:
    return {pad(), u8("compare"), s32("value")};
  case ConditionTest::WideRegister:
    return {wideRegister(), u8("compare"), u16("value")};
  case ConditionTest::WideItemCount:
    return {u16("item"), u8("compare"), u8("flags"), u16("value")};
  case ConditionTest::Recruited:
  case ConditionTest::PartnerSpecies:
    return {u8("negate")};
  }
  return {};
}

} // namespace dwe::formats::script::disassembly
