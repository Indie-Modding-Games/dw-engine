import * as monaco from 'monaco-editor'
import { svg } from './icons.js'
import { api, escapeHtml, pathName, state, t, toast } from './studio.js'
import { fileGlyph, refreshTree } from './tree.js'

export let editor
let editorHost

export function createEditor() {
  editorHost = document.querySelector('#editor')
  editor = monaco.editor.create(editorHost, {
    value: '', language: 'cpp', theme: 'dwe-dark', automaticLayout: true, minimap: { enabled: false },
    fontSize: 13, fontFamily: '"JetBrains Mono", "Cascadia Code", monospace', lineHeight: 22,
    tabSize: 2, insertSpaces: true, scrollBeyondLastLine: false, wordWrap: 'off',
    padding: { top: 10 }, renderLineHighlight: 'all', smoothScrolling: true,
    bracketPairColorization: { enabled: true }, guides: { indentation: true, bracketPairs: true },
    overviewRulerBorder: false, hideCursorInOverviewRuler: true
  })
  monaco.editor.defineTheme('dwe-dark', {
    base: 'vs-dark', inherit: true, rules: [
      { token: 'keyword', foreground: 'C792EA' }, { token: 'string', foreground: 'C3E88D' },
      { token: 'comment', foreground: '697586', fontStyle: 'italic' }, { token: 'number', foreground: 'F78C6C' }
    ], colors: { 'editor.background': '#15171d', 'editor.foreground': '#c7cbd4', 'editorLineNumber.foreground': '#555d6b', 'editorLineNumber.activeForeground': '#aeb6c5', 'editor.lineHighlightBackground': '#202631', 'editorCursor.foreground': '#70b7ff', 'editor.selectionBackground': '#31435e' }
  })
  editor.onDidChangeCursorPosition(({ position }) => { document.querySelector('#cursor-status').textContent = `Ln ${position.lineNumber}, Col ${position.column}` })
}

function langFor(file) {
  const ext = file.split('.').pop().toLowerCase()
  return ({ c: 'c', cc: 'cpp', cpp: 'cpp', h: 'cpp', hh: 'cpp', hpp: 'cpp', lua: 'lua', yaml: 'yaml', yml: 'yaml', json: 'json', md: 'markdown', sh: 'shell', py: 'python', cmake: 'cmake' })[ext] || 'plaintext'
}

function findTab(file) { return state.tabs.find((tab) => tab.path === file) }
function renderTabs() {
  const host = document.querySelector('#tabs')
  host.querySelectorAll('.file-tab').forEach((tab) => tab.remove())
  host.querySelector('.empty-tabs')?.remove()
  for (const tab of state.tabs) {
    const button = document.createElement('button')
    button.className = `file-tab ${tab.path === state.activePath ? 'active' : ''}`
    button.innerHTML = `${fileGlyph(tab.name)}<span>${tab.name}</span>${tab.readOnly ? '<i class="readonly-lock">R</i>' : ''}${state.dirty.has(tab.path) ? '<i class="dirty-tab"></i>' : ''}<span class="tab-close">${svg('close')}</span>`
    button.addEventListener('click', (event) => {
      if (event.target.closest('.tab-close')) { closeTab(tab.path); return }
      activateTab(tab.path)
    })
    host.insertBefore(button, host.querySelector('.tab-tools'))
  }
  if (!state.tabs.length) host.insertAdjacentHTML('afterbegin', '<div class="empty-tabs">DWE Studio</div>')
}

export async function openFile(file) {
  try {
    let tab = findTab(file)
    if (!tab) {
      const readOnly = file.startsWith('decomp:')
      const sourcePath = file.replace(/^decomp:/, '')
      const data = readOnly ? await api.readReference(sourcePath) : await api.read(sourcePath)
      tab = { path: file, name: pathName(sourcePath), readOnly, content: data.content, model: monaco.editor.createModel(data.content, langFor(sourcePath), monaco.Uri.parse(`${readOnly ? 'dwe-decomp' : 'file'}:///${sourcePath}`)) }
      state.tabs.push(tab)
      tab.model.onDidChangeContent(() => {
        if (tab.model.getValue() === tab.content) state.dirty.delete(tab.path)
        else state.dirty.add(tab.path)
        renderTabs(); refreshTree()
      })
    }
    activateTab(file)
  } catch (error) { toast(error.message, 'error') }
}

function activateTab(file) {
  const tab = findTab(file)
  if (!tab) return
  state.activePath = file
  editor.setModel(tab.model)
  editor.updateOptions({ readOnly: tab.readOnly })
  const sourcePath = file.replace(/^decomp:/, '')
  document.querySelector('#breadcrumb').innerHTML = `${tab.readOnly ? '<span class="read-only-pill">DW_DECOMP · SOLO LECTURA</span><span class="crumb-chevron">›</span>' : ''}${sourcePath.split('/').map((part, index) => `${index ? '<span class="crumb-chevron">›</span>' : ''}<span>${part}</span>`).join('')}`
  document.querySelector('#language-status').textContent = langFor(sourcePath).toUpperCase()
  document.querySelector('.welcome').hidden = true
  editorHost.classList.add('has-model')
  editor.focus()
  renderTabs(); refreshTree()
}

function closeTab(file) {
  if (state.dirty.has(file) && !confirm(t('{name} has unsaved changes. Close anyway?', { name: pathName(file) }))) return
  const tab = findTab(file)
  tab?.model.dispose()
  state.tabs = state.tabs.filter((item) => item.path !== file)
  state.dirty.delete(file)
  if (state.activePath === file) {
    state.activePath = state.tabs.at(-1)?.path || null
    if (state.activePath) activateTab(state.activePath)
    else { editor.setModel(null); document.querySelector('.welcome').hidden = false; editorHost.classList.remove('has-model') }
  }
  renderTabs(); refreshTree()
}

export async function saveActive() {
  const tab = findTab(state.activePath)
  if (!tab) return
  if (tab.readOnly) { toast(t('The decomp is mounted as a read-only reference.')); return }
  try {
    await api.write(tab.path, tab.model.getValue())
    tab.content = tab.model.getValue()
    state.dirty.delete(tab.path)
    document.querySelector('#status-sync').textContent = '●  ' + t('Saved')
    setTimeout(() => { document.querySelector('#status-sync').textContent = '●  ' + t('Synced') }, 1500)
    renderTabs(); refreshTree(); toast(t('{name} saved', { name: pathName(tab.path) }), 'success')
  } catch (error) { toast(error.message, 'error') }
}

export function changedFile(event) {
  const index = state.changed.findIndex((item) => item.path === event.path)
  if (index >= 0) state.changed.splice(index, 1)
  state.changed.unshift(event)
  state.changed = state.changed.slice(0, 8)
  document.querySelector('#change-count').textContent = String(state.changed.length)
  document.querySelector('#change-list').innerHTML = state.changed.map((item) => `<div class="change-item"><span class="change-kind ${item.event}">${item.event === 'change' ? 'M' : item.event === 'add' ? 'A' : 'D'}</span><span class="change-path">${escapeHtml(item.path)}</span><time>${t('now')}</time></div>`).join('')
  document.querySelector('#status-file-change').textContent = `↻ ${event.path}`
  const tab = findTab(event.path)
  if (tab && !state.dirty.has(tab.path)) {
    api.read(tab.path).then(({ content }) => {
      tab.content = content; tab.model.setValue(content)
    }).catch(() => {})
  } else if (tab && state.dirty.has(tab.path)) toast(t('{name} changed on disk; your local changes were kept.', { name: pathName(tab.path) }), 'info')
  refreshTree()
}

/** Closes every tab and shows the welcome page for a newly chosen project. */
export function resetEditor(project) {
  for (const tab of state.tabs) tab.model.dispose()
  state.tabs = []; state.activePath = null; state.dirty.clear(); state.changed = []
  editor.setModel(null)
  document.querySelector('.welcome').hidden = false
  editorHost.classList.remove('has-model')
  document.querySelector('#project-name').textContent = project.name
  document.querySelector('#tree-root').textContent = project.name.toUpperCase()
  document.querySelector('#change-list').innerHTML = `<div class="no-changes">${t('Waiting for changes in the tree…')}</div>`
  document.querySelector('#change-count').textContent = '0'
  renderTabs(); refreshTree()
}
