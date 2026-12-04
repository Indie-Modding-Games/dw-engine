import { promises as fs } from 'node:fs'
import path from 'node:path'
import { writeControlResult } from './control.js'
import { emit, observerFolder, readJson, studio, t, writeJson } from './state.js'
import { retireOldSamples } from './samples.js'

// The observer loop's samples in `.dwe-studio/observer/`: the frames of both windows, the joint
// comparison, the motion sheets and the logs, with a manifest of the last 30 and `runtime.json`.
const games = ['duckstation', 'engine']
const jpeg = /^data:image\/jpeg;base64,[A-Za-z0-9+/]+=*$/

/** The bytes of a JPEG data URL of at most `maxLength` characters, or null. */
function jpegBytes(value, maxLength) {
  if (typeof value !== 'string' || value.length > maxLength || !jpeg.test(value)) return null
  return Buffer.from(value.slice(value.indexOf(',') + 1), 'base64')
}

const clip = (value, length) => typeof value === 'string' ? value.slice(0, length) : null

/** What the sample is: an observation, the motion capture, or the capture after a control. */
function sampleKind(payload) {
  const action = payload.actionId == null ? null : studio.pendingActionObservation
  if (payload.actionId != null && (!action || payload.actionId !== action.id)) throw new Error(t('The capture does not match the pending control.'))
  const motion = payload.motion === true
  if (action && motion) throw new Error(t('The capture after a control and the motion capture are separate samples.'))
  return { action, motion, frameLimit: motion ? 40 : 3, byteLimit: motion ? 16_000_000 : 8_000_000 }
}

function readFrames(payload, kind, total) {
  const value = payload[kind.game]
  const frames = Array.isArray(value) ? value : value ? [value] : []
  if (frames.length > kind.frameLimit) throw new Error(t('The {kind} sample exceeds the {limit} allowed frames.', { kind: kind.game, limit: kind.frameLimit }))
  return frames.map((dataUrl) => {
    const image = jpegBytes(dataUrl, 1_500_000)
    if (!image) throw new Error(t('The {kind} capture is not a valid JPEG or exceeds the limit.', { kind: kind.game }))
    total.bytes += image.length
    if (total.bytes > kind.byteLimit) throw new Error(t('The capture sample exceeds the total size limit.'))
    return image
  })
}

function checkFrameCounts(images, kind) {
  if (kind.motion && (images.duckstation.length !== kind.frameLimit || images.engine.length !== kind.frameLimit)) throw new Error(t('The motion capture needs 40 frames from both games.'))
  if (kind.action && (images.duckstation.length !== 3 || images.engine.length !== 3)) throw new Error(t('The control needs three new frames from both games before continuing.'))
  if (!images.duckstation.length && !images.engine.length) throw new Error(t('Capture at least one of the two windows before observing.'))
}

/** The sample's images, checked: frames, the joint comparison and the motion sheets. */
function readImages(payload, kind) {
  const total = { bytes: 0 }
  const images = {}
  for (const game of games) images[game] = readFrames(payload, { ...kind, game }, total)
  checkFrameCounts(images, kind)
  let comparison = null
  if (payload.comparison != null) {
    comparison = jpegBytes(payload.comparison, 3_000_000)
    if (!comparison) throw new Error(t('The comparison is not a valid JPEG or exceeds the limit.'))
    total.bytes += comparison.length
  }
  const motionSheets = {}
  for (const game of kind.motion ? games : []) {
    motionSheets[game] = jpegBytes(payload.motionSheets?.[game], 3_000_000)
    if (!motionSheets[game]) throw new Error(t('The {kind} visual sequence is not a valid JPEG or exceeds the limit.', { kind: game }))
    total.bytes += motionSheets[game].length
  }
  if (total.bytes > kind.byteLimit) throw new Error(t('The capture sample exceeds the total size limit.'))
  return { images, comparison, motionSheets }
}

async function writeSampleFiles(samplePath, { images, comparison, motionSheets }, motion) {
  const write = (filename, image) => fs.writeFile(path.join(samplePath, filename), image, { mode: 0o600 })
  const files = {}
  for (const game of games) {
    files[game] = []
    for (const [index, image] of images[game].entries()) {
      files[game].push(`${game}-${index + 1}.jpg`)
      await write(files[game].at(-1), image)
    }
  }
  if (comparison) {
    files.comparison = 'comparison.jpg'
    await write(files.comparison, comparison)
  }
  if (motion) {
    files.motion = {}
    for (const game of games) {
      files.motion[game] = `motion-${game}.jpg`
      await write(files.motion[game], motionSheets[game])
    }
  }
  return files
}

const frameTimesOf = (payload, frameLimit) => Object.fromEntries(games.map((game) => [game,
  Array.isArray(payload.frameTimes?.[game]) ? payload.frameTimes[game].slice(0, frameLimit).filter((time) => typeof time === 'string' && Number.isFinite(Date.parse(time))).map((time) => new Date(time).toISOString()) : []
]))

const isRunning = (kind, game) => studio.processes.has(kind) || studio.managedSessions.has(kind) || studio.captureSources.has(game)

function sampleRecord(id, payload, kind, files) {
  const { action, motion } = kind
  return {
    id,
    createdAt: new Date().toISOString(),
    projectRoot: studio.projectRoot,
    sourceNames: payload.sourceNames || {},
    comparison: { reference: 'duckstation', remake: 'engine' },
    mode: action ? 'after-action' : motion ? 'motion' : 'observation',
    ...(action ? { action: { id: action.id, executedAt: action.executedAt, actions: action.actions } } : {}),
    frameTimes: frameTimesOf(payload, kind.frameLimit),
    running: { engine: isRunning('game', 'engine'), duckstation: isRunning('duckstation', 'duckstation') },
    files,
    logs: typeof payload.logs === 'string' ? payload.logs.slice(-20_000) : ''
  }
}

/** Adds the sample to the manifest (the last 30 kept); gives the samples there before and kept. */
async function updateManifest(mailbox, sample, action) {
  const manifestPath = path.join(mailbox, 'manifest.json')
  const manifest = await readJson(manifestPath, { samples: [] })
  const previous = Array.isArray(manifest.samples)
    ? manifest.samples.filter((entry) => typeof entry?.id === 'string' && /^\d{13}-[a-f0-9]{6}$/.test(entry.id))
    : []
  const entry = { id: sample.id, createdAt: sample.createdAt, ...(action ? { actionId: action.id } : {}) }
  const retained = [...previous.filter((old) => old.id !== sample.id), entry].slice(-30)
  await writeJson(manifestPath, { samples: retained })
  return { previous, retained }
}

async function markCaptured(mailbox, sample) {
  const runtimePath = path.join(mailbox, 'runtime.json')
  const runtime = await readJson(runtimePath, {})
  await writeJson(runtimePath, { ...runtime, updatedAt: sample.createdAt, status: 'captured', error: null, lastSampleId: sample.id })
}

/** Saves a sample of both windows for the agent reviewing the loop. */
export async function saveSample(payload) {
  if (!payload || typeof payload !== 'object') throw new Error(t('There are no captures to analyze.'))
  const kind = sampleKind(payload)
  const images = readImages(payload, kind)
  const mailbox = observerFolder()
  const samplesPath = path.join(mailbox, 'samples')
  await fs.mkdir(samplesPath, { recursive: true })
  const id = `${Date.now()}-${Math.random().toString(16).slice(2, 8)}`
  const samplePath = path.join(samplesPath, id)
  await fs.mkdir(samplePath, { mode: 0o700 })
  const files = await writeSampleFiles(samplePath, images, kind.motion)
  const sample = sampleRecord(id, payload, kind, files)
  await fs.writeFile(path.join(samplePath, 'sample.json'), JSON.stringify(sample, null, 2), { mode: 0o600 })
  const { previous, retained } = await updateManifest(mailbox, sample, kind.action)
  await markCaptured(mailbox, sample)
  const { action } = kind
  if (action && studio.pendingActionObservation?.id === action.id) {
    await writeControlResult({ ...action, observation: { status: 'captured', sampleId: id, createdAt: sample.createdAt } })
    studio.pendingActionObservation = null
  }
  await retireOldSamples(mailbox, previous, retained)
  emit('observer:sample', { id, createdAt: sample.createdAt })
  return { id, createdAt: sample.createdAt }
}

/** The page's loop state, for an agent that finds no samples yet. */
export async function writeRuntime(state) {
  if (!state || typeof state !== 'object') throw new Error(t('The observer state is not valid.'))
  const mailbox = observerFolder()
  await fs.mkdir(mailbox, { recursive: true })
  const runtimePath = path.join(mailbox, 'runtime.json')
  const previousRuntime = await readJson(runtimePath, {})
  const selected = state.selectedSources && typeof state.selectedSources === 'object' ? state.selectedSources : null
  const captures = state.captures && typeof state.captures === 'object' ? state.captures : null
  const runtime = {
    updatedAt: new Date().toISOString(),
    status: clip(state.status, 80) ?? 'unknown',
    error: clip(state.error, 1000),
    availableSources: Array.isArray(state.availableSources) ? state.availableSources.filter((name) => typeof name === 'string').slice(0, 20).map((name) => name.slice(0, 200)) : [],
    selectedSources: selected ? { duckstation: clip(selected.duckstation, 200) ?? '', engine: clip(selected.engine, 200) ?? '' } : {},
    captures: captures ? { duckstation: captures.duckstation === true, engine: captures.engine === true } : {},
    observing: state.observing === true,
    lastSampleId: clip(state.lastSampleId, 100) ?? (previousRuntime.lastSampleId || null)
  }
  await writeJson(runtimePath, runtime)
  return runtime
}
