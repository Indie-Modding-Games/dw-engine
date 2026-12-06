#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <VirtualFileSystem.hpp>

#include <string>
#include <string_view>

namespace dwe::dwx::validation {

// An asset a document or a model names: its id and, when it names a file, the file's extension.
struct AssetReference {
  assets::AssetId id;
  std::string extension;
};

// Turns a reference template and a value into the asset they name (see AssetReferenceKeyword).
core::Result<AssetReference> referenceOf(std::string_view annotation, std::string_view value,
                                         const assets::AssetId& document);

// Whether a file with that extension is the file a reference names with another: the same type, or
// what dwx cook turns that type into. A cooked pack keeps the documents and models as extracted, so
// they still name a sample as .wav and a texture as .png while the files are .opus and .ktx2; the
// engine finds them by id.
bool isFileOfType(std::string_view extension, std::string_view named);

// The extension of the file that provides an asset, without the dot.
std::string extensionOf(const assets::AssetSource& source);

// The folder of an id with a slash after it ("digimon/species_a/" for digimon/species_a/model), or
// nothing at the root.
std::string folderOf(const assets::AssetId& id);

} // namespace dwe::dwx::validation
