# assets

Content by package: the stable asset ids, each package's `pack.yaml` and the virtual file system that mounts them in
layers, plus the readers of the game tables, maps, models, images and sounds.

## Public files

- `AssetId.hpp`: the stable name of an asset, such as `digimon/agumon/model`
- `AssetsAmbience.hpp`: what the maps' nature sound is made of, `field/ambience`
- `AssetsContentCheck.hpp`: opens an asset's bytes with the engine's reader for its file type
- `AssetsReadById.hpp`: `readAssetById` and `readDocumentText`, a file of the packs by the text of its id
- `AssetsExtractorVersion.hpp`: the version of what dwx extract writes from a disc
- `AssetsImage.hpp`: an RGBA image and its PNG reading and writing
- `AssetsImagePalettes.hpp`: the palettes of an extracted image and its metadata document
- `AssetsImageReplacement.hpp`: the player's own images that replace extracted ones
- `AssetsLuaApi.hpp`: the version of the Lua API the engine gives scripts
- `AssetsMapAmbience.hpp`: the sound sources of a map, `map/<id>/ambience`
- `AssetsMapPatch.hpp`: partial overrides of a map's data
- `AssetsMapWarps.hpp`: where the warps of a map lead
- `AssetsMediaHeaders.hpp`: the WAV and other media headers
- `AssetsMessages.hpp`: the names the game table readers use in their errors
- `AssetsModel.hpp`: what the tools need to know about a glTF model
- `AssetsMusic.hpp`: the music as dwx extracts it
- `AssetsNewGameStats.hpp`: the stats a partner starts a new game with
- `AssetsOriginalSpeciesTables.hpp`: the disc species' rows of the central tables
- `AssetsPak.hpp`: the .pak archive and how packs are found and opened
- `AssetsPartnerClips.hpp`: the recipes that give a model the partner clips it lacks
- `AssetsPngOnlyImages.hpp`: the images the game decodes from PNG instead of loading as textures
- `AssetsSound.hpp`: the sound effects and their Opus decoding
- `AssetsSpeciesFiles.hpp`: the data files of one species folder in the mounted packs
- `AssetsSpeciesSounds.hpp`: the sound keys a species folder names and the bank slot and value each one plays
- `AssetsSpeciesTablesPack.hpp`: the pack that serves the disc species' rows to the typed tables
- `AssetsTableKinds.hpp`: which assets are content tables that compose entry by entry
- `AssetsTexture.hpp`: a loaded texture and its transcoding
- `AssetsWebp.hpp`: WebP pictures: their header and their decoding
- `CardTable.hpp`: the cards, `data/cards`
- `CatalogCache.hpp`: the cooked species catalog
- `CharacterModel.hpp`: which model a character draws and which clip each animation uses
- `ClipMotion.hpp`: the root motion of a clip
- `ContentId.hpp`: splits a pack's namespace from the name in a content id
- `DevAssetSources.hpp`: the local assets a developer may opt into
- `DevPackSelection.hpp`: which packs of an extracted content folder are used
- `DigimonTable.hpp`: the species table, `data/digimon`
- `EffectScript.hpp`: a technique's effect scripts as dwx extracts them
- `EntryClass.hpp`: a class of table entries that a ruleset names
- `EvolutionChart.hpp`: the evolution chart's layout
- `EvolutionTable.hpp`: the evolution tables, `data/evolution`
- `FileSystem.hpp`: the file system the readers go through, and the disk one
- `FishingTable.hpp`: the fishing tables, `data/fishing`
- `IndexedImage.hpp`: a palette image and its colours
- `ItemEffectTable.hpp`: what using each item does, `data/item_effects`
- `ItemTable.hpp`: the items, `data/items`
- `ListedFileSystem.hpp`: a file system whose folder listings are read once and kept
- `LocalizedText.hpp`: a text for people in a manifest, by language
- `MapDocument.hpp`: the data of a field map, `map/<id>/data`
- `MapFallFoot.hpp`: where the water of a fall lands
- `MapFlows.hpp`: the painted falls, whirls and streams of a map in layers
- `MapGrit.hpp`: the sand and stones a map lets go now and then
- `MapHours.hpp`: the hours a map in layers has pictures of
- `MapImages.hpp`: the images of a field map and its sprite sheet
- `MapInsects.hpp`: the insects that fly in a map in layers
- `MapJet.hpp`: a jet of a fountain, of water or lava
- `MapLayerImages.hpp`: the pictures of a map in layers, loaded and checked
- `MapLayers.hpp`: the layers of a map, `map/<id>/layers.yaml`
- `MapTable.hpp`: the field maps, `data/maps`
- `MapTie.hpp`: the map's own sprites that something of its layers goes with
- `MapWater.hpp`: the living water of a map in layers
- `MedalTable.hpp`: the medals, `data/medals`
- `ModelData.hpp`: a model's vertices, materials and skeleton, ready to upload
- `MountedPacks.hpp`: the packs of some content folders, opened and mounted as one stack
- `MoveTable.hpp`: the moves, `data/moves`
- `NewGameStory.hpp`: the story a new game starts with, `data/new_game_story`
- `PackManifest.hpp`: a pack's `pack.yaml` and its versions
- `PalettedImage.hpp`: the images the game reads from their PNG, refusing one the cook would convert
- `RaiseTable.hpp`: the care parameters of each partner, `data/raise`
- `ShopTable.hpp`: the shops, `data/shops`
- `SoundBank.hpp`: a bank of sound effects as dwx describes it
- `SpeciesEffects.hpp`: where the technique effects start on a species a pack adds
- `TableComposition.hpp`: how the packs' files of a content table combine
- `TableHandle.hpp`: the handle of an entry of a composed table
- `TableReference.hpp`: a reference from one game table to an entry of another
- `TextTable.hpp`: the tables of player-facing text
- `TournamentComposition.hpp`: how the packs' tournament files compose: cups by id, the schedule and the medal ids replaced whole
- `VirtualFileSystem.hpp`: the layered virtual file system that mounts the packs
- `YamlReader.hpp`: reads typed values out of a parsed YAML document

## Diagram

```mermaid
graph LR
  Game -->|AssetId| VirtualFileSystem
  VirtualFileSystem --> MountedPacks --> AssetsPak
  AssetsPak --> PackManifest
  VirtualFileSystem --> FileSystem
  Readers[Tables, MapDocument, ModelData, AssetsTexture, AssetsSound] --> VirtualFileSystem
  Readers --> TableComposition --> TableHandle
```

## Package

- Folder: `packages/engine/assets`; CMake targets: `dwe::assets` (`systems` layer).
- Depends on: `core`.
- Documentation: [modules/engine/assets](https://docs.project-folder.com/modules/engine/assets).

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter assets
packages/tooling/dev.sh test --filter assets       # its tests (ctest label assets)
packages/tooling/dev.sh test --filter ...assets    # and those of everything that depends on it
```
