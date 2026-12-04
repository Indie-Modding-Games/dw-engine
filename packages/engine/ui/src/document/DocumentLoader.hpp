#pragma once

#include <dwe/assets/asset_id.hpp>
#include <dwe/core/error.hpp>

#include <string>
#include <string_view>

#include "document/Document.hpp"

namespace dwe::ui {

struct UiCore;

// Loads a document without making it the one known by its name: the skin's replacement for the
// screen, if it has one, styled with the skin's look.
core::Result<Document> loadDetached(UiCore& ui, std::string_view name,
                                    const assets::AssetId& screenAsset);
// Loads a document as the one known by its name, in place of the one it had.
core::Result<void> loadDocument(UiCore& ui, std::string_view name, const assets::AssetId& asset);
// Loads a document again, in the current skin, and swaps it in only when that worked: on an error
// the old one keeps running. The caller clears the style caches first.
core::Result<void> reloadDocument(UiCore& ui, const std::string& name);
// Puts a document loaded hidden in the place of the one with its name: shown, and in the same place
// of the modal stack, if the old one was, and told so through on_show.
void swapIn(UiCore& ui, const std::string& name, Document fresh);
// Gives a document its screen's look in the current skin, and watches the files the look comes
// from.
void applySkin(UiCore& ui, Document& document);
// Makes RmlUi read style sheets and templates from their files again.
void clearRmlCaches();

} // namespace dwe::ui
