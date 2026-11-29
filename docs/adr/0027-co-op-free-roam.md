# 0027. Co-op free roam: each map run by the games on it, one world on the host

- **Status:** Proposed
- **Date:** 2026-11-28

## Context

In co-op the group goes where the host goes ([ADR 0024](0024-co-op-with-authoritative-host.md),
[online co-op](../architecture/multiplayer.md) decision 2). Players want to split up and push the same story forward in
different places at once. Every game of a co-op session already runs its own copy of the host's world and its own
scripts; only shared facts, claims and piles go through the host. The host's field, story and NPC set handle a single
map. The details are in [co-op free roam](../architecture/coop-free-roam.md).

## Decision

Free roam is a room option, the default since it passed its live round of four («Together» is still there). In free roam each player may
stand on any map. A map is simulated by the games of the players on it: the host's map by the host as today, a map
with no host on it by the guest's own game, and by one **lead** guest when several share it (the others mirror its
NPCs and join its battles, relayed by the host). The host stays the only authority over the world (facts, claims,
piles, the clock, saves); a few group maps (the final dungeon and the ending) take a guest only while the host is
there.

## Consequences

- Nothing new runs on the host for maps it is not on; a guest's talks, touches and solo battles stay local and
  instant.
- The guest is trusted with what its map's scripts change, as it already is with its partner and bag; the ledger
  still takes only shared facts in the host's order.
- Several guests on one host-less map need a lead (NPCs, ground, battles): until that phase they each run their own
  copy of the map.
- The snapshot keeps meaning "the host's map"; other maps' players travel in their own message and the roster says
  where everyone is.
- The work lands in phases on one branch; single player and «Together» do not change.

## Alternatives rejected

- **The host simulates every occupied map off-screen:** the field, the story and the scene are single-map; several
  loaded maps would cost the host memory and time, and every guest interaction would wait a round trip.
- **Lockstep of each map between its players:** the field is not deterministic across machines (ADR 0024).
- **A guest leads its map without the host's ledger:** two games would write the world; recruits and chests could be
  taken twice.
- **Separate story progress per player:** the user wants one shared story moved forward from several places.
