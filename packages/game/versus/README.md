# versus

The online versus protocol between two machines: who each side is, the series they agree on, the line-ups, each
battle in lockstep, the results both sides must agree on and the walkouts. Read
[modules/game/versus](https://docs.project-folder.com/modules/game/versus).

## Public files

- `VersusHandshake.hpp`: the hello and welcome, the protocol, game version and content hash checks
- `VersusLink.hpp`: `VersusLink`, the whole protocol over a peer link
- `VersusLockstep.hpp`: the running battle's inputs and checksums in lockstep
- `VersusNetwork.hpp`: the asset with the signaling and STUN/TURN servers
- `VersusRounds.hpp`: the battles of the series one by one and their agreed results
- `VersusSeries.hpp`: the sides of a series, its battles' outcomes and its score
- `VersusWire.hpp`: what the two machines are doing together and the messages on the wire

## Diagram

```mermaid
graph LR
  VersusLink --> VersusRounds --> VersusLockstep --> VersusWire --> PeerLink[net::PeerLink]
  VersusLink --> VersusHandshake
  VersusRounds --> VersusSeries
  VersusNetwork -.servers.-> PeerLink
```

Build and test only this package: `packages/tooling/dev.sh test --filter versus`.
