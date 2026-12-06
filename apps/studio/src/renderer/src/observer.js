import { captureBurst, refreshCaptureSources, startWindowCapture } from './capture.js'
import { svg } from './icons.js'
import { comparisonImage, motionSheet } from './images.js'
import { api, state, t, toast } from './studio.js'


export function observerStatus(status, message = '') {
  const label = document.querySelector('#observer-state')
  const panel = document.querySelector('#observer-panel')
  const live = state.observing && status !== 'error'
  label.textContent = message || ({ connecting: t('Capturing…'), capturing: t('Saving sample for Codex…'), ready: live ? t('Loop active · waiting for Codex review') : t('Ready'), analyzing: t('Codex is reviewing…'), stopped: t('Loop stopped'), error: t('Capture error') }[status] || status)
  panel.classList.toggle('observer-active', live)
  panel.classList.toggle('observer-error', status === 'error')
}

export function reportObserverRuntime(status, error = null) {
  const labelFor = (kind) => document.querySelector(`#${kind}-source`).selectedOptions[0]?.textContent || ''
  const gameSources = state.captureSources
    .filter((source) => /duckstation|psx|playstation|\b(dwe(?:-game)?|dw1|digimon world)\b/i.test(source.name))
    .map((source) => source.name)
  void api.reportObserverRuntime({
    status,
    error,
    availableSources: gameSources,
    selectedSources: { duckstation: labelFor('duckstation'), engine: labelFor('engine') },
    captures: { duckstation: state.captureStreams.has('duckstation'), engine: state.captureStreams.has('engine') },
    observing: state.observing
  }).catch(() => {})
}

let observationTask = null
export function observeGames(options = {}) {
  if (observationTask) {
    return options.actionId || options.motion
      ? observationTask.then(() => state.observing ? observeGames(options) : null)
      : observationTask
  }
  observationTask = collectObservation(options).finally(() => { observationTask = null })
  return observationTask
}

async function collectObservation({ actionId = null, motion = false } = {}) {
  state.observingBusy = true
  document.querySelector('#observe-motion').disabled = true
  const response = document.querySelector('#observer-response')
  try {
    const frames = await captureBurst({ motion })
    if (!frames.duckstation.length && !frames.engine.length) throw new Error(t('The selected windows deliver no video frames.'))
    if ((actionId || motion) && (!frames.duckstation.length || !frames.engine.length)) throw new Error(t('Frames are missing from one of the two games.'))
    response.textContent = `${response.textContent}\n\n── ${t('Sample')} ${new Date().toLocaleTimeString()} ──\n`.slice(-4000)
    response.scrollTop = response.scrollHeight
    observerStatus('capturing')
    const recent = state.output.slice(Math.max(0, state.observerLogCursor), state.output.length)
    const initial = state.observerLogCursor === 0 ? state.output.slice(-80) : recent
    const logs = initial
      .filter((item) => ['game', 'duckstation', 'build'].includes(item.kind))
      .map((item) => `[${new Date(item.time).toLocaleTimeString()}] ${item.kind}${item.stream === 'stderr' ? ' stderr' : ''}: ${item.text}`)
      .join('')
      .slice(-20_000)
    state.observerLogCursor = state.output.length
    const comparison = await comparisonImage(frames)
    const motionSheets = motion ? Object.fromEntries(await Promise.all(['duckstation', 'engine'].map(async (kind) => [kind, await motionSheet(frames, kind)]))) : null
    return await api.observeGames({
      ...frames, logs, actionId, motion, comparison, motionSheets,
      sourceNames: {
        duckstation: document.querySelector('#duckstation-source').selectedOptions[0]?.textContent,
        engine: document.querySelector('#engine-source').selectedOptions[0]?.textContent
      }
    })
  } catch (error) {
    if (actionId) {
      await api.failActionObservation(actionId, error.message).catch(() => {})
      stopGameObservation()
    }
    reportObserverRuntime('capture-error', error.message)
    if (state.observing) {
      response.append(document.createTextNode(`\nError: ${error.message}`))
      observerStatus('error', error.message)
    }
    if (actionId) observerStatus('error', error.message)
  } finally {
    state.observingBusy = false
    document.querySelector('#observe-motion').disabled = !state.observing
    response.scrollTop = response.scrollHeight
    if (state.observing && !document.querySelector('#observer-panel').classList.contains('observer-error')) observerStatus('ready')
  }
}

function beginGameObservation({ automatic = false } = {}) {
  if (!state.captureStreams.has('duckstation') || !state.captureStreams.has('engine')) {
    toast(t('Capture DuckStation and DWE Engine before starting the comparison loop.'), 'info')
    return
  }
  state.observing = true
  localStorage.setItem('dwe-studio-loop', 'on')
  const button = document.querySelector('#observe-games')
  const nowButton = document.querySelector('#observe-now')
  state.observerLogCursor = 0
  clearInterval(state.observerAutoTimer)
  state.observerAutoTimer = null
  button.innerHTML = `${svg('stop')} ${t('Stop loop')}`
  button.classList.add('active')
  nowButton.disabled = false
  document.querySelector('#observe-motion').disabled = false
  void api.setObserverActive(true)
  reportObserverRuntime('observing')
  observerStatus('connecting', automatic ? t('Auto loop started · capturing both games') : '')
  void observeGames()
  clearInterval(state.observerTimer)
  state.observerTimer = setInterval(() => void observeGames(), 20_000)
}

export function stopGameObservation() {
  state.observing = false
  localStorage.setItem('dwe-studio-loop', 'off')
  clearInterval(state.observerTimer)
  state.observerTimer = null
  clearInterval(state.observerAutoTimer)
  state.observerAutoTimer = null
  document.querySelector('#observe-games').innerHTML = `${svg('bug')} ${t('Start AI loop')}`
  document.querySelector('#observe-games').classList.remove('active')
  document.querySelector('#observe-now').disabled = true
  document.querySelector('#observe-motion').disabled = true
  void api.setObserverActive(false)
  reportObserverRuntime('stopped')
  observerStatus('stopped')
}

export function toggleGameObservation() {
  if (state.observing) stopGameObservation()
  else beginGameObservation()
}

/** Starts both captures and the loop when both windows are picked; true once the loop runs. */
async function startLoopWhenReady() {
  await refreshCaptureSources()
  if (!document.querySelector('#duckstation-source').value || !document.querySelector('#engine-source').value) return false
  for (const kind of ['duckstation', 'engine']) {
    if (!state.captureStreams.has(kind)) await startWindowCapture(kind, { automatic: true })
  }
  if (!state.captureStreams.has('duckstation') || !state.captureStreams.has('engine')) return false
  beginGameObservation({ automatic: true })
  return true
}

export async function initializeGameObservation() {
  if (localStorage.getItem('dwe-studio-loop') === 'off') return
  let attemptBusy = false
  const attempt = async () => {
    if (state.observing || localStorage.getItem('dwe-studio-loop') === 'off') return true
    if (attemptBusy) return false
    attemptBusy = true
    try {
      return await startLoopWhenReady()
    } finally {
      attemptBusy = false
    }
  }
  if (await attempt()) return
  state.observerAutoTimer = setInterval(() => { void attempt() }, 15_000)
}
