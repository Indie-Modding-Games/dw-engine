import { reportObserverRuntime } from './observer.js'
import { setRunning } from './runs.js'
import { api, escapeHtml, state, t, toast } from './studio.js'


function captureFrame(kind, { width = 800, quality = 0.7 } = {}) {
  const video = document.querySelector(`#${kind}-video`)
  if (!state.captureStreams.has(kind) || video.readyState < HTMLMediaElement.HAVE_CURRENT_DATA || !video.videoWidth || !video.videoHeight) return null
  const scale = Math.min(1, width / video.videoWidth)
  const canvas = document.createElement('canvas')
  canvas.width = Math.round(video.videoWidth * scale)
  canvas.height = Math.round(video.videoHeight * scale)
  const context = canvas.getContext('2d', { alpha: false })
  context.drawImage(video, 0, 0, canvas.width, canvas.height)
  return { image: canvas.toDataURL('image/jpeg', quality), capturedAt: new Date().toISOString() }
}

export async function captureBurst({ motion = false } = {}) {
  const frames = { duckstation: [], engine: [], frameTimes: { duckstation: [], engine: [] } }
  const count = motion ? 40 : 3
  const interval = motion ? 50 : 500
  const started = performance.now()
  for (let index = 0; index < count; index += 1) {
    for (const kind of ['duckstation', 'engine']) {
      const frame = captureFrame(kind, motion ? { width: 640, quality: 0.65 } : {})
      if (frame) {
        frames[kind].push(frame.image)
        frames.frameTimes[kind].push(frame.capturedAt)
      }
    }
    if (index < count - 1) await new Promise((resolve) => setTimeout(resolve, Math.max(0, started + (index + 1) * interval - performance.now())))
  }
  return frames
}

function captureSourceGroups(sources) {
  const engineWindows = sources.filter((source) => /\b(dwe(?:-game)?|dw1)\b/i.test(source.name))
  const duckstationWindows = sources.filter((source) => /duckstation|psx|playstation|\b(?:SLUS|SCUS|SLES|SCES)[-_ ]?\d{3,}/i.test(source.name))
  const worldTitleWindows = sources.filter((source) => /digimon world/i.test(source.name))
  const engineCandidates = engineWindows.length ? engineWindows : (!duckstationWindows.length ? worldTitleWindows : [])
  const duckstationCandidates = duckstationWindows.length
    ? duckstationWindows
    : engineWindows.length ? worldTitleWindows : sources.filter((source) => !engineCandidates.includes(source))
  return {
    duckstation: { candidates: duckstationCandidates, preferred: duckstationWindows[0] || (engineWindows.length ? worldTitleWindows[0] : null) },
    engine: { candidates: engineCandidates, preferred: engineWindows[0] || engineCandidates[0] }
  }
}

function renderCaptureSources() {
  const assignments = captureSourceGroups(state.captureSources)
  for (const [kind, assignment] of Object.entries(assignments)) {
    const group = { id: `${kind}-source`, ...assignment }
    const select = document.querySelector(`#${group.id}`)
    const previous = select.value
    const placeholder = group.id === 'engine-source' && !group.candidates.length
      ? t('Run DWE to detect its window…')
      : t('Pick the game window…')
    select.innerHTML = `<option value="">${placeholder}</option>` + group.candidates
      .map((source) => `<option value="${escapeHtml(source.id)}">${escapeHtml(source.name)}</option>`).join('')
    select.value = group.candidates.some((source) => source.id === previous) ? previous : group.preferred?.id || ''
    if (state.captureStreams.has(kind)) {
      if (select.value !== previous) void startWindowCapture(kind)
      else syncCaptureSelection(kind)
    }
  }
  const note = document.querySelector('#compare-note')
  const warning = document.querySelector('#capture-warning')
  note.classList.toggle('capture-limitation', state.captureSources.length < 2)
  warning.textContent = state.captureSources.length === 0
    ? t('Capture opens the system picker; Find windows fills the list when available.')
    : state.captureSources.length === 1
      ? t('Only one capture window is available; PipeWire on Linux may limit simultaneous captures.')
      : ''
}

export async function refreshCaptureSources() {
  try {
    state.captureSources = await api.captureSources()
    renderCaptureSources()
    const assignments = captureSourceGroups(state.captureSources)
    const hasDuckStation = assignments.duckstation.candidates.length > 0
    const hasEngine = assignments.engine.candidates.length > 0
    const duckstationManaged = state.managedRunning.has('duckstation')
    const engineManaged = state.managedRunning.has('game')
    setRunning('duckstation', hasDuckStation || duckstationManaged, duckstationManaged)
    setRunning('game', hasEngine || engineManaged, engineManaged)
    reportObserverRuntime(hasDuckStation && hasEngine ? 'windows-detected' : 'waiting-for-windows',
      hasDuckStation && hasEngine ? null : `Recognized windows: DuckStation=${hasDuckStation}, DWE=${hasEngine}; visible sources=${state.captureSources.length}.`)
  } catch (error) {
    document.querySelector('#compare-note').classList.add('capture-limitation')
    document.querySelector('#capture-warning').textContent = t('Could not list the windows: {message}', { message: error.message })
    reportObserverRuntime('source-enumeration-error', error.message)
  }
}

function syncCaptureSelection(kind) {
  const select = document.querySelector(`#${kind}-source`)
  api.setCaptureSource(kind, select.value).catch((error) => toast(error.message, 'error'))
}

export async function waitForCaptureSource(kind, attempts = 40) {
  const select = document.querySelector(`#${kind}-source`)
  for (let attempt = 0; attempt < attempts && !select.value; attempt += 1) {
    await new Promise((resolve) => setTimeout(resolve, 750))
    await refreshCaptureSources()
  }
}

export async function startWindowCapture(kind, { automatic = false } = {}) {
  const select = document.querySelector(`#${kind}-source`)
  const sourceId = select.value
  if (!sourceId) { toast(t('First select the window you want to show.')); return }
  try {
    stopWindowCapture(kind)
    const stream = await navigator.mediaDevices.getUserMedia({
      audio: false,
      video: { mandatory: { chromeMediaSource: 'desktop', chromeMediaSourceId: sourceId, maxWidth: 1280, maxHeight: 720, maxFrameRate: 30 } }
    })
    const video = document.querySelector(`#${kind}-video`)
    state.captureStreams.set(kind, stream)
    video.srcObject = stream
    await video.play()
    await api.setCaptureSource(kind, sourceId)
    document.querySelector(`#${kind}-placeholder`).hidden = true
    document.querySelector(`#${kind}-live-label`).textContent = sourceId && state.captureSources.length > 1
      ? select.selectedOptions[0]?.textContent || t('LIVE CAPTURE')
      : stream.getVideoTracks()[0]?.label || t('LIVE CAPTURE')
    document.querySelector(`#${kind}-live-label`).classList.add('on')
    document.querySelector(`#${kind}-stop-capture`).disabled = false
    stream.getVideoTracks()[0]?.addEventListener('ended', () => stopWindowCapture(kind), { once: true })
    reportObserverRuntime('capturing')
    return true
  } catch (error) {
    if (!automatic) toast(t('Could not capture that window: {message}', { message: error.message }), 'error')
    reportObserverRuntime('capture-error', error.message)
    return false
  }
}

export async function focusGame(kind) {
  const sourceId = document.querySelector(`#${kind}-source`).value
  if (!sourceId) {
    toast(t('First find and select the game window.'), 'info')
    return
  }
  try {
    await api.focusGameWindow(sourceId)
    state.activeGame = kind
    document.querySelector('.duck-card').classList.toggle('game-focus', kind === 'duckstation')
    document.querySelector('.engine-card').classList.toggle('game-focus', kind === 'engine')
  } catch (error) {
    toast(t('Could not focus the window: {message}', { message: error.message }), 'error')
  }
}

export function stopWindowCapture(kind) {
  const stream = state.captureStreams.get(kind)
  stream?.getTracks().forEach((track) => track.stop())
  state.captureStreams.delete(kind)
  const video = document.querySelector(`#${kind}-video`)
  if (video) video.srcObject = null
  const placeholder = document.querySelector(`#${kind}-placeholder`)
  if (placeholder) placeholder.hidden = false
  const label = document.querySelector(`#${kind}-live-label`)
  if (label) { label.textContent = t('NO CAPTURE'); label.classList.remove('on') }
  const stopButton = document.querySelector(`#${kind}-stop-capture`)
  if (stopButton) stopButton.disabled = true
  void api.setCaptureSource(kind, '')
  reportObserverRuntime('capture-stopped')
}
