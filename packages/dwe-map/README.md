# dwe-map

`dwe`'s field maps for the Rust tools (the mapper and its MCP server). It reads a map document and the map table
through the packs' virtual file system as the engine does, applies the packs' map patches, reads the collision grid
and its trigger bands, projects the world on the prerendered background with the engine's fixed camera, and plans
saves, new maps, renames and deletes as file changes that nothing writes until asked.

## Public files

- `src/lib.rs`: the crate's re-exports and its `Error`
- `src/document.rs`: `MapDocument`, a map's `map/<id>/data`, and its exits, NPCs, lights and objects
- `src/load.rs`, `src/table.rs`: loading a map and the map table (`data/maps`) through the packs
- `src/patch.rs`, `src/diff.rs`, `src/emit.rs`: applying map patches, writing the patch between two documents, and
  writing YAML as the engine's tools do
- `src/collision.rs`, `src/triggers.rs`, `src/world.rs`, `src/camera.rs`: the collision grid, its trigger bands,
  world space and the fixed camera
- `src/save.rs`, `src/places.rs`: planning the save of an edited map, and of its doors and toilet in the table
- `src/new_map.rs`: planning a new map, a rename or a delete in the target pack
- `src/story_names.rs`: the story's names of triggers and variables

## Diagram

```mermaid
graph LR
  Vfs[dwe-pack Vfs] --> Load[load] --> Patch[patch] --> Document[MapDocument]
  Document --> Collision[collision + triggers]
  Document --> Camera[camera]
  Document --> Save[save, places] -->|FileChange| Mapper[mapper]
  Document --> NewMap[new_map] -->|FileOp| Mapper
  Diff[diff] --> Save
```

Test it with `packages/tooling/mapper.sh test` (the mapper's workspace builds and tests this crate).
