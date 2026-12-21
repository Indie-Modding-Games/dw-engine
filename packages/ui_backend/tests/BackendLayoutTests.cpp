#include <DweUiBackend.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <string>
#include <string_view>

namespace dwe::ui_backend {
namespace {

static_assert(sizeof(dwe_ui_key) == 8);
static_assert(sizeof(dwe_ui_value) == 8 + 2 * sizeof(void*));
static_assert(offsetof(dwe_ui_value, v) == 8);
static_assert(sizeof(dwe_ui_vertex) == 20);
static_assert(offsetof(dwe_ui_vertex, rgba) == 8);
static_assert(offsetof(dwe_ui_vertex, u) == 12);
static_assert(offsetof(dwe_ui_draw, translate) == 8);
static_assert(offsetof(dwe_ui_draw, affine) == 16);
static_assert(offsetof(dwe_ui_draw, scissor) == 40);
static_assert(offsetof(dwe_ui_draw, flags) == 56);
static_assert(offsetof(dwe_ui_draw, xform4) == 64);
static_assert(offsetof(dwe_ui_draw_list, draws) == 8);
static_assert(offsetof(dwe_ui_host, caps) == 8);
static_assert(offsetof(dwe_ui_host, user) == 16);
static_assert(offsetof(dwe_ui_backend_api, info) == 8);
static_assert(offsetof(dwe_ui_frame_api, event) == 8);
static_assert(offsetof(dwe_ui_screen_api, open) == 8);
static_assert(Abi == 0x10001U);

TEST_CASE("a key packs into one number and back") {
  const dwe_ui_key key{.entry = 1163, .index = {3, 0, 65535}};
  CHECK(keyOf(keyBits(key)) == key);
  CHECK_FALSE(keyOf(keyBits(key) + 1) == key);
}

TEST_CASE("an owned value keeps its text after the view it came from is gone") {
  OwnedValue kept;
  {
    std::string text{"medal"};
    kept = OwnedValue{textValue(text)};
    text.assign("other");
  }
  CHECK(textOf(kept.get()) == "medal");
  const OwnedValue copied = kept;
  CHECK(copied == kept);
  CHECK(textOf(copied.get()).data() != textOf(kept.get()).data());
  CHECK_FALSE(OwnedValue{numberValue(2.0)} == OwnedValue{numberValue(3.0)});
  CHECK(OwnedValue{boolValue(true)} == OwnedValue{boolValue(true)});
}

TEST_CASE("a host refuses a backend of another ABI major, missing caps or another contract") {
  const dwe_ui_contract contract{.size = sizeof(dwe_ui_contract),
                                 .hash = 7,
                                 .entry_count = 0,
                                 .entries = nullptr,
                                 .screen_count = 0,
                                 .screens = nullptr,
                                 .id_set_count = 0,
                                 .id_sets = nullptr,
                                 .entry_sets_count = 0,
                                 .entry_sets = nullptr};
  dwe_ui_host host{};
  host.abi = Abi;
  host.caps = DWE_UI_CAP_FILES;
  host.contract = &contract;
  dwe_ui_backend_info info{};
  info.abi = abiOf(1, 4);
  CHECK(refusal(info, host).empty());
  info.contract_hash = 7;
  CHECK(refusal(info, host).empty());
  info.contract_hash = 8;
  CHECK_FALSE(refusal(info, host).empty());
  info.contract_hash = 0;
  info.requires_caps = DWE_UI_CAP_GPU_DRAW;
  CHECK_FALSE(refusal(info, host).empty());
  info.requires_caps = 0;
  info.abi = abiOf(2, 0);
  CHECK_FALSE(refusal(info, host).empty());
}

} // namespace
} // namespace dwe::ui_backend
