import { observeGames } from './observer.js'
import { escapeHtml, state, t } from './studio.js'


export function appendOutput(kind, text, stream = 'stdout') {
  const output = document.querySelector('#terminal-output')
  const line = document.createElement('div')
  line.className = `output-line ${stream === 'stderr' ? 'stderr' : ''}`
  line.innerHTML = `<span class="output-source">${escapeHtml(kind)}</span><pre>${escapeHtml(text)}</pre>`
  output.append(line); output.scrollTop = output.scrollHeight
  state.output.push({ kind, text, stream, time: Date.now() })
  if (state.output.length > 1000) state.output.splice(0, state.output.length - 1000)
  if (state.observing && ['game', 'duckstation'].includes(kind) && /\b(error|fatal|assert|exception|segmentation fault|segfault|crash)\b/i.test(text)) {
    clearTimeout(state.observerErrorTimer)
    state.observerErrorTimer = setTimeout(() => void observeGames(), 900)
  }
}

export function setRunning(kind, running, managed = running) {
  if (running) state.running.add(kind); else state.running.delete(kind)
  if (running && managed) state.managedRunning.add(kind); else state.managedRunning.delete(kind)
  if (kind === 'game') {
    document.querySelector('#game-state').textContent = running ? t('Running · native window') : t('Ready to run')
    document.querySelector('#game-dot').classList.toggle('on', running)
    document.querySelector('#run-game').disabled = running
    document.querySelector('#stop-game').disabled = !running || !state.managedRunning.has(kind)
    document.querySelector('#launch-engine').disabled = running
    document.querySelector('#stop-engine').disabled = !running || !state.managedRunning.has(kind)
    document.querySelector('#engine-indicator').classList.toggle('on', running)
  }
  if (kind === 'duckstation') {
    document.querySelector('#launch-duckstation').disabled = running
    document.querySelector('#stop-duckstation').disabled = !running || !state.managedRunning.has(kind)
    document.querySelector('#duckstation-indicator').classList.toggle('on', running)
  }
  if (kind === 'build') {
    document.querySelector('#build-project').disabled = running
    document.querySelector('#stop-build').disabled = !running
    if (running) appendOutput('build', `${t('Building with packages/tooling/dev.sh build…')}\n`, 'stdout')
  }
}
