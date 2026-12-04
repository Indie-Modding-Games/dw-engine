import { app, desktopCapturer, dialog, ipcMain } from 'electron'
import { execFileSync } from 'node:child_process'
import { promises as fs } from 'node:fs'
import path from 'node:path'
import { failActionObservation, setObserverActive } from './control.js'
import { saveSample, writeRuntime } from './observer.js'
import { launchDuckstation, processStates, runGame, runTerminalCommand, startProcess, stopProcess } from './processes.js'
import { ignoredDecompNames, listTreeAt, readTextFile, resolveProjectFile, resolveReadOnlyReference, writeProjectFile } from './project.js'
import { language, studio, t, x11WindowId } from './state.js'

// What the page may call (preload/index.js), by area. The capture and observer calls answer only
// the Studio window.
function fromStudio(event, message) {
  if (event.sender !== studio.window.webContents) throw new Error(message)
}

async function chooseRoot(restartWatcher) {
  const result = await dialog.showOpenDialog(studio.window, { properties: ['openDirectory'] })
  if (result.canceled) return null
  const chosenRoot = result.filePaths[0]
  try { await fs.access(path.join(chosenRoot, 'packages/tooling/dev.sh')) }
  catch { throw new Error(t('Select the root of a DWE project with packages/tooling/dev.sh.')) }
  studio.projectRoot = chosenRoot
  await restartWatcher()
  return { root: studio.projectRoot, name: path.basename(studio.projectRoot) }
}

async function projectInfo() {
  return {
    root: studio.projectRoot,
    name: path.basename(studio.projectRoot),
    platform: process.platform,
    discPath: process.env.DWE_DISC || studio.managedSessions.get('duckstation')?.args?.[0] || null,
    decompAvailable: await fs.access(studio.decompRoot).then(() => true, () => false),
    decompRoot: studio.decompRoot
  }
}

function registerProjectIpc(restartWatcher) {
  ipcMain.on('app:language', (event) => { event.returnValue = language() })
  ipcMain.handle('project:info', projectInfo)
  ipcMain.handle('project:tree', () => listTreeAt(studio.projectRoot))
  ipcMain.handle('reference:tree', () => listTreeAt(studio.decompRoot, '', 0, ignoredDecompNames))
  ipcMain.handle('project:read', async (_event, relativePath) =>
    readTextFile(await resolveProjectFile(relativePath), relativePath, t('The file does not exist or exceeds the 2 MB limit.')))
  ipcMain.handle('reference:read', async (_event, relativePath) =>
    readTextFile(await resolveReadOnlyReference(relativePath), relativePath, t('The reference file does not exist or exceeds the 2 MB limit.')))
  ipcMain.handle('project:write', (_event, relativePath, content) => writeProjectFile(relativePath, content))
  ipcMain.handle('project:choose-root', () => chooseRoot(restartWatcher))
}

async function chooseDuckstationDisc() {
  const result = await dialog.showOpenDialog(studio.window, {
    title: t('Select a disc image for DuckStation'),
    properties: ['openFile'],
    filters: [{ name: t('PlayStation images'), extensions: ['cue', 'bin', 'chd', 'iso', 'img', 'pbp', 'm3u'] }, { name: t('All files'), extensions: ['*'] }]
  })
  return result.canceled ? null : result.filePaths[0]
}

function registerProcessIpc() {
  ipcMain.handle('process:states', processStates)
  ipcMain.handle('process:build', () => startProcess('build', 'bash', ['packages/tooling/dev.sh', 'build']))
  ipcMain.handle('process:game', runGame)
  ipcMain.handle('process:terminal', (_event, command) => runTerminalCommand(command))
  ipcMain.handle('process:stop', (_event, kind) => stopProcess(kind))
  ipcMain.handle('duckstation:choose-disc', chooseDuckstationDisc)
  ipcMain.handle('duckstation:launch', (_event, discPath) => launchDuckstation(discPath))
}

async function captureSources(event) {
  fromStudio(event, t('Capture requested from an unauthorized window.'))
  const sources = await desktopCapturer.getSources({
    types: ['window'],
    thumbnailSize: { width: 240, height: 135 },
    fetchWindowIcons: false
  })
  return sources
    .filter((source) => !source.name.toLowerCase().includes('dwe studio'))
    .map((source) => ({ id: source.id, name: source.name, thumbnail: source.thumbnail.toDataURL() }))
}

function focusGameWindow(sourceId) {
  if (process.platform !== 'linux') throw new Error(t('Interactive focus still requires X11 on Linux.'))
  if (typeof sourceId !== 'string') throw new Error(t('Select a game window.'))
  const windowId = x11WindowId(sourceId)
  if (!windowId) throw new Error(t('This source does not expose an X11 window identifier.'))
  const helper = path.join(app.getAppPath(), 'out', 'native', 'x11-focus')
  try {
    execFileSync(helper, [windowId], { timeout: 1000, stdio: 'pipe' })
    return true
  } catch (error) {
    throw new Error(error.stderr?.toString().trim() || error.message)
  }
}

function selectCaptureSource(event, kind, sourceId) {
  fromStudio(event, t('Capture selection requested from an unauthorized window.'))
  if (!['duckstation', 'engine'].includes(kind)) throw new Error(t('Invalid window type.'))
  if (typeof sourceId !== 'string' || !sourceId) { studio.captureSources.delete(kind); return true }
  if (!x11WindowId(sourceId)) throw new Error(t('The selected window does not have a valid X11 ID.'))
  studio.captureSources.set(kind, sourceId)
  return true
}

function registerCaptureIpc() {
  ipcMain.handle('capture:sources', captureSources)
  ipcMain.handle('capture:select', selectCaptureSource)
  ipcMain.handle('window:focus-game', (_event, sourceId) => focusGameWindow(sourceId))
}

function registerObserverIpc() {
  ipcMain.handle('observer:active', (event, active) => {
    fromStudio(event, t('Loop control requested from an unauthorized window.'))
    return setObserverActive(active)
  })
  ipcMain.handle('observer:action-capture-failed', async (event, id, message) => {
    fromStudio(event, t('Capture error requested from an unauthorized window.'))
    await failActionObservation(id, typeof message === 'string' ? message.slice(0, 1000) : t('The capture after the control failed.'))
  })
  ipcMain.handle('observer:runtime', (event, state) => {
    fromStudio(event, t('Observer state requested from an unauthorized window.'))
    return writeRuntime(state)
  })
  ipcMain.handle('observer:observe', (event, payload) => {
    fromStudio(event, t('Observation requested from an unauthorized window.'))
    return saveSample(payload)
  })
}

function windowControl(action) {
  const window = studio.window
  if (action === 'minimize') window.minimize()
  else if (action === 'toggle-maximize') window.isMaximized() ? window.unmaximize() : window.maximize()
  else if (action === 'close') window.close()
  return true
}

function agentAvailability() {
  const available = (command) => {
    try {
      execFileSync('which', [command], { stdio: 'ignore' })
      return true
    } catch { return false }
  }
  return { codexCli: available('codex'), claudeCode: available('claude') }
}

export function registerIpc({ restartWatcher }) {
  registerProjectIpc(restartWatcher)
  registerProcessIpc()
  registerCaptureIpc()
  registerObserverIpc()
  ipcMain.handle('window:control', (_event, action) => windowControl(action))
  ipcMain.handle('agent:availability', agentAvailability)
}
