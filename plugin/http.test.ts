import { expect, test } from "bun:test"
import { copyFile, mkdir, mkdtemp, readdir, rm, stat, writeFile } from "node:fs/promises"
import { join } from "node:path"
import type { Room } from "./rooms.ts"

interface Session {
  id: string
  projectID: string
  time: { created: number }
}

const httpTest = (process.env.SUPERADMIN_HTTP_TEST === "1" ? test : test.skip).each(["default", "override"])

httpTest(
  "serves the real rooms RPC with %s storage",
  async (storage) => {
    const opencode = Bun.which("opencode")
    if (!opencode) throw new Error("OpenCode V2 must be on PATH")
    const directory = await mkdtemp(join(import.meta.dir, ".test-http-"))
    const home = join(directory, "home")
    const config = join(directory, "config", "opencode")
    const otherLocation = join(directory, "other")
    const plugin = join(directory, "plugin")
    const runtime = join(directory, "run")
    const tmp = join(directory, "tmp")
    const password = "superadmin-http-test"
    const useOverride = storage === "override"
    const state = useOverride ? join(directory, "state") : join(home, ".local", "state")
    const roomRoot = join(state, "opencode", "superadmin")
    const env = {
      PATH: process.env.PATH ?? "",
      HOME: home,
      XDG_CONFIG_HOME: join(directory, "config"),
      XDG_DATA_HOME: join(directory, "data"),
      XDG_CACHE_HOME: join(directory, "cache"),
      XDG_RUNTIME_DIR: runtime,
      TMPDIR: tmp,
      ...(useOverride ? { XDG_STATE_HOME: state, OPENCODE_DB: join(directory, "test.sqlite") } : {}),
      OPENCODE_DISABLE_AUTOUPDATE: "1",
      OPENCODE_DISABLE_CLAUDE_CODE: "1",
      OPENCODE_DISABLE_MODELS_FETCH: "1",
      OPENCODE_DISABLE_PROJECT_CONFIG: "1",
      OPENCODE_SERVER_PASSWORD: password,
      GIT_CEILING_DIRECTORIES: directory,
      GIT_CONFIG_NOSYSTEM: "1",
    }
    try {
      await Promise.all(
        [home, config, otherLocation, plugin, runtime, tmp].map((path) => mkdir(path, { recursive: true })),
      )
      await Promise.all(
        ["index.ts", "rpc.ts", "rooms.ts", "package.json"].map((file) =>
          copyFile(join(import.meta.dir, file), join(plugin, file)),
        ),
      )
      await writeFile(join(config, "opencode.json"), JSON.stringify({ plugins: [plugin] }))

      const server = Bun.spawn(
        [opencode, "--log-level", "warn", "--print-logs", "serve", "--hostname", "127.0.0.1", "--port", "0"],
        {
          cwd: home,
          env,
          stdin: "ignore",
          stdout: "pipe",
          stderr: "pipe",
        },
      )
      const stdout = server.stdout.getReader()
      const stderr = server.stderr.text()
      const startup = AbortSignal.timeout(8_000)
      const cancelStartup = () => void stdout.cancel()
      startup.addEventListener("abort", cancelStartup, { once: true })
      let failed = true
      try {
        let output = ""
        let baseURL: string | undefined
        while (!baseURL) {
          const chunk = await stdout.read()
          if (chunk.done) throw new Error("The isolated server did not announce a loopback URL")
          output += new TextDecoder().decode(chunk.value)
          baseURL = /server listening on (http:\/\/127\.0\.0\.1:\d+)\s/.exec(output)?.[1]
        }
        startup.removeEventListener("abort", cancelStartup)

        async function request<T>(method: string, path: string, body?: unknown): Promise<T> {
          const response = await fetch(baseURL + path, {
            method,
            headers: {
              authorization: `Basic ${btoa(`opencode:${password}`)}`,
              "content-type": "application/json",
            },
            body: body === undefined ? undefined : JSON.stringify(body),
            signal: AbortSignal.timeout(5_000),
          })
          const text = await response.text()
          if (!response.ok) throw new Error(`${method} ${path}: ${response.status} ${text}`)
          return JSON.parse(text || "null") as T
        }

        function rooms(query = "") {
          return request<{ output: { rooms: Room[] } }>("POST", "/api/rpc/superadmin/rooms" + query, { input: {} })
        }
        async function create(body: object = {}) {
          return (await request<{ data: Session }>("POST", "/api/session", body)).data
        }

        async function waitForPlugin(query = "") {
          const deadline = AbortSignal.timeout(5_000)
          while (!deadline.aborted) {
            const { data } = await request<{ data: { id: string }[] }>("GET", "/api/plugin" + query)
            if (data.some((entry) => entry.id === "superadmin")) return
          }
          throw new Error("OpenCode did not activate Superadmin")
        }

        await waitForPlugin()
        await expect(stat(roomRoot)).rejects.toMatchObject({ code: "ENOENT" })
        await writeFile(roomRoot, "fixture blocks the room directory")
        await expect(rooms()).rejects.toThrow('500 {"_tag":"RpcInternalError","type":"rpc.internal"')
        await rm(roomRoot)
        expect(await rooms()).toEqual({ output: { rooms: [] } })
        expect((await stat(roomRoot)).mode & 0o777).toBe(0o700)
        const entries = await readdir(roomRoot)
        if (useOverride) {
          expect(entries).toHaveLength(1)
          expect(entries[0]).toMatch(/^[a-f0-9]{64}$/)
          const namespace = join(roomRoot, entries[0]!)
          expect((await stat(namespace)).mode & 0o777).toBe(0o700)
          expect(await Bun.file(join(namespace, "rooms.sqlite")).exists()).toBe(true)
        } else {
          expect(entries).toEqual(["rooms.sqlite"])
        }

        const oldest = await create({ title: "Original" })
        const other = await create({ title: "Other location", location: { directory: otherLocation } })
        const child = await create({ parentID: oldest.id })
        const sessions = [oldest, other]
        for (let index = 0; index < 50; index++) sessions.push(await create())
        sessions.sort((a, b) => a.time.created - b.time.created || (a.id < b.id ? -1 : Number(a.id > b.id)))
        const expected = sessions.map((session, slot) => ({
          sessionID: session.id,
          projectID: session.projectID,
          slot,
        }))
        const location = `?location%5Bdirectory%5D=${encodeURIComponent(otherLocation)}`
        await waitForPlugin(location)
        const [initial, simultaneous] = await Promise.all([rooms(), rooms(location)])
        expect(simultaneous).toEqual(initial)
        expect(initial.output.rooms).toEqual(expected)
        expect(initial.output.rooms.find(({ sessionID }) => sessionID === child.id)).toBeUndefined()

        await request("PATCH", "/api/session/" + oldest.id, { title: "Renamed", archived: true })
        expect(await rooms()).toEqual(initial)
        await request("DELETE", "/api/session/" + oldest.id)
        const next = await create()
        const updated = (await rooms()).output.rooms
        expect(updated.filter(({ sessionID }) => sessionID !== next.id)).toEqual(
          initial.output.rooms.filter(({ sessionID }) => sessionID !== oldest.id),
        )
        expect(updated).toContainEqual({ sessionID: next.id, projectID: oldest.projectID, slot: expected.length })
        failed = false
      } finally {
        await stdout.cancel()
        server.kill("SIGKILL")
        await server.exited
        const log = await stderr
        if (failed && log) console.error(log.replaceAll(password, "[test password]"))
      }
    } finally {
      await rm(directory, { recursive: true, force: true })
    }
  },
  25_000,
)
