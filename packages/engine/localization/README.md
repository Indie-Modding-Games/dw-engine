# localization

The texts the player sees in their language: each pack's catalog of texts and its templates, with English as the
fallback. Target `dwe::localization` (`systems` layer); depends on `assets` and `core`. Read
[modules/engine/localization](https://docs.project-folder.com/modules/engine/localization).

## Public files

- `LocalizationCatalog.hpp`: `Catalog`, every text of a language, and the template filling `tr` uses
- `LocalizationTextCase.hpp`: upper and lower case of a text in any script

## Diagram

```mermaid
graph LR
  Packs[packs: localization/ and text/] --> Catalog
  Catalog -->|tr key, arguments| Text[text in the player's language]
  Catalog -.->|missing key| English
```

Build and test only this package: `packages/tooling/dev.sh test --filter localization`.
