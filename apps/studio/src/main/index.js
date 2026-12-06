import { app, BrowserWindow, desktopCapturer, session } from 'electron'
import { promises as fs } from 'node:fs'
import path from 'node:path'
import chokidar from 'chokidar'
import { pollAIInputQueue } from './control.js'
import { registerIpc } from './ipc.js'
import { pollManagedLogs, restoreManagedSessions } from './managed.js'
import { stopUnmanagedProcesses } from './processes.js'
import { isIgnored } from './project.js'
import { emit, here, pendingControlPath, studio } from './state.js'

// The Electron main process: the window, the file watcher, the polls of the games' logs and of the
// control mailbox, and the calls the page makes (ipc.js).
const hasSingleInstanceLock = app.requestSingleInstanceLock()
const timers = []
if (!hasSingleInstanceLock) app.quit()

function createWindow() {
  studio.window = new BrowserWindow({
    width: 1500,
    height: 960,
    minWidth: 980,
    minHeight: 640,
    title: 'DWE Studio',
    backgroundColor: '#111318',
    titleBarStyle: 'hidden',
    trafficLightPosition: { x: 14, y: 14 },
    webPreferences: {
      preload: path.join(here, '../preload/index.js'),
      contextIsolation: true,
      nodeIntegration: false,
      sandbox: true
    }
  })
  studio.window.webContents.setWindowOpenHandler(() => ({ action: 'deny' }))
  if (process.env.ELECTRON_RENDERER_URL) studio.window.loadURL(process.env.ELECTRON_RENDERER_URL)
  else studio.window.loadFile(path.join(here, '../renderer/index.html'))
}

function startWatcher() {
  const root = studio.projectRoot
  studio.watcher = chokidar.watch(root, {
    ignored: (target) => {
      const relative = path.relative(root, target)
      return relative ? isIgnored(relative) : false
    },
    ignoreInitial: true,
    ignorePermissionErrors: true,
    awaitWriteFinish: { stabilityThreshold: 180, pollInterval: 60 },
    followSymlinks: false
  })
  for (const event of ['add', 'change', 'unlink']) studio.watcher.on(event, (target) => {
    const relative = path.relative(root, target).split(path.sep).join('/')
    emit('project:changed', { event, path: relative, time: Date.now() })
  })
}

async function restartWatcher() {
  await studio.watcher?.close()
  startWatcher()
}

function allowDisplayCapture() {
  session.defaultSession.setPermissionRequestHandler((webContents, permission, callback) => {
    const trustedWindow = studio.window && webContents === studio.window.webContents
    callback(trustedWindow && permission === 'display-capture')
  })
  session.defaultSession.setDisplayMediaRequestHandler(async (_request, callback) => {
    try {
      const sources = await desktopCapturer.getSources({ types: ['window', 'screen'], thumbnailSize: { width: 240, height: 135 } })
      callback({ video: sources[0] || null })
    } catch {
      callback(null)
    }
  }, { useSystemPicker: true })
}

if (hasSingleInstanceLock) {
  app.on('second-instance', () => {
    const window = studio.window
    if (!window || window.isDestroyed()) return
    if (window.isMinimized()) window.restore()
    window.show()
    window.focus()
  })
  app.whenReady().then(async () => {
    await fs.unlink(pendingControlPath()).catch(() => {})
    await restoreManagedSessions()
    registerIpc({ restartWatcher })
    allowDisplayCapture()
    startWatcher()
    timers.push(setInterval(() => void pollAIInputQueue(), 350), setInterval(() => void pollManagedLogs(), 250))
    createWindow()
  })
}

app.on('window-all-closed', () => {
  for (const timer of timers) clearInterval(timer)
  studio.watcher?.close()
  stopUnmanagedProcesses()
  if (process.platform !== 'darwin') app.quit()
})

app.on('activate', () => { if (BrowserWindow.getAllWindows().length === 0) createWindow() })
