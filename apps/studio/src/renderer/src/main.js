import editorWorker from '../../../node_modules/monaco-editor/esm/vs/editor/editor.worker.js?worker'
import jsonWorker from '../../../node_modules/monaco-editor/esm/vs/language/json/json.worker.js?worker'
import cssWorker from '../../../node_modules/monaco-editor/esm/vs/language/css/css.worker.js?worker'
import htmlWorker from '../../../node_modules/monaco-editor/esm/vs/language/html/html.worker.js?worker'
import tsWorker from '../../../node_modules/monaco-editor/esm/vs/language/typescript/ts.worker.js?worker'
import './style.css'
import { bindControls } from './bindings.js'
import { waitForCaptureSource } from './capture.js'
import { changedFile, createEditor } from './editor.js'
import { renderLayout } from './layout.js'
import { initializeGameObservation, observeGames, observerStatus, reportObserverRuntime, stopGameObservation } from './observer.js'
import { appendOutput, setRunning } from './runs.js'
import { api, pathName, state, t } from './studio.js'
import { refreshDecompTree, refreshTree } from './tree.js'

self.MonacoEnvironment = {
  getWorker(_workerId, label) {
    if (label === 'json') return new jsonWorker()
    if (label === 'css' || label === 'scss' || label === 'less') return new cssWorker()
    if (label === 'html' || label === 'handlebars' || label === 'razor') return new htmlWorker()
    if (label === 'typescript' || label === 'javascript') return new tsWorker()
    return new editorWorker()
  }
}

function listen() {
  api.onOutput(({ kind, text, stream }) => appendOutput(kind.replace('terminal-', 'terminal'), text, stream))
  api.onObserverStatus(({ status, message }) => {
    if (status === 'action-capture-error') {
      stopGameObservation()
      reportObserverRuntime('capture-error', message)
      observerStatus('error', message)
    } else observerStatus(status, message)
  })
  api.onObserverSample(({ id }) => {
    document.querySelector('#observer-state').textContent = t('Sample {id} sent to the queue', { id })
  })
  api.onObserverAction(({ id, actions }) => {
    const label = actions.map((action) => `${action.game}: ${action.type === 'text' ? t('text “{text}”', { text: action.text }) : action.button}`).join(' · ')
    const response = document.querySelector('#observer-response')
    response.textContent = `${response.textContent}\n${t('Controls sent by Codex: {label}', { label })}\n`.slice(-4000)
    response.scrollTop = response.scrollHeight
    if (state.observing) void observeGames({ actionId: id })
  })
  api.onProcessState(({ kind, running, managed, code }) => {
    if (kind !== 'terminal') setRunning(kind, running, managed ?? running)
    if (running && (kind === 'game' || kind === 'duckstation')) void waitForCaptureSource(kind === 'game' ? 'engine' : 'duckstation')
    if (!running) {
      if (kind === 'build') appendOutput('build', `\n${t('Build finished with code {code}.', { code: code ?? t('unknown') })}\n`, code === 0 ? 'stdout' : 'stderr')
      if (kind === 'game') appendOutput('game', `\n${t('DWE Engine closed (code {code}).', { code: code ?? t('unknown') })}\n`)
      if (kind === 'duckstation') appendOutput('duckstation', `\n${t('DuckStation closed (code {code}).', { code: code ?? t('unknown') })}\n`)
    }
  })
  api.onFileChange(changedFile)
}

async function showProject() {
  const info = await api.info()
  api.processStates().then((states) => {
    for (const [kind, status] of Object.entries(states)) setRunning(kind, status.running, status.managed)
  }).catch(() => {})
  document.querySelector('#project-name').textContent = info.name
  document.querySelector('#tree-root').textContent = info.name.toUpperCase()
  if (info.discPath) {
    state.discPath = info.discPath
    document.querySelector('#disc-label').textContent = pathName(info.discPath)
  }
  refreshTree()
  void initializeGameObservation()
  if (info.decompAvailable) refreshDecompTree()
  else {
    document.querySelector('#decomp-heading small').textContent = t('NOT FOUND')
    document.querySelector('#decomp-heading').title = t('Set DWE_DECOMP to point to the local decomp.')
  }
  return info
}

function showAgents(platform) {
  if (platform === 'darwin') document.querySelector('#window-controls').hidden = true
  api.agents().then(({ codexCli, claudeCode }) => {
    if (!codexCli) document.querySelector('.agent-row .codex-orb').closest('.agent-row').querySelector('.connection-dot').classList.remove('on')
    document.querySelector('#claude-status').textContent = claudeCode ? t('CLI detected') : t('CLI not installed')
    document.querySelector('#claude-panel').textContent = claudeCode ? t('Available in a terminal') : t('CLI not detected')
    document.querySelector('#claude-dot').classList.toggle('on', claudeCode)
  })
}

document.documentElement.lang = api.language
renderLayout()
createEditor()
bindControls()
listen()
showAgents((await showProject()).platform)
