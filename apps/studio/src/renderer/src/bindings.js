import { focusGame, refreshCaptureSources, startWindowCapture, stopWindowCapture, waitForCaptureSource } from './capture.js'
import { openFile, resetEditor, saveActive } from './editor.js'
import { setWorkspaceMode } from './layout.js'
import { observeGames, toggleGameObservation } from './observer.js'
import { appendOutput } from './runs.js'
import { api, pathName, state, t, toast } from './studio.js'
import { openQuickFile, refreshTree } from './tree.js'

/** The page's buttons and keys. */
function bindExplorer() {
  document.querySelector('#refresh-tree').addEventListener('click', refreshTree)
  document.querySelector('#quick-open').addEventListener('click', openQuickFile)
  document.querySelector('#decomp-heading').addEventListener('click', () => {
    const tree = document.querySelector('#decomp-tree')
    tree.hidden = !tree.hidden
    document.querySelector('#decomp-heading').classList.toggle('collapsed', tree.hidden)
  })
  document.querySelector('#open-main').addEventListener('click', () => openFile('apps/game/src/main.cpp'))
  document.querySelector('#open-script').addEventListener('click', () => openFile('apps/game/scripts/main.lua'))
  document.querySelector('#choose-root').addEventListener('click', async () => {
    let project
    try { project = await api.chooseRoot() }
    catch (error) { toast(error.message, 'error'); return }
    if (project) resetEditor(project)
  })
}

function bindWindow() {
  document.querySelector('#window-min').addEventListener('click', () => api.windowControl('minimize'))
  document.querySelector('#window-max').addEventListener('click', () => api.windowControl('toggle-maximize'))
  document.querySelector('#window-close').addEventListener('click', () => api.windowControl('close'))
  document.querySelector('#editor-mode').addEventListener('click', () => setWorkspaceMode('editor'))
  document.querySelector('#compare-mode').addEventListener('click', () => setWorkspaceMode('compare'))
  document.querySelector('#right-compare').addEventListener('click', () => setWorkspaceMode('compare'))
}

function bindCompare() {
  document.querySelector('#refresh-captures').addEventListener('click', refreshCaptureSources)
  document.querySelector('#observe-games').addEventListener('click', toggleGameObservation)
  document.querySelector('#observe-now').addEventListener('click', () => void observeGames())
  document.querySelector('#observe-motion').addEventListener('click', () => void observeGames({ motion: true }))
  document.querySelector('#choose-duck-disc').addEventListener('click', async () => {
    try {
      const selected = await api.chooseDuckstationDisc()
      if (!selected) return
      state.discPath = selected
      document.querySelector('#disc-label').textContent = pathName(selected)
    } catch (error) { toast(error.message, 'error') }
  })
  document.querySelector('#launch-duckstation').addEventListener('click', async () => {
    try {
      await api.launchDuckstation(state.discPath)
      toast(state.discPath ? t('DuckStation opened {name}.', { name: pathName(state.discPath) }) : t('DuckStation started; select a window to capture.'))
      void waitForCaptureSource('duckstation')
    } catch (error) { toast(error.message, 'error') }
  })
  document.querySelector('#stop-duckstation').addEventListener('click', () => api.stop('duckstation'))
  document.querySelector('#launch-engine').addEventListener('click', async () => {
    try { await api.runGame() }
    catch (error) { toast(error.message, 'error') }
  })
  document.querySelector('#stop-engine').addEventListener('click', () => api.stop('game'))
  document.querySelector('#duckstation-capture').addEventListener('click', () => startWindowCapture('duckstation'))
  document.querySelector('#engine-capture').addEventListener('click', () => startWindowCapture('engine'))
  document.querySelector('#duckstation-stop-capture').addEventListener('click', () => stopWindowCapture('duckstation'))
  document.querySelector('#engine-stop-capture').addEventListener('click', () => stopWindowCapture('engine'))
  document.querySelector('#duckstation-screen').addEventListener('pointerdown', () => focusGame('duckstation'))
  document.querySelector('#engine-screen').addEventListener('pointerdown', () => focusGame('engine'))
  document.querySelector('#duckstation-source').addEventListener('change', () => {
    if (state.captureStreams.has('duckstation')) void startWindowCapture('duckstation')
  })
  document.querySelector('#engine-source').addEventListener('change', () => {
    if (state.captureStreams.has('engine')) void startWindowCapture('engine')
  })
  document.querySelector('#duckstation-source').addEventListener('change', () => focusGame('duckstation'))
  document.querySelector('#engine-source').addEventListener('change', () => focusGame('engine'))
}

function bindPanel() {
  document.querySelector('#build-project').addEventListener('click', () => api.build().catch((error) => toast(error.message, 'error')))
  document.querySelector('#run-game').addEventListener('click', () => api.runGame().catch((error) => toast(error.message, 'error')))
  document.querySelector('#stop-game').addEventListener('click', () => api.stop('game'))
  document.querySelector('#stop-build').addEventListener('click', () => api.stop('build'))
  document.querySelector('#clear-output').addEventListener('click', () => { document.querySelector('#terminal-output').innerHTML = '' })
  document.querySelector('#terminal-form').addEventListener('submit', async (event) => {
    event.preventDefault(); const input = document.querySelector('#terminal-input'); const command = input.value.trim(); if (!command) return
    appendOutput('terminal', `❯ ${command}\n`); input.value = ''
    try { await api.runCommand(command) } catch (error) { appendOutput('terminal', `${error.message}\n`, 'stderr') }
  })
  document.querySelectorAll('.panel-tab').forEach((button) => button.addEventListener('click', () => {
    document.querySelectorAll('.panel-tab').forEach((item) => item.classList.toggle('active', item === button))
    if (button.dataset.panel === 'output') document.querySelector('#terminal-output').classList.add('show-output')
    else document.querySelector('#terminal-output').classList.remove('show-output')
    if (button.dataset.panel === 'problems') toast(t('Compiler diagnostics will appear here in a later stage.'))
  }))
  document.querySelector('#claude-open').addEventListener('click', () => { document.querySelector('#terminal-input').value = 'claude'; document.querySelector('#terminal-input').focus() })
}

function bindKeys() {
  document.addEventListener('keydown', (event) => {
    if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === 's') { event.preventDefault(); saveActive() }
    if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === 'b') { event.preventDefault(); api.build().catch((error) => toast(error.message, 'error')) }
    if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === 'p') { event.preventDefault(); openQuickFile() }
    if (event.key === 'F5') { event.preventDefault(); api.runGame().catch((error) => toast(error.message, 'error')) }
  })
}

export function bindControls() {
  bindExplorer()
  bindWindow()
  bindCompare()
  bindPanel()
  bindKeys()
}
