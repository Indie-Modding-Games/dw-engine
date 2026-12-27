# net

The network between two machines: WebRTC with one reliable lane and one without guarantees, lockstep and the
signaling client. It depends on `core`, libdatachannel (WebRTC and WebSocket, with Mbed TLS) and nlohmann-json.

## Public files

- `ChannelPeerLink.hpp`: a peer link over one datagram link, for tests and local play
- `ContentPrints.hpp`: what content each machine has (each installed species), by id, with its hash and name
- `NetDatagram.hpp`: bytes, the clock and the datagram link every transport implements
- `NetLockstep.hpp`: two machines playing the same ticks from each other's inputs, with desync checks
- `NetLoopback.hpp`: two peers in one process joined by a simulated bad network
- `NetSignal.hpp`: room codes, signaling URLs, the signaling socket and its requests
- `NetTrustedRoots.hpp`: the root certificates the signaling server's TLS chain must reach
- `NetWire.hpp`: little-endian writer and reader for the messages
- `PeerLink.hpp`: the link to the other peer, its lanes, states and failures
- `ReliableChannel.hpp`: ordered, once-only messages over an unreliable datagram link
- `RoomPhase.hpp`: the phases of an online room and their names
- `RoomSession.hpp`: the room a player is in and what a public room's host tells the directory
- `RtcPeerLink.hpp`: the WebRTC peer link and the WebSocket to the signaling server
- `RtcSettings.hpp`: how a WebRTC link finds the other peer

## Diagram

```mermaid
graph LR
  RoomSession -->|observe| PeerLink
  RoomSession -->|state notices| SignalRequest
  RtcPeerLink -.implements.-> PeerLink
  ChannelPeerLink -.implements.-> PeerLink
  RtcPeerLink --> SignalClient --> SignalSocket
  RtcPeerLink -->|data channels| libdatachannel
  ChannelPeerLink --> ReliableChannel --> DatagramLink
  Lockstep -->|inputs, checksums| PeerLink
```

## Build

Build and test only this package:

```sh
packages/tooling/dev.sh build --filter net
packages/tooling/dev.sh test --filter net       # its tests (ctest label net)
packages/tooling/dev.sh test --filter ...net    # and those of everything that depends on it
```
