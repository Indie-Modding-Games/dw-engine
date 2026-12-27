# coop

The online co-op session between the host and its guests, with no screen: the link and its handshake, the host's
authority over the shared world, the battles, duels and trades between players, the co-op training sessions and the
sync diagnostics. Read [multiplayer](https://docs.project-folder.com/architecture/multiplayer).

## Public files

- `CoopAuthority.hpp`: the host's `WorldAuthority`, what it makes of each player state
- `CoopBattle.hpp`: the host's `BattleReferee` and a guest's `BattleMirror` of the running battle
- `CoopBattleAsks.hpp`: a guest's ask to join the host's battles and the offer of its partner
- `CoopBattleGuests.hpp`: the guests the host's battles see and the partner each one puts up
- `CoopDuel.hpp`: friendly duels, the host's `DuelBroker` and each player's `DuelParty`
- `CoopLink.hpp`: the coop handshake and the messages on the reliable and unreliable lanes
- `CoopLinkSeat.hpp`: the seat the host's answer to a hello gives
- `CoopLinkStatus.hpp`: how a link stands (connecting, ready, ended) and why
- `CoopMapLead.hpp`: free roam, the lead of each map the host is not on
- `CoopPendingAsk.hpp`: a player's trade or duel ask until the host takes it
- `CoopPlayerRegistry.hpp`: where each player stands, quantized as on the wire
- `CoopProfileTransfer.hpp`: the chunks of a save profile sent to the host
- `CoopSpecies.hpp`: the species in play that some game of the session lacks, and who is told
- `CoopSyncDivergences.hpp`: the players a guest holds away from the host's authority
- `CoopSyncWatch.hpp`: the sync diagnostics of a stream (lost, late, divergent)
- `CoopTrade.hpp`: item trades, the host's `TradeBroker` and each player's side
- `CoopTradeParty.hpp`: a player's bag as a trade sees it and its view of the table
- `CoopTrainingBoard.hpp`: the host's table of every player's training
- `CoopTrainingGate.hpp`: a player's ask for a course as the host answered it
- `CoopTrainingSession.hpp`: the host's `TrainingHost` and each player's `TrainingClient`
- `CoopTrainingWord.hpp`: what a player's game tells the host of its training
- `CoopWorldState.hpp`: the shared world's story edits and which stay a player's own

## Diagram

```mermaid
graph LR
  CoopLink -->|messages| WorldAuthority
  WorldAuthority --> PlayerRegistry
  CoopLink --> BattleReferee --> BattleGuests
  CoopLink --> BattleMirror --> BattleAsks
  CoopLink --> DuelBroker & TradeBroker & TrainingHost
  TrainingHost --> TrainingBoard
  TrainingClient --> TrainingGate & TrainingWord
  SyncMonitor -.watches.-> CoopLink
```

Build and test only this package: `packages/tooling/dev.sh test --filter coop`.
