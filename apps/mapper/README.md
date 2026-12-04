# mapper

The `dwe` map editor (`dwe-mapper`), a desktop app in Rust (egui) apart from CMake. It opens the content folder as
the game does, draws each map's collision, exits, NPCs, doors, toilet and story events over its background, edits
them with undo and redo and saves the change as a patch (or the whole map) in a mod package. It also edits story
sections and their timeline, shows the World graph of every map, and drives a running `dwe-game` over the live link.
Read [modules/apps/mapper](https://indie-modding-games.github.io/dw-engine/modules/apps/mapper).

## Public files

- `src/main.rs`: the `dwe-mapper` program and its command line (`src/options.rs`)
- `src/app.rs`: the window; every change goes to the model as an `Action`
- `src/canvas.rs`, `src/world.rs`, `src/section.rs`, `src/timeline.rs`: the map canvas, the World view, the section
  editor and the timeline, each split by concern in its own folder
- `src/panels.rs`, `src/inspector.rs`, `src/events.rs`, `src/probe.rs`: the menus and side panels, the selection's
  fields, the story events and the event test
- `crates/mapper-core`: the headless model (`Mapper`, `Action`, the texts in English and Spanish); every test drives it, on the synthetic content its `testing` feature writes
- `crates/mapper-live`: the link to a running game
- `crates/mapper-mcp`: the MCP server that drives the model from an agent
- `Cargo.toml`: the workspace, with `packages/rust/dwe-map`, `dwe-pack` and `dwe-story`

## Diagram

```mermaid
graph LR
  App[src/app.rs] -->|Action| Mapper[mapper-core Mapper]
  Canvas[canvas, world, section, timeline] --> App
  Mapper --> DweMap[dwe-map]
  Mapper --> DweStory[dwe-story]
  DweMap --> DwePack[dwe-pack]
  App --> Live[mapper-live] -->|TCP| Game[dwe-game]
  Mcp[mapper-mcp] -->|Action| Mapper
```

Test it with `packages/tooling/mapper.sh test` and open it with
`packages/tooling/mapper.sh run --content <content folder> [--mods <mods folder>] [--map <id>]`.
