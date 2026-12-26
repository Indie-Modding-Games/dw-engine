# protocol

The network messages of online play: co-op (`dwe::game::coop`, 63 messages) and versus (`dwe::game::versus`, 5),
and the signaling server's room list. `netplay.yaml` describes them; `packages/tooling/codegen/netplay.py` turns it
into each protocol's structs, kinds, traits and codec at build time, the C++ room list record of `dwe::net`
(`packages/engine/net`) and the TypeScript types of the signaling server (dw-signal's `src/generated/netplay.ts`,
kept in the sources and checked by a test). See [the multiplayer architecture](https://docs.project-folder.com/architecture/multiplayer) (§5.5).

## Public files

- `CoopProtocol.hpp`: the co-op messages, their id helpers, `encode()` and `decode()`.
- `VersusProtocol.hpp`: the versus messages, `encode()` and `decode()`.

Both include what the build generates: the structs, `Message`, the kinds, `MessageTraits<T>` (kind, name, datagram,
feature) and `featureOf()` (`CoopMessages.hpp`, `VersusMessages.hpp`). The generated codecs call `src/codec/`: strict
flags, enums and bit lists (`CodecSupport.hpp`), the motion byte (`MotionPacking.hpp`) and the rules between fields the
schema cannot say (`MessageValidation.hpp`).

## Diagram

```mermaid
graph LR
  yaml[netplay.yaml] -->|netplay.py cpp| messages[CoopMessages.hpp, CoopMessagesCodec.cpp]
  yaml -->|netplay.py records| listing[dwe/net/RoomListing.hpp]
  yaml -->|netplay.py ts| ts[dw-signal generated/netplay.ts]
  messages --> coop[game/coop, apps/game coop and net]
  validation[codec/MessageValidation.cpp] --> messages
  goldens[tests/codec/goldens] -->|VersionTests| messages
```

Compatibility: co-op protocol 25 adds the name a player tells after its hello (`PlayerName`), and no other message's bytes changed from 24 (`coop-v24.txt` keeps those); co-op protocol 24 adds the plate's stance delay seconds; protocol 23 carried the fourth technique's place
in a fighter's equipped moves. From 23 on the battle messages are not the previous release's bytes, and a co-op of mixed
versions reads no battle of it; co-op protocol 22 only added the hello's trailing catalog hash, so its messages without
one are protocol 21's bytes (`coop-v21.txt` keeps those). `tests/codec/goldens` holds the bytes a release's codec wrote
for each sample message; keep each file
when a version changes, so the tests show what a peer of each release reads (`DWE_WRITE_GOLDENS=1` on the protocol
tests rewrites the current release's file from the samples).

Build and test only this package: `packages/tooling/dev.sh test --filter protocol`.
