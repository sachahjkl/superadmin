import { expect, test } from "bun:test"
import { mkdtemp, rm } from "node:fs/promises"
import { join } from "node:path"
import { listPrimarySessions, RoomStore, type Room } from "./rooms.ts"

function session(id: string, created: number, projectID = "project") {
  return { id, projectID, title: id, time: { created, archived: undefined as number | undefined } }
}

test("lists primary sessions across pages, including archived sessions and an empty final page", async () => {
  const archived = session("archived", 1)
  archived.time.archived = 5
  const recent = session("recent", 4)
  const pages = [
    { data: [recent, archived], cursor: { next: "second" } },
    { data: [archived, session("same-time", 1)], cursor: { next: "empty" } },
    { data: [], cursor: { next: null } },
  ]
  const expectedCursors = [undefined, "second", "empty"]
  const sessions = await listPrimarySessions(async (input) => {
    expect(input).toEqual({ parentID: null, limit: 50, cursor: expectedCursors.shift() })
    return pages.shift()!
  })
  expect(pages).toHaveLength(0)
  const store = RoomStore.open(":memory:")
  try {
    expect(store.allocate(sessions)).toEqual([
      { sessionID: "archived", projectID: "project", slot: 0 },
      { sessionID: "same-time", projectID: "project", slot: 1 },
      { sessionID: "recent", projectID: "project", slot: 2 },
    ])
  } finally {
    store.close()
  }
})

test("stops a repeated cursor and accepts an empty inventory", async () => {
  await expect(listPrimarySessions(async () => ({ data: [], cursor: { next: "loop" } }))).rejects.toThrow(
    "repeated the session list cursor",
  )
  expect(await listPrimarySessions(async () => ({ data: [], cursor: {} }))).toEqual([])
})

test("keeps slots across rename, archive, removal and reopening; starts each project at zero", async () => {
  const directory = await mkdtemp(join(import.meta.dir, ".test-slots-"))
  const filename = join(directory, "rooms.sqlite")
  const oldest = session("oldest", 0)
  const newer = session("newer", 1)
  const a = { sessionID: "oldest", projectID: "project", slot: 0 }
  const b = { sessionID: "newer", projectID: "project", slot: 1 }
  let store = RoomStore.open(filename)
  try {
    expect(store.allocate([])).toEqual([])
    expect(store.allocate([newer, oldest])).toEqual([a, b])
    store.close()
    store = RoomStore.open(filename)
    newer.time.archived = 2
    newer.title = "Renamed"
    expect(store.allocate([newer])).toEqual([b])
    expect(store.allocate([newer, session("next", 2), session("other", 3, "other")])).toEqual([
      b,
      { sessionID: "next", projectID: "project", slot: 2 },
      { sessionID: "other", projectID: "other", slot: 0 },
    ])
    expect(store.allocate([oldest])).toEqual([a])
  } finally {
    store.close()
    await rm(directory, { recursive: true, force: true })
  }
})

test("allocates unique consecutive slots from concurrent SQLite connections", async () => {
  const directory = await mkdtemp(join(import.meta.dir, ".test-concurrent-"))
  const filename = join(directory, "rooms.sqlite")
  const workers = ["a", "b"].map((prefix) => {
    const worker = new Worker(new URL("./test-support/allocate.ts", import.meta.url))
    worker.postMessage({ filename, prefix })
    return worker
  })
  function message<T>(worker: Worker) {
    return new Promise<T>((resolve, reject) => {
      worker.onmessage = ({ data }) => resolve(data)
      worker.onerror = reject
    })
  }

  try {
    expect(await Promise.all(workers.map((worker) => message<string>(worker)))).toEqual(["ready", "ready"])
    const results = workers.map((worker) => message<Room[]>(worker))
    for (const worker of workers) worker.postMessage("allocate")
    const [a, b] = await Promise.all(results)
    expect(a![0]).toEqual({ sessionID: "shared", projectID: "project", slot: 0 })
    expect(b![0]).toEqual(a![0])
    const slots = [...a!.slice(1), ...b!.slice(1)].map((room) => room.slot).sort((a, b) => a - b)
    expect(slots).toEqual(Array.from({ length: 498 }, (_, index) => index + 1))
  } finally {
    for (const worker of workers) worker.terminate()
    await rm(directory, { recursive: true, force: true })
  }
})
