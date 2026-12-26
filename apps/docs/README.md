# The pages this repository writes

The documentation lives in [dw-engine-docs](https://github.com/Indie-Modding-Games/dw-engine-docs) and is read at
<https://docs.project-folder.com/>. A comment that names `apps/docs/<page>.md` means `docs/<page>.md`
there.

Only the files that the tests and tools here read or write stay in this folder:

| File | Written or read by |
|---|---|
| `modding/ui-api.md` | `apps/game/tests/ui_contract_tests.cpp` |
| `modding/lua-api.md` | `packages/session/tests/game_hooks_tests.cpp` |
| `reference/port-coverage.md` and `.toml` | `packages/tooling/port_coverage.py` |
| `modules/content/extra-species-animations.md` | `packages/tooling/extra_species_animations.py` |
| `features.yaml` | `packages/tooling/ci/feature_map.py` |

The site brings the pages in by itself within the hour, with their Spanish copies in `es/`. Their links are relative to
the site, so most only work there. Keep these paths: the site reads them from `main` (its `tools/engine-pages.json`).
