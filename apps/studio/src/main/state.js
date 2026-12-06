import { app } from 'electron'
import { promises as fs } from 'node:fs'
import os from 'node:os'
import path from 'node:path'
import { fileURLToPath } from 'node:url'
import { pickLanguage, translate } from '../shared/i18n.js'

export const here = path.dirname(fileURLToPath(import.meta.url))

/** What the main process shares: the project, the window, the processes and the observer's loop. */
export const studio = {
  projectRoot: path.resolve(process.env.DWE_STUDIO_ROOT || path.join(here, '../../../../')),
  decompRoot: path.resolve(process.env.DWE_DECOMP || path.join(os.homedir(), 'code/dw_decomp')),
  window: null,
  watcher: null,
  processes: new Map(),
  managedSessions: new Map(),
  captureSources: new Map(),
  observerActive: false,
  pendingActionObservation: null
}

// The language of the messages and dialogs: DWE_STUDIO_LANG (es or en), else the system's (English by default).
export const language = () => pickLanguage(process.env.DWE_STUDIO_LANG, app.getLocale())
export const t = (text, values) => translate(language(), text, values)

export function emit(channel, payload) {
  if (studio.window && !studio.window.isDestroyed()) studio.window.webContents.send(channel, payload)
}

export const observerFolder = () => path.join(studio.projectRoot, '.dwe-studio', 'observer')
export const pendingControlPath = () => path.join(observerFolder(), 'control', 'pending.json')

export const uniqueTemporaryPath = (filePath) => `${filePath}.${process.pid}.${Date.now()}.${Math.random().toString(16).slice(2, 8)}.tmp`

/** Writes a file whole or not at all: a temporary file renamed over it. */
export async function writeAtomically(filePath, contents) {
  const temporaryPath = uniqueTemporaryPath(filePath)
  await fs.writeFile(temporaryPath, contents, { mode: 0o600 })
  await fs.rename(temporaryPath, filePath)
}

export const writeJson = (filePath, value) => writeAtomically(filePath, JSON.stringify(value, null, 2))

/** A JSON file, or `fallback` when it is missing or unreadable. */
export async function readJson(filePath, fallback) {
  try { return JSON.parse(await fs.readFile(filePath, 'utf8')) } catch { return fallback }
}

/** The X11 window id of a capture source (`window:<id>:<n>`), or undefined. */
export const x11WindowId = (sourceId) => /^window:((?:0x)?[0-9a-f]+):\d+$/i.exec(sourceId)?.[1]
