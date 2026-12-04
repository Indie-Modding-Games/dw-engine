# protocol

The network messages of online play: co-op (`dwe::game::coop`, 62 messages) and versus (`dwe::game::versus`, 5),
and the signaling server's room list. `netplay.yaml` describes them; `packages/tooling/codegen/netplay.py` turns it
into each protocol's structs, kinds, traits and codec at build time, the C++ room list record of `dwe::net`
(`packages/engine/net`) and the TypeScript types of the signaling server (`apps/versus-signal/src/generated/netplay.ts`,
kept in the sources and checked by a test). See [the multiplayer architecture](../../apps/docs/architecture/multiplayer.md) (§5.5).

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
  yaml -->|netplay.py ts| ts[versus-signal generated/netplay.ts]
  messages --> coop[game/coop, apps/game coop and net]
  validation[codec/MessageValidation.cpp] --> messages
  goldens[tests/codec/goldens] -->|VersionTests| messages
```

Compatibility: co-op protocol 22 only adds the hello's trailing catalog hash, so its messages without one are protocol 21's bytes; versus protocol 3 is unchanged. `tests/codec/goldens` holds the
bytes the previous, hand-written codec wrote for each sample message; keep each file when a version changes, so the
tests show what an older peer still reads.

Build and test only this package: `packages/tooling/dev.sh test --filter protocol`.
