# beta-gateway

The beta gateway is the small web service between the [launcher](../apps/launcher.md) and this repository's releases:
the launcher asks it for the releases, the game packages and its own updates, with the beta key.

It now lives in [dw-launcher](https://github.com/Indie-Modding-Games/dw-launcher) (`apps/beta-gateway`); its documentation is
[docs/beta-gateway.md](https://github.com/Indie-Modding-Games/dw-launcher/blob/main/docs/beta-gateway.md). It still serves dw-engine's releases: its `GITHUB_REPO` stays
`Indie-Modding-Games/dw-engine`.
