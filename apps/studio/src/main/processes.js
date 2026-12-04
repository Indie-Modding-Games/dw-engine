import { desktopCapturer } from 'electron'
import { execFileSync, spawn } from 'node:child_process'
import * as fsSync from 'node:fs'
import { promises as fs } from 'node:fs'
import path from 'node:path'
import { managedLogPath, managedProcessIsAlive, persistManagedSessions } from './managed.js'
import { emit, studio, t } from './state.js'

// The games (and DuckStation) write to log files Studio polls, so they outlive Studio; the build and
// the terminal pipe their output straight to the window.
const isManaged = (kind) => kind === 'game' || kind === 'duckstation'

function openManagedLogs(kind) {
  fsSync.mkdirSync(path.dirname(managedLogPath(kind, 'stdout')), { recursive: true })
  return [fsSync.openSync(managedLogPath(kind, 'stdout'), 'a'), fsSync.openSync(managedLogPath(kind, 'stderr'), 'a')]
}

function spawnWithLogs(kind, command, args, options) {
  const logs = isManaged(kind) ? openManagedLogs(kind) : []
  const stdio = logs.length ? ['ignore', ...logs] : [options.stdin ? 'pipe' : 'ignore', 'pipe', 'pipe']
  try {
    return spawn(command, args, {
      cwd: options.cwd || studio.projectRoot,
      env: { ...process.env, ...options.env },
      stdio,
      detached: process.platform !== 'win32'
    })
  } finally {
    for (const fd of logs) fsSync.closeSync(fd)
  }
}

function rememberManaged(kind, child, command, args, cwd) {
  studio.managedSessions.set(kind, {
    kind,
    pid: child.pid,
    command,
    args,
    cwd,
    startedAt: new Date().toISOString(),
    offsets: { stdout: 0, stderr: 0 }
  })
  void persistManagedSessions().catch((error) => emit('process:output', { kind, stream: 'stderr', text: `${t('Could not save the session: {message}', { message: error.message })}\n` }))
}

function forwardOutput(kind, child) {
  const forward = (stream) => (chunk) => emit('process:output', { kind, stream, text: chunk.toString() })
  child.stdout?.on('data', forward('stdout'))
  child.stderr?.on('data', forward('stderr'))
  child.on('error', (error) => emit('process:output', { kind, stream: 'stderr', text: `${error.message}\n` }))
  child.on('close', (code, signal) => {
    studio.processes.delete(kind)
    if (studio.managedSessions.delete(kind)) void persistManagedSessions().catch(() => {})
    emit('process:state', { kind, running: false, code, signal })
    emit('process:exit', { kind, code, signal })
  })
}

export function startProcess(kind, command, args, options = {}) {
  if (studio.processes.get(kind) || studio.managedSessions.get(kind)) throw new Error(t('{kind} is already running.', { kind }))
  const managed = isManaged(kind)
  const child = spawnWithLogs(kind, command, args, options)
  studio.processes.set(kind, child)
  if (managed && Number.isInteger(child.pid)) rememberManaged(kind, child, command, args, options.cwd || studio.projectRoot)
  emit('process:state', { kind, running: true, managed, pid: child.pid })
  forwardOutput(kind, child)
  return { kind, pid: child.pid }
}

/** Ends a process Studio launched (its whole group); false when there is none. */
export async function stopProcess(kind) {
  const child = studio.processes.get(kind)
  const managed = studio.managedSessions.get(kind)
  if (!child && !managed) return false
  const pid = child?.pid || managed?.pid
  if (managed && !child && !(await managedProcessIsAlive(managed))) {
    studio.managedSessions.delete(kind)
    await persistManagedSessions().catch(() => {})
    return false
  }
  try {
    if (process.platform === 'win32') child ? child.kill('SIGTERM') : process.kill(pid, 'SIGTERM')
    else process.kill(-pid, 'SIGTERM')
  } catch {
    child?.kill('SIGTERM')
  }
  studio.managedSessions.delete(kind)
  await persistManagedSessions().catch(() => {})
  return true
}

/** On quit: the build and the terminal end, the games stay open. */
export function stopUnmanagedProcesses() {
  for (const [kind, child] of studio.processes) {
    if (isManaged(kind)) continue
    try { process.platform === 'win32' ? child.kill('SIGTERM') : process.kill(-child.pid, 'SIGTERM') }
    catch { child.kill('SIGTERM') }
  }
}

export const processStates = () => Object.fromEntries(['game', 'duckstation'].map((kind) => [kind, {
  running: studio.processes.has(kind) || studio.managedSessions.has(kind),
  managed: studio.processes.has(kind) || studio.managedSessions.has(kind),
  pid: studio.processes.get(kind)?.pid || studio.managedSessions.get(kind)?.pid || null
}]))

async function findExistingGameWindow(kind) {
  const sources = await desktopCapturer.getSources({ types: ['window'], thumbnailSize: { width: 0, height: 0 }, fetchWindowIcons: false })
  const engine = sources.filter((source) => /\b(dwe(?:-game)?|dw1)\b/i.test(source.name))
  const duckstation = sources.filter((source) => /duckstation|psx|playstation|\b(?:SLUS|SCUS|SLES|SCES)[-_ ]?\d{3,}/i.test(source.name))
  const worldTitle = sources.filter((source) => /digimon world/i.test(source.name))
  if (kind === 'game') return engine[0] || (!duckstation.length ? worldTitle[0] : null) || null
  return duckstation[0] || (engine.length ? worldTitle[0] : null) || null
}

/** A game window already open (started outside Studio) is attached instead of launching a copy. */
async function attachOpenWindow(kind) {
  if (!(await findExistingGameWindow(kind))) return null
  emit('process:state', { kind, running: true, managed: false, attached: true })
  return { kind, attached: true }
}

export async function runGame() {
  if (studio.managedSessions.has('game')) throw new Error(t('DWE Engine is already open; select its window again to attach it.'))
  return (await attachOpenWindow('game')) || startProcess('game', 'bash', ['packages/tooling/studio-run.sh'])
}

export async function launchDuckstation(discPath) {
  if (studio.managedSessions.has('duckstation')) throw new Error(t('DuckStation is already open; select its window again to attach it.'))
  const attached = await attachOpenWindow('duckstation')
  if (attached) return attached
  let executable
  try { executable = execFileSync('which', ['duckstation'], { encoding: 'utf8' }).trim() }
  catch { throw new Error(t('DuckStation was not found in the PATH.')) }
  const args = []
  if (discPath) {
    const stat = await fs.stat(discPath)
    if (!stat.isFile()) throw new Error(t('The selected image is not a file.'))
    args.push(discPath)
  }
  return startProcess('duckstation', executable, args, { cwd: path.dirname(discPath || executable) })
}

/** A line for the console's bash session, started on the first one. */
export function runTerminalCommand(command) {
  if (typeof command !== 'string' || !command.trim()) throw new Error(t('Type a command.'))
  if (command.length > 16_000) throw new Error(t('The command exceeds the 16 KB limit.'))
  let child = studio.processes.get('terminal')
  if (!child) {
    startProcess('terminal', 'bash', ['--noprofile', '--norc'], { stdin: true })
    child = studio.processes.get('terminal')
  }
  child.stdin.write(`${command}\n`)
  return { kind: 'terminal', pid: child.pid }
}
