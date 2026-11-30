// node --test: the rooms and the routes, with fake sockets and a fake Durable Object state.
import { test } from "node:test";
import assert from "node:assert/strict";
import { ALPHABET, newCode, normalizedCode, routeOf } from "../src/codes.ts";
import { DONE_GRACE_MS, ROOM_LIFETIME_MS, Room, type Role, type RoomState, type Socket } from "../src/room.ts";
import { HOST_RETURN_MS, JOIN_CONFIRM_MS, PLAYING_LIFETIME_MS, SEAT_CHECK_MS, SEATED_LIFETIME_MS } from "../src/seats.ts";

class FakeSocket implements Socket {
  sent: unknown[] = [];
  closed: string | null = null;
  send(text: string): void {
    this.sent.push(JSON.parse(text));
  }
  close(_code?: number, reason?: string): void {
    this.closed = reason ?? "";
  }
  last(): unknown {
    return this.sent.at(-1);
  }
}

class FakeState implements RoomState {
  roles = new Map<Socket, Role>();
  storage = new Map<string, unknown>();
  alarm: number | null = null;
  tags = new Map<Socket, string>();
  accept(socket: Socket, role: Role, tag?: string): void {
    this.roles.set(socket, role);
    if (tag) this.tags.set(socket, tag);
  }
  tagOf(socket: Socket): string | null {
    return this.tags.get(socket) ?? null;
  }
  tagged(tag: string): Socket[] {
    return [...this.tags].filter(([s, t]) => t === tag && !(s as FakeSocket).closed).map(([s]) => s);
  }
  sockets(role: Role): Socket[] {
    return [...this.roles].filter(([socket, r]) => r === role && !(socket as FakeSocket).closed).map(([s]) => s);
  }
  roleOf(socket: Socket): Role | null {
    return this.roles.get(socket) ?? null;
  }
  async get(key: string): Promise<unknown> {
    return this.storage.get(key);
  }
  async put(key: string, value: unknown): Promise<void> {
    this.storage.set(key, value);
  }
  async clear(): Promise<void> {
    this.storage.clear();
    this.alarm = null;
  }
  async setAlarm(at: number): Promise<void> {
    this.alarm = at;
  }
}

async function pairedRoom() {
  const state = new FakeState();
  const room = new Room(state, () => 1000);
  const host = new FakeSocket();
  const guest = new FakeSocket();
  assert.equal(await room.host(host, "K7Q2"), true);
  await room.join(guest);
  return { state, room, host, guest };
}

test("codes use the alphabet without look-alikes and read back without case or dashes", () => {
  const code = newCode();
  assert.equal(code.length, 4);
  for (const letter of code) assert.ok(ALPHABET.includes(letter));
  assert.equal(newCode((v) => v.fill(33)), "3333");
  assert.equal(normalizedCode("k7-q2"), "K7Q2");
  assert.equal(normalizedCode("K0Q2"), null);
  assert.equal(normalizedCode("K7Q"), null);
  assert.deepEqual(routeOf("/v1/host"), { kind: "host" });
  assert.deepEqual(routeOf("/v1/join/k7q2"), { kind: "join", code: "K7Q2" });
  assert.deepEqual(routeOf("/v1/join/OOPS"), { kind: "bad-code" });
  assert.deepEqual(routeOf("/v2/host"), { kind: "unknown" });
});

test("a host gets its code, a guest joins and each one's signals reach the other", async () => {
  const { state, room, host, guest } = await pairedRoom();
  assert.deepEqual(host.sent[0], { type: "room", code: "K7Q2" });
  assert.deepEqual(host.last(), { type: "peer" });
  assert.deepEqual(guest.last(), { type: "joined" });
  assert.equal(state.alarm, 1000 + ROOM_LIFETIME_MS);
  await room.message(host, JSON.stringify({ type: "signal", data: { description: "sdp", type: "offer" } }));
  assert.deepEqual(guest.last(), { type: "signal", data: { description: "sdp", type: "offer" } });
  await room.message(guest, JSON.stringify({ type: "signal", data: { candidate: "c", mid: "0" } }));
  assert.deepEqual(host.last(), { type: "signal", data: { candidate: "c", mid: "0" } });
  // Junk is ignored: not JSON, not an object, a signal without data, binary.
  await room.message(host, "{");
  await room.message(host, "3");
  await room.message(host, JSON.stringify({ type: "signal" }));
  await room.message(host, new ArrayBuffer(4));
  assert.equal(guest.sent.length, 2);
});

test("the room closes once both say they are connected, and its code is free again", async () => {
  const { state, room, host, guest } = await pairedRoom();
  await room.message(host, JSON.stringify({ type: "done" }));
  assert.equal(host.closed, null);
  assert.equal(state.alarm, 1000 + DONE_GRACE_MS);
  await room.message(guest, JSON.stringify({ type: "done" }));
  assert.equal(host.closed, "done");
  assert.equal(guest.closed, "done");
  assert.equal(state.storage.size, 0);
  assert.equal(await room.host(new FakeSocket(), "K7Q2"), true);
});

test("sockets closing after the room closed are not written to, and the room stays forgotten", async () => {
  // The runtime lists a closing socket a while longer and throws on a send to it; each socket's
  // close event comes after the room closed them both.
  class ClosingSocket extends FakeSocket {
    override send(text: string): void {
      if (this.closed !== null) throw new Error("Can't call WebSocket send() after close()");
      super.send(text);
    }
  }
  class LingeringState extends FakeState {
    override sockets(role: Role): Socket[] {
      return [...this.roles].filter(([, r]) => r === role).map(([s]) => s);
    }
  }
  const published: [string, unknown][] = [];
  const state = new LingeringState();
  (state as RoomState).publish = async (code, listing) => {
    published.push([code, listing === null ? null : "listed"]);
  };
  const room = new Room(state, () => 1000);
  const host = new ClosingSocket();
  const guest = new ClosingSocket();
  assert.equal(await room.host(host, "K7Q2", true), true);
  await room.join(guest);
  await room.message(host, JSON.stringify({ type: "done" }));
  await room.message(guest, JSON.stringify({ type: "done" }));
  assert.equal(host.closed, "done");
  const sentBefore = host.sent.length + guest.sent.length;
  await room.closed(host);
  await room.closed(guest);
  assert.equal(host.sent.length + guest.sent.length, sentBefore);
  // The connected room's listing is the host's to update; its sockets closing do not drop it.
  assert.deepEqual(published, [["K7Q2", "listed"], ["K7Q2", "listed"]]);
  // A signal to a peer that just closed is dropped, not thrown.
  const other = new Room(new LingeringState(), () => 1000);
  const lone = new ClosingSocket();
  const gone = new ClosingSocket();
  await other.host(lone, "M4XP");
  await other.join(gone);
  gone.close(1001, "gone");
  await other.message(lone, JSON.stringify({ type: "signal", data: { sdp: "x" } }));
  await other.closed(gone);
  assert.deepEqual(lone.last(), { type: "error", reason: "left" });
});

test("a taken code, a room without host and a full room are refused", async () => {
  const { room } = await pairedRoom();
  assert.equal(await room.host(new FakeSocket(), "K7Q2"), false);
  const third = new FakeSocket();
  await room.join(third);
  assert.deepEqual(third.last(), { type: "error", reason: "full" });
  assert.equal(third.closed, "full");

  const empty = new Room(new FakeState());
  const lost = new FakeSocket();
  await empty.join(lost);
  assert.deepEqual(lost.last(), { type: "error", reason: "no-room" });
});

test("a peer that leaves before both are connected tells the other, and the room expires", async () => {
  const { room, host, guest } = await pairedRoom();
  guest.close(1001, "gone");
  await room.closed(guest);
  assert.deepEqual(host.last(), { type: "error", reason: "left" });
  assert.equal(host.closed, "left");

  const state = new FakeState();
  const waiting = new Room(state);
  const alone = new FakeSocket();
  await waiting.host(alone, "M4XP");
  await waiting.alarm();
  assert.deepEqual(alone.last(), { type: "error", reason: "expired" });
  assert.equal(state.storage.size, 0);
});

test("only a room its host asked to list goes in the directory, never a private one", async () => {
  const published: [string, unknown][] = [];
  const state = new FakeState();
  (state as RoomState).publish = async (code, listing) => {
    published.push([code, listing === null ? null : { ...(listing as object) }]);
  };
  const quiet = new Room(state, () => 1000);
  assert.equal(await quiet.host(new FakeSocket(), "K7Q2"), true);
  await quiet.join(new FakeSocket());
  await quiet.close();
  assert.deepEqual(published, []);

  const listedState = new FakeState();
  (listedState as RoomState).publish = async (code, listing) => {
    published.push([code, listing === null ? null : { ...(listing as object) }]);
  };
  const listed = new Room(listedState, () => 1000);
  assert.equal(await listed.host(new FakeSocket(), "M4XP", true), true);
  await listed.join(new FakeSocket());
  await listed.close();
  assert.deepEqual(published.map(([code, listing]) => [code, listing === null ? null : (listing as { players: number }).players]),
    [["M4XP", 1], ["M4XP", 2], ["M4XP", null]]);
});

test("a seated room goes on while its host waits, up to its lifetime, then expires", async () => {
  const state = new FakeState();
  let now = 1000;
  const room = new Room(state, () => now);
  const host = new FakeSocket();
  assert.equal(await room.host(host, "K7Q2", { seats: 4, token: "t" }), true);
  assert.deepEqual(host.sent[0], { type: "room", code: "K7Q2", token: "t", seats: 4 });
  assert.equal(state.alarm, 1000 + SEAT_CHECK_MS);
  now += SEAT_CHECK_MS;
  await room.alarm();
  assert.equal(host.closed, null);
  assert.equal(state.alarm, now + SEAT_CHECK_MS);
  now = 1000 + SEATED_LIFETIME_MS;
  await room.alarm();
  assert.deepEqual(host.last(), { type: "error", reason: "expired" });
  assert.equal(state.storage.size, 0);
});

test("a seated room whose game is under way outlives the lobby's hour, and waits a moment for its host", async () => {
  const state = new FakeState();
  let now = 1000;
  const room = new Room(state, () => now);
  const host = new FakeSocket();
  assert.equal(await room.host(host, "K7Q2", { seats: 4, token: "t" }), true);
  await room.message(host, JSON.stringify({ type: "seats", taken: 1, playing: true, open: true }));
  now = 1000 + SEATED_LIFETIME_MS;
  await room.alarm();
  assert.equal(host.closed, null);
  // Its host's line drops: the room waits for a seat again, then closes once the wait is over.
  host.closed = "gone";
  await room.closed(host);
  assert.equal(state.alarm, now + HOST_RETURN_MS);
  assert.notEqual(state.storage.size, 0);
  const back = new FakeSocket();
  await room.seat(back, "t", 1);
  assert.deepEqual(back.sent[0], { type: "room", code: "K7Q2", token: "t", seats: 4 });
  back.closed = "gone";
  await room.closed(back);
  now += HOST_RETURN_MS;
  await room.alarm();
  assert.equal(state.storage.size, 0);
  // However long a game goes, its room ends with the day.
  const day = new FakeState();
  now = 1000;
  const long = new Room(day, () => now);
  const longHost = new FakeSocket();
  await long.host(longHost, "M4XP", { seats: 3, token: "u" });
  await long.message(longHost, JSON.stringify({ type: "seats", taken: 1, playing: true }));
  now = 1000 + PLAYING_LIFETIME_MS;
  await long.alarm();
  assert.deepEqual(longHost.last(), { type: "error", reason: "expired" });
});

test("a full seated room lives on while its host keeps a socket waiting, and frees its seat when told", async () => {
  async function fill(withWaiting: boolean) {
    const state = new FakeState();
    let now = 1000;
    const room = new Room(state, () => now);
    let host = new FakeSocket();
    assert.equal(await room.host(host, "K7Q2", { seats: 4, token: "t" }), true);
    for (let taken = 1; taken <= 3; ++taken) {
      const guest = new FakeSocket();
      await room.join(guest);
      await room.message(host, JSON.stringify({ type: "done" }));
      await room.message(guest, JSON.stringify({ type: "done" }));
      assert.equal(host.closed, "done");
      await room.closed(host);
      await room.closed(guest);
      if (taken < 3 || withWaiting) {
        host = new FakeSocket();
        await room.seat(host, "t", taken);
      }
    }
    now += SEAT_CHECK_MS;
    await room.alarm();
    return { state, room, host };
  }
  // The host that keeps no socket once full loses its room at the next check: its next seat finds
  // no room.
  const lost = await fill(false);
  assert.equal(lost.state.storage.size, 0);
  const late = new FakeSocket();
  await lost.room.seat(late, "t", 2);
  assert.deepEqual(late.last(), { type: "error", reason: "no-room" });

  const kept = await fill(true);
  assert.equal(kept.host.closed, null);
  const turnedAway = new FakeSocket();
  await kept.room.join(turnedAway);
  assert.deepEqual(turnedAway.last(), { type: "error", reason: "full" });
  await kept.room.message(kept.host, JSON.stringify({ type: "seats", taken: 2, playing: true, open: true }));
  const joining = new FakeSocket();
  await kept.room.join(joining);
  assert.deepEqual(joining.sent[0], { type: "joined" });
  assert.deepEqual(kept.host.last(), { type: "peer" });
});

test("a finished pair holds its seat until its host counts its guests, or for a moment", async () => {
  const state = new FakeState();
  let now = 1000;
  const room = new Room(state, () => now);
  const host = new FakeSocket();
  assert.equal(await room.host(host, "K7Q2", { seats: 3, token: "t" }), true);
  await room.message(host, JSON.stringify({ type: "seats", taken: 1, playing: true, open: true }));
  const done = JSON.stringify({ type: "done" });
  // A guest comes back: the host's next socket opens while the pair connects, both say done.
  async function pairWith(waiting: FakeSocket): Promise<FakeSocket> {
    const guest = new FakeSocket();
    await room.join(guest);
    assert.deepEqual(guest.sent[0], { type: "joined" });
    const next = new FakeSocket();
    await room.seat(next, "t", 1);
    await room.message(waiting, done);
    await room.message(guest, done);
    await room.closed(waiting);
    await room.closed(guest);
    return next;
  }
  const full = async () => {
    const turnedAway = new FakeSocket();
    await room.join(turnedAway);
    assert.deepEqual(turnedAway.last(), { type: "error", reason: "full" });
  };
  let waiting = await pairWith(host);
  await full();
  // Its game link failed: the host says it still holds one guest, and the seat is free again.
  await room.message(waiting, JSON.stringify({ type: "seats", taken: 1, playing: true, open: true }));
  waiting = await pairWith(waiting);
  await full();
  // A host that never says it: the seat frees itself after a moment.
  now += JOIN_CONFIRM_MS;
  const freed = new FakeSocket();
  await room.join(freed);
  assert.deepEqual(freed.sent[0], { type: "joined" });
});
