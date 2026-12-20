# versus-signal

The signaling server for [online versus](../game/versus.md) and the co-op rooms: it introduces two games so they open
a direct connection; the match does not go through it.

It now lives in its own repository, [dw-signal](https://github.com/Indie-Modding-Games/dw-signal); its documentation (protocol, limits, relay, tests and how to
deploy it) is [docs/signal.md](https://github.com/Indie-Modding-Games/dw-signal/blob/main/docs/signal.md). The game's side of the protocol stays here, in
[net](../engine/net.md).
