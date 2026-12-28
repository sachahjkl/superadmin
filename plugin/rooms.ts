import { Database } from "bun:sqlite"

export interface Room {
  sessionID: string
  projectID: string
  slot: number
}

interface Session {
  id: string
  projectID: string
  time: { created: number }
}

type List = (input: { parentID: null; limit: number; cursor?: string }) => Promise<{
  data: readonly Session[]
  cursor: { next?: string | null }
}>

export async function listPrimarySessions(list: List): Promise<Session[]> {
  const sessions = new Map<string, Session>()
  const cursors = new Set<string>()
  let cursor: string | undefined
  do {
    // Omit the archive, directory and project filters to include every primary session.
    const page = await list({ parentID: null, limit: 50, cursor })
    for (const {
      id,
      projectID,
      time: { created },
    } of page.data) {
      if (!sessions.has(id)) sessions.set(id, { id, projectID, time: { created } })
    }

    cursor = page.cursor.next ?? undefined
    if (cursor === undefined) break
    if (cursors.has(cursor)) throw new Error("OpenCode repeated the session list cursor")
    cursors.add(cursor)
  } while (true)
  return [...sessions.values()]
}

export class RoomStore {
  private constructor(private readonly db: Database) {}

  static open(filename: string): RoomStore {
    const db = new Database(filename, { create: true, strict: true })
    try {
      db.exec("PRAGMA busy_timeout = 5000")
      db.exec(`
        CREATE TABLE IF NOT EXISTS rooms (
          projectID TEXT NOT NULL,
          sessionID TEXT NOT NULL,
          slot INTEGER NOT NULL CHECK (slot >= 0),
          PRIMARY KEY (projectID, sessionID),
          UNIQUE (projectID, slot)
        )
      `)
      return new RoomStore(db)
    } catch (error) {
      db.close()
      throw error
    }
  }

  allocate(sessions: readonly Session[]): Room[] {
    // Session pages follow OpenCode's list order. Room allocation follows creation time.
    const ordered = [...sessions].sort(
      (a, b) => a.time.created - b.time.created || (a.id < b.id ? -1 : Number(a.id > b.id)),
    )
    const get = this.db.query<{ slot: number }, [string, string]>(
      "SELECT slot FROM rooms WHERE projectID = ? AND sessionID = ?",
    )
    const next = this.db.query<{ slot: number }, [string]>(
      "SELECT COALESCE(MAX(slot) + 1, 0) AS slot FROM rooms WHERE projectID = ?",
    )
    const insert = this.db.query("INSERT INTO rooms (projectID, sessionID, slot) VALUES (?, ?, ?)")

    // Lock before reading slots so independent connections cannot reserve the same slot.
    return this.db
      .transaction(() =>
        ordered.map(({ id: sessionID, projectID }) => {
          const existing = get.get(projectID, sessionID)
          if (existing) return { sessionID, projectID, slot: existing.slot }
          const slot = next.get(projectID)!.slot
          insert.run(projectID, sessionID, slot)
          return { sessionID, projectID, slot }
        }),
      )
      .immediate()
  }

  close() {
    this.db.close()
  }
}
