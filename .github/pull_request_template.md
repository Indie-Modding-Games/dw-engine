## What changes

<!-- A pull request is a batch and, once merged, a test release: list the features and fixes it
     brings, one per line. The title will be the commit message on main: write it in English, in the imperative,
     like a commit. -->

-

## How it was tested

<!-- New or changed tests, and what was checked by hand. -->

## Before asking for review

- [ ] It adds no file of the original game; the team's assets have their entry in `provenance.yaml`.
- [ ] It brings tests for the behavior it changes.
- [ ] It updates `apps/docs/` if the architecture, an API, a format or a rule changes.
- [ ] If the launcher changes, bump its version in `tauri.conf.json`, `Cargo.toml` and `Cargo.lock`.

Full guide: [apps/docs/contributing.md](https://github.com/Indie-Modding-Games/dw-engine/blob/main/apps/docs/contributing.md).
