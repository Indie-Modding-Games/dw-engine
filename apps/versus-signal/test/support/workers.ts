// The whole server as the game sees it, over a fake Workers runtime (WebSocketPair, 101 responses,
// Durable Objects in memory). Importing this installs the fakes on globalThis.
import assert from "node:assert/strict";
import worker, { DirectoryObject, RoomObject, type Env } from "../../src/worker.ts";

/** What a fake socket did: a message it sent (the other side heard it) or its closing. */
export type SocketEvent = { socket: FakeWs; sent: string } | { socket: FakeWs; closed: string };

export class FakeWs {
  /** Every socket's sends and closes, in order, while a test listens (null: nobody does). */
  static listener: ((event: SocketEvent) => void) | null = null;
  sent: string[] = [];
  closed: string | null = null;
  peer: FakeWs | null = null;
  accept(): void {}
  send(text: string): void {
    this.sent.push(text);
    FakeWs.listener?.({ socket: this, sent: text });
  }
  close(_code?: number, reason?: string): void {
    this.closed = reason ?? "";
    FakeWs.listener?.({ socket: this, closed: this.closed });
  }
}

(globalThis as Record<string, unknown>).WebSocketPair = class {
  0 = new FakeWs();
  1 = new FakeWs();
  constructor() {
    this[0].peer = this[1];
    this[1].peer = this[0];
  }
};
const NodeResponse = globalThis.Response;
// Node's Response takes no 101: an upgrade answers 200 here, keeping its client socket.
class WorkerResponse extends NodeResponse {
  webSocket: FakeWs | null = null;
  constructor(body?: BodyInit | null, init?: ResponseInit & { webSocket?: FakeWs }) {
    const upgrade = init?.status === 101;
    super(body, upgrade ? { ...init, status: 200 } : init);
    if (upgrade) {
      this.webSocket = init!.webSocket ?? null;
      Object.defineProperty(this, "status", { value: 101 });
    }
  }
}
globalThis.Response = WorkerResponse as typeof Response;

/** A Durable Object namespace that makes each object once, by name. */
function namespace<T>(make: () => T) {
  const objects = new Map<string, T>();
  return {
    objects,
    idFromName: (name: string) => name,
    get(id: unknown) {
      const name = String(id);
      if (!objects.has(name)) objects.set(name, make());
      const object = objects.get(name) as { fetch(request: Request): Promise<Response> };
      return { fetch: (request: Request) => object.fetch(request) };
    },
  };
}

function roomContext() {
  const tags = new Map<FakeWs, string[]>();
  const storage = new Map<string, unknown>();
  return {
    tags,
    acceptWebSocket(socket: FakeWs, given: string[]) {
      tags.set(socket, given);
    },
    getWebSockets(tag?: string) {
      return [...tags].filter(([s, t]) => s.closed === null && (!tag || t.includes(tag))).map(([s]) => s);
    },
    getTags: (socket: FakeWs) => tags.get(socket) ?? [],
    storage: {
      get: async (key: string) => storage.get(key),
      put: async (key: string, value: unknown) => void storage.set(key, value),
      deleteAll: async () => storage.clear(),
      deleteAlarm: async () => {},
      setAlarm: async (_at: number) => {},
    },
  };
}

function memory() {
  const map = new Map<string, unknown>();
  return { get: async (key: string) => structuredClone(map.get(key)), put: async (key: string, value: unknown) => void map.set(key, structuredClone(value)) };
}

export function server(extra: Partial<Env> = {}) {
  const contexts: ReturnType<typeof roomContext>[] = [];
  const rooms = namespace(() => {
    const context = roomContext();
    contexts.push(context);
    return { context, object: new RoomObject(context as never, env) };
  });
  const roomsNamespace = {
    idFromName: rooms.idFromName,
    get: (id: unknown) => {
      rooms.get(id);
      const { object } = rooms.objects.get(String(id))!;
      return { fetch: (request: Request) => object.fetch(request) };
    },
  };
  const env: Env = {
    ROOMS: roomsNamespace,
    DIRECTORY: namespace(() => new DirectoryObject({ storage: memory() })),
    ...extra,
  };
  return { env, rooms };
}

export type Server = ReturnType<typeof server>;

/** A WebSocket request to the server; what it heard, and its server side to talk on. */
export async function connect(env: Env, path: string, ip = "1.2.3.4", headers: Record<string, string> = {}) {
  const response = await worker.fetch(new Request(`https://signal.test${path}`, {
    headers: { Upgrade: "websocket", "CF-Connecting-IP": ip, ...headers },
  }), env) as WorkerResponse;
  assert.equal(response.status, 101, `${path} upgrades`);
  const client = response.webSocket!;
  return { heard: () => client.peer!.sent.map((text) => JSON.parse(text)), server: client.peer! };
}

/** What a peer sends its room (the room object's webSocketMessage). */
export async function say(env: Server, code: string, socket: FakeWs, value: object) {
  await env.rooms.objects.get(code)!.object.webSocketMessage(socket as never, JSON.stringify(value));
}

/** A peer's socket closing (the room object's webSocketClose). */
export async function gone(env: Server, code: string, socket: FakeWs) {
  socket.closed ??= "gone";
  await env.rooms.objects.get(code)!.object.webSocketClose(socket as never);
}

export async function list(env: Env, query = "", ip = "1.2.3.4") {
  const response = await worker.fetch(new Request(`https://signal.test/v1/rooms${query}`, {
    headers: { "CF-Connecting-IP": ip },
  }), env);
  return { status: response.status, body: await response.json() as { rooms?: Record<string, unknown>[]; error?: string } };
}

export async function post(env: Env, code: string, body: unknown) {
  const response = await worker.fetch(new Request(`https://signal.test/v1/rooms/${code}/state`, {
    method: "POST",
    body: JSON.stringify(body),
  }), env);
  return response.status;
}
