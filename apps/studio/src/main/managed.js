import { app } from 'electron'
import { promises as fs } from 'node:fs'
import path from 'node:path'
import { emit, readJson, studio, writeAtomically } from './state.js'

// The games Studio launched outlive it: their PIDs and log files are kept in the user data, so a new
// Studio reattaches their output.
const managedSessionPath = () => path.join(app.getPath('userData'), 'managed-games.json')
export const managedLogPath = (kind, stream) => path.join(app.getPath('userData'), 'process-logs', `${kind}.${stream}.log`)
const streams = ['stdout', 'stderr']
let persistChain = Promise.resolve()
let pollBusy = false

export function persistManagedSessions() {
  const filePath = managedSessionPath()
  const snapshot = JSON.stringify([...studio.managedSessions.values()], null, 2)
  persistChain = persistChain.catch(() => {}).then(async () => {
    await fs.mkdir(path.dirname(filePath), { recursive: true })
    await writeAtomically(filePath, snapshot)
  })
  return persistChain
}

export async function managedProcessIsAlive(record) {
  if (!record || !Number.isInteger(record.pid) || record.pid <= 0) return false
  try {
    process.kill(record.pid, 0)
    if (process.platform !== 'linux') return true
    const commandLine = await fs.readFile(`/proc/${record.pid}/cmdline`, 'utf8')
    const expected = record.kind === 'game' ? 'dwe-game' : 'duckstation'
    return commandLine.includes(expected)
  } catch { return false }
}

/** Where a reattached log starts: its last 20 KB. */
async function logTailOffset(kind, stream) {
  try {
    const stat = await fs.stat(managedLogPath(kind, stream))
    return Math.max(0, stat.size - 20_000)
  } catch { return 0 }
}

export async function restoreManagedSessions() {
  const records = await readJson(managedSessionPath(), [])
  for (const record of Array.isArray(records) ? records : []) {
    if (!['game', 'duckstation'].includes(record?.kind) || !(await managedProcessIsAlive(record))) continue
    const offsets = { stdout: await logTailOffset(record.kind, 'stdout'), stderr: await logTailOffset(record.kind, 'stderr') }
    studio.managedSessions.set(record.kind, { ...record, offsets })
  }
  await persistManagedSessions()
}

const windowReady = () => studio.window && !studio.window.isDestroyed() && !studio.window.webContents.isLoading()

/** Sends what a managed game wrote to a log since the last poll (64 KB at most). */
async function forwardNewOutput(kind, record, stream) {
  const logPath = managedLogPath(kind, stream)
  const stat = await fs.stat(logPath)
  let offset = record.offsets[stream] || 0
  if (offset > stat.size) offset = 0
  if (offset === stat.size) return
  const length = Math.min(64_000, stat.size - offset)
  const buffer = Buffer.alloc(length)
  const handle = await fs.open(logPath, 'r')
  try { await handle.read(buffer, 0, length, offset) } finally { await handle.close() }
  record.offsets[stream] = offset + length
  if (windowReady()) emit('process:output', { kind, stream, text: buffer.toString('utf8') })
}

export async function pollManagedLogs() {
  if (pollBusy) return
  pollBusy = true
  try {
    for (const [kind, record] of studio.managedSessions) {
      if (!(await managedProcessIsAlive(record))) {
        studio.managedSessions.delete(kind)
        emit('process:state', { kind, running: false })
        await persistManagedSessions()
        continue
      }
      for (const stream of streams) await forwardNewOutput(kind, record, stream).catch(() => {})
    }
  } finally {
    pollBusy = false
  }
}
