import { RoomStore } from "../rooms.ts"

declare const self: Worker

self.onmessage = ({ data: { filename, prefix } }) => {
  const store = RoomStore.open(filename)
  try {
    self.postMessage("ready")
    self.onmessage = () => {
      try {
        const sessions = Array.from({ length: 250 }, (_, created) => ({
          id: created === 0 ? "shared" : `${prefix}-${created}`,
          projectID: "project",
          time: { created },
        }))
        self.postMessage(store.allocate(sessions))
      } finally {
        store.close()
      }
    }
  } catch (error) {
    store.close()
    throw error
  }
}
