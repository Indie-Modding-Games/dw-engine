# ui_backend

The C ABI between dwe (the host) and a UI backend: `dwe_ui_backend.h`, plain C99 that a backend in any language or
repository builds against, the contract's key and descriptor types it shares with the generated `dwe_ui_contract.h`, a
C++ wrapper and a recording backend for tests. See [the C header](https://docs.project-folder.com/architecture/modules#c-header).

## Public files

- `dwe_ui_backend.h`: ABI 1.6, the one header a backend includes: the backend's table, grouped like `ui::Backend`, its
  extensions and its entry.
- `dwe_ui_documents.h`: the documents extension (`dwe_ui_documents_1`): the calls that name documents, skins, fonts and
  addons, so a backend like RmlUi can carry all of `ui::Backend`.
- `dwe_ui_host.h`: the host's half: versions, values, input, the draw list and the host's tables.
- `DweUiBackend.hpp`: the C++ side, header-only: value and key helpers, `OwnedValue`, the host's checks (`refusal`) and
  `Instance`, a backend made through its entry and destroyed with it.
- `RecordingBackend.hpp`: a backend that draws nothing and records: it pulls the settings the host says changed, sends
  the commands, reports and cues a test queued (or its `eval` scripts named) on the next update, and `replay` runs its
  scenario on another backend.
- `RunningRecording.hpp`: the recording backend for a test that owns only the `Ui`: an entry to link that keeps the
  instance the game made in reach, and `changedRecording`, an entry with its table changed.
- `dwe_ui_types.h`: the contract's value and entry kinds, `dwe_ui_key`, `dwe_ui_entry_desc`, the id sets and
  `dwe_ui_contract`.

## Diagram

```mermaid
graph LR
  types[dwe_ui_types.h] --> host[dwe_ui_host.h] --> header[dwe_ui_backend.h]
  types --> contract[generated dwe_ui_contract.h]
  header --> ui[ui: the host tables]
  header --> wrapper[DweUiBackend.hpp] --> recording[RecordingBackend]
  header --> backends[backends: RmlUi, community]
```

Build and test only this package: `packages/tooling/dev.sh test --filter "ui backend"`.
