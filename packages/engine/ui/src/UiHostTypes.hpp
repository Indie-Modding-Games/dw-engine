#pragma once

#include <AssetId.hpp>
#include <AssetsImage.hpp>
#include <CoreError.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <YamlReader.hpp>

#include <cstdint>

namespace dwe::ui {

// The plain values the UI backend shares with dwe: errors, message text, the YAML tree and its
// reader, asset ids and RGBA images (ui_classify.yaml host_values). None of them holds state; what
// does (files, texts, drawing, input, the clock, the log) comes through the host interfaces.
using assets::AssetId;
using assets::decodeExactPng;
using assets::Image;
using assets::YamlReader;
using core::Error;
using core::fail;
using core::formatMessage;
using core::formatMessageWith;
using core::parseYaml;
using core::Result;
using core::YamlEntry;
using core::YamlNode;

// The mouse cursor a skin asks the app to install: an RGBA image (the same layout as Image)
// and the click point (hotX, hotY) from its top-left corner, in image pixels. The app turns it into
// a system cursor; nothing (nullopt) means the skin lets the OS arrow show.
struct UiCursor {
  Image image;
  std::uint32_t hotX = 0;
  std::uint32_t hotY = 0;
};

} // namespace dwe::ui
