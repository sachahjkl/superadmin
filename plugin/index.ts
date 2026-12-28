import { Plugin } from "@opencode/plugin"
import { createHash } from "node:crypto"
import { mkdir } from "node:fs/promises"
import { homedir } from "node:os"
import { join } from "node:path"
import { listPrimarySessions, RoomStore } from "./rooms.ts"
import { Superadmin } from "./rpc.ts"

let memoryStore: RoomStore | undefined

async function openServerStore(override: string | undefined) {
  if (override === ":memory:") return { store: (memoryStore ??= RoomStore.open(":memory:")) }

  const state = process.env.XDG_STATE_HOME || join(homedir(), ".local", "state")
  const root = join(state, "opencode", "superadmin")
  // Use the override as an opaque namespace so Superadmin never resolves OpenCode's database path.
  const directory = override === undefined ? root : join(root, createHash("sha256").update(override).digest("hex"))
  await mkdir(directory, { recursive: true, mode: 0o700 })
  const store = RoomStore.open(join(directory, "rooms.sqlite"))
  return { store, close: () => store.close() }
}

export default Plugin.define({
  id: "superadmin",
  async setup(ctx) {
    const override = process.env.OPENCODE_DB
    let opening: ReturnType<typeof openServerStore> | undefined
    let closed = false
    await ctx.rpc.register(Superadmin, {
      rooms: async (_input, { signal }) => {
        const sessions = await listPrimarySessions((input) => ctx.session.list(input, { signal }))
        signal.throwIfAborted()
        if (closed) throw new Error("Superadmin is unloading")
        opening ??= openServerStore(override).catch((error) => {
          opening = undefined
          throw error
        })
        const { store } = await opening
        signal.throwIfAborted()
        if (closed) throw new Error("Superadmin is unloading")
        return { rooms: store.allocate(sessions) }
      },
    })
    return async () => {
      closed = true
      const handle = await opening?.catch(() => undefined)
      handle?.close?.()
    }
  },
})
