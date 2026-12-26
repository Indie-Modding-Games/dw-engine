# species

One species, one folder (D10). Reads and checks a species folder (`author.name/` with `species.yaml`, `model.glb`,
`contract.yaml`, `evolution.yaml`, `chart.yaml`, `icon.png` and `text/<lang>.yaml`), shows the installed ones to the
virtual file system as one mods pack per author while the central tables last, and gathers them in a catalog with the
evolution edges they declare, pruning the ones whose other end is not installed (D11). Read
[the species format](https://docs.project-folder.com/modding/species).

## Public files

- `SpeciesId.hpp`: `author.name`, and the `author:name` the tables and saves use
- `SpeciesDefinition.hpp`: what the files of a folder say: species, edges, chart hint, texts
- `SpeciesFolder.hpp`: reads and checks one folder: data only, its limits, the files it needs
- `SpeciesPacks.hpp`: the installed folders in load order as packs, and the ones left out
- `SpeciesCatalog.hpp`: the mounted species and their edges, conflicts by load order, a hash; the installed
  species' definitions by the folder of their model (the chibi style reads their `chibi: false`)
- `SpeciesEdges.hpp`: puts the catalog's edges into an evolution table, pruning the missing ones
- `SpeciesLoadReport.hpp`: what loading left out and why, written for the launcher
- `ChartLayout.hpp`: places the installed species' cells on the evolution chart by level and hint
- `SpeciesHandle.hpp`: a species by its place in the catalog
- `SpeciesEgg.hpp`: the baby an egg hatches into and the catalog's eggs
- `SpeciesSounds.hpp`: a folder's own sounds by key, their limits and the base species that give the rest
- `CatalogNote.hpp`: what was pruned, left out or overridden, for the load report
- `OriginalIndex.hpp`: the disc's species numbers and the ids they map to

## Diagram

```mermaid
graph LR
  Folder[species folder] --> SpeciesFolder --> SpeciesPacks -->|packs| VFS[virtual file system]
  VFS --> SpeciesCatalog --> SpeciesEdges -->|edges| Evolution[evolution table]
  SpeciesPacks & SpeciesCatalog & SpeciesEdges -->|notes| Report[load report]
  SpeciesCatalog --> ChartLayout -->|cells| Chart[evolution chart]
```

Build and test only this package: `packages/tooling/dev.sh test --filter species`.
