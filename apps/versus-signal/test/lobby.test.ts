// node --test: a co-op lobby of four seats from start to close, recorded socket by socket and
// checked against the transcript the game's client replays (packages/testing/support/signal).
// DWE_UPDATE_TRANSCRIPT=1 writes the transcript again after a deliberate protocol change.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync, writeFileSync } from "node:fs";
import { connect, FakeWs, gone, say, server, type Server, type SocketEvent } from "./support/workers.ts";

const TRANSCRIPT = new URL("../../../packages/testing/support/signal/lobby-transcript.json", import.meta.url);
const NOW = 1_700_000_000_000;
const COMPAT = "coop-1.2.0-0123456789abcdef";
const HOST_QUERY = `public=1&seats=4&name=Mika&icon=egg&compat=${COMPAT}&mode=campaign`;

type Step = { socket: string } & Record<string, unknown>;

/** Every socket's opening, messages both ways and closing, in the order the server saw them. */
class Recorder {
  readonly signal: Server;
  #steps: (Step | SocketEvent)[] = [];
  #labels = new Map<FakeWs, string>();
  #code = "";

  constructor(signal: Server) {
    this.signal = signal;
    FakeWs.listener = (event) => this.#steps.push(event);
  }

  async open(label: string, path: string, ip = "1.2.3.4") {
    this.#steps.push({ socket: label, open: path });
    const opened = await connect(this.signal.env, path, ip);
    this.#labels.set(opened.server, label);
    return opened;
  }

  useCode(code: string) {
    this.#code = code;
  }

  async says(label: string, socket: FakeWs, value: object) {
    this.#steps.push({ socket: label, says: value });
    await say(this.signal, this.#code, socket, value);
  }

  async goes(label: string, socket: FakeWs) {
    this.#steps.push({ socket: label, gone: true });
    await gone(this.signal, this.#code, socket);
  }

  steps(): Step[] {
    FakeWs.listener = null;
    return this.#steps.map((step) => {
      if (!("socket" in step) || typeof step.socket === "string") return step as Step;
      const label = this.#labels.get(step.socket);
      assert.ok(label, "every socket the server used was opened by the lobby");
      return "sent" in step ? { socket: label, hears: JSON.parse(step.sent) } : { socket: label, closed: step.closed };
    });
  }
}

/** The room's code and token as placeholders: the server draws them at random. */
function normalized(steps: Step[], code: string, token: string): Step[] {
  const text = JSON.stringify(steps)
    .replaceAll(token, "<token>")
    .replaceAll(new RegExp(`(?<=["/])${code}(?=["/?])`, "g"), "<code>");
  return JSON.parse(text);
}

async function pairUp(lobby: Recorder, seat: { label: string; socket: FakeWs }, guest: { label: string; socket: FakeWs }) {
  await lobby.says(seat.label, seat.socket, { type: "signal", data: { description: "offer", type: "offer" } });
  await lobby.says(guest.label, guest.socket, { type: "signal", data: { description: "answer", type: "answer" } });
  await lobby.says(guest.label, guest.socket, { type: "signal", data: { candidate: "candidate:1", mid: "0" } });
  await lobby.says(guest.label, guest.socket, { type: "done" });
  await lobby.says(seat.label, seat.socket, { type: "done" });
  await lobby.goes(seat.label, seat.socket);
  await lobby.goes(guest.label, guest.socket);
}

async function listed(lobby: Recorder, label: string) {
  const snapshot = await lobby.open(label, `/v1/rooms?compat=${COMPAT}`);
  return (snapshot.heard()[0] as { rooms: Record<string, unknown>[] }).rooms;
}

async function playLobby(lobby: Recorder) {
  await lobby.open("info", "/v1/info");
  const host = await lobby.open("host", `/v1/host?${HOST_QUERY}`);
  const room = host.heard()[0] as { code: string; token: string };
  lobby.useCode(room.code);
  const seatPath = (taken: number) => `/v1/host/${room.code}?token=${room.token}&taken=${taken}`;
  const notice = (state: string) => lobby.open(`notice-${state}`, `/v1/rooms/${room.code}/state?token=${room.token}&state=${state}`);
  assert.deepEqual((await listed(lobby, "list-open")).map((r) => [r.players, r.capacity, r.state, r.phase]), [[1, 4, "waiting", "open"]]);

  const first = await lobby.open("guest-a", `/v1/join/${room.code}`, "5.6.7.8");
  await pairUp(lobby, { label: "host", socket: host.server }, { label: "guest-a", socket: first.server });
  await notice("connected");
  const seat1 = await lobby.open("seat-1", seatPath(1));
  const second = await lobby.open("guest-b", `/v1/join/${room.code}`, "5.6.7.9");
  await pairUp(lobby, { label: "seat-1", socket: seat1.server }, { label: "guest-b", socket: second.server });
  const seat2 = await lobby.open("seat-2", seatPath(2));
  assert.deepEqual((await listed(lobby, "list-two-guests")).map((r) => r.players), [3]);

  await lobby.says("seat-2", seat2.server, { type: "seats", taken: 1 });
  assert.deepEqual((await listed(lobby, "list-guest-left")).map((r) => r.players), [2]);

  await notice("playing");
  await lobby.says("seat-2", seat2.server, { type: "seats", taken: 1, playing: true, open: true });
  assert.deepEqual((await listed(lobby, "list-in-progress")).map((r) => [r.phase, r.state]), [["playing", "waiting"]]);
  const late = await lobby.open("guest-c", `/v1/join/${room.code}`, "5.6.7.10");
  await pairUp(lobby, { label: "seat-2", socket: seat2.server }, { label: "guest-c", socket: late.server });

  const seat3 = await lobby.open("seat-3", seatPath(2));
  await lobby.says("seat-3", seat3.server, { type: "seats", taken: 2, playing: true, open: false });
  assert.deepEqual(await listed(lobby, "list-closed-to-new"), []);
  await notice("closed");
  await lobby.goes("seat-3", seat3.server);
  assert.deepEqual(await listed(lobby, "list-after-close"), []);
  return room;
}

test("a co-op lobby of four plays as the transcript the game's client replays says", async () => {
  const realNow = Date.now;
  Date.now = () => NOW;
  try {
    const lobby = new Recorder(server());
    const room = await playLobby(lobby);
    const transcript = { server: "wss://signal.test", compat: COMPAT, steps: normalized(lobby.steps(), room.code, room.token) };
    if (process.env.DWE_UPDATE_TRANSCRIPT === "1") {
      writeFileSync(TRANSCRIPT, `${JSON.stringify(transcript, null, 1)}\n`);
    }
    assert.deepEqual(transcript, JSON.parse(readFileSync(TRANSCRIPT, "utf8")));
  } finally {
    Date.now = realNow;
  }
});
