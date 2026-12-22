# formats

The readers and writers of the original disc's formats: disc and file tables, the executable's tables, maps, models,
images, sounds, movies, texts and event scripts. Only `dwx` uses it: the runtime never depends on this package.
Read [modules/formats](https://indie-modding-games.github.io/dw-engine/modules/formats).

## Public files

- `ByteReader.hpp`: bounds-checked little-endian reads at offsets of a buffer
- `DiscImage.hpp`: a disc image read one sector at a time (with the cue sheet)
- `DiscSector.hpp`: raw CD sectors, their modes and subheaders
- `DriveArchive.hpp`: the card game's drive archives (`*.DRV`), a tree of folders and files in one file
- `DuelCards.hpp`: the card game's card table and preset decks
- `DuelTables.hpp`: the card lists in the card game's duel overlay
- `DiscIso9660.hpp`: the files of an ISO9660 volume
- `DiscBoot.hpp`: the executable that `SYSTEM.CNF` boots
- `DiscFileTable.hpp`: the file table inside the executable
- `DiscKnownReleases.hpp`: the known releases and their digests
- `MemoryImage.hpp`: an executable or overlay as the console's memory sees it
- `ExecutableLayout.hpp`: where each table of a version's executable lives
- `ExeTables.hpp`: the gameplay and map tables of the main executable
- `TablesYaml.hpp`: those tables as the YAML documents of the base content
- `ExeOverlay.hpp`: the overlays the executable loads to a fixed address
- `ExeOverlayTables.hpp`: the gameplay tables of the overlays
- `ExeOverlayYaml.hpp`: the overlay tables as YAML documents
- `NewGameStats.hpp`: the partner's stats at the start of a new game
- `StringManifest.hpp`: where the strings of the executable and the overlays are
- `MapFile.hpp`: a field map's `.MAP` file
- `MapYaml.hpp`: a map as YAML, with the ids of the tables it names
- `TfsFile.hpp`: a field map's pre-rendered background tiles
- `ModelTmd.hpp`: TMD models and their primitives
- `ModelMmd.hpp`: a model with its animations
- `ModelSkeleton.hpp`: the skeletons of the models
- `ModelAnimation.hpp`: the animation simulator, tick by tick
- `ModelGltf.hpp`: models and animations written as glTF
- `ImageTim.hpp`: TIM images
- `ImageTimPacks.hpp`: files of stacked TIMs
- `ImagePng.hpp`: the PNG files the extractor writes, byte for byte the same each run
- `AudioAdpcm.hpp`: the sound chip's ADPCM samples
- `AudioVab.hpp`: the sound library's VAB banks
- `AudioVhb.hpp`: the game's sound files, VABs behind a small header
- `AudioSeq.hpp`: the sound library's SEQ sequences
- `AudioMidi.hpp`: sequences written as standard MIDI files
- `AudioSf2.hpp`: the SoundFont 2 writer
- `AudioVabSf2.hpp`: a VAB as a SoundFont
- `AudioWav.hpp`: mono 16-bit WAV files
- `VideoStr.hpp`: STR stream files and their sectors
- `VideoMdec.hpp`: the video frames of the STR files
- `VideoXaAdpcm.hpp`: CD-ROM XA ADPCM audio
- `VideoRestore.hpp`: the offline clean-up of decoded frames
- `VideoMovie.hpp`: what the game knows about its movies
- `VideoMediaFiles.hpp`: the YUV4MPEG2 and WAVE files of an extracted movie
- `EffectEfeFile.hpp`: the effect slots of the techniques
- `EffectEfeScript.hpp`: the effect scripts' instructions
- `EfeAnalysis.hpp`: what a slot's scripts do with its data area
- `EffectEfeYaml.hpp`: an effect slot as YAML documents
- `TextFont.hpp`: the text font of the executable
- `TextGameText.hpp`: the original's texts as UTF-8 with readable tags, and back
- `ScriptScnFile.hpp`: the event script files
- `ScriptDisassembly.hpp`: an event script decoded instruction by instruction
- `ScriptListing.hpp`: a script listing with each instruction's flow and effects
- `ScriptYaml.hpp`: a listing as YAML
- `ScriptStructuring.hpp`: structured control flow for each routine, without jumps
- `ScriptGuardedWalk.hpp`: the paths through a script section and what each takes
- `ScriptWarps.hpp`: the map changes of the scripts and the new game's triggers
- `ScriptLuaEmitter.hpp`: a script written as a Lua story module
- `ScriptLuaReader.hpp`: a story module read back into a listing
- `ScriptStoryApiNames.hpp`: the story API's names for the listing's ops and operands

## Diagram

```mermaid
graph LR
  Disc[DiscImage, DiscIso9660] --> Exe[MemoryImage, ExeTables, ExeOverlay]
  Disc --> Files[MapFile, ModelTmd/Mmd, ImageTim, AudioVab/Seq, VideoStr, EffectEfeFile, ScriptScnFile]
  Exe --> Yaml[TablesYaml, ExeOverlayYaml]
  Files --> Out[YAML, glTF, PNG, SF2/MIDI, Y4M/WAV, Lua]
  Yaml --> Out
  Out --> dwx
```

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter formats
packages/tooling/dev.sh test --filter formats       # its tests (ctest label formats)
packages/tooling/dev.sh test --filter ...formats    # and those of everything that depends on it
```
