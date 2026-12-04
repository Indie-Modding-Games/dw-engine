import { openFile } from './editor.js'
import { svg } from './icons.js'
import { api, escapeHtml, state, t, toast } from './studio.js'


export function fileGlyph(file) {
  const ext = file.split('.').pop().toLowerCase()
  const cls = ['cpp','cc','c','hpp','h'].includes(ext) ? 'cpp' : ext === 'lua' ? 'lua' : ['yaml','yml'].includes(ext) ? 'yaml' : ext === 'md' ? 'md' : ext === 'json' ? 'json' : 'other'
  return `<span class="file-type ${cls}">${cls === 'cpp' ? 'C++' : cls === 'lua' ? '◆' : cls === 'yaml' ? 'Y' : cls === 'md' ? 'M' : cls === 'json' ? '{}' : '·'}</span>`
}

function renderTree(nodes, host, depth = 0, namespace = 'project') {
  for (const node of nodes) {
    const row = document.createElement('div')
    const fileKey = namespace === 'decomp' ? `decomp:${node.path}` : node.path
    row.className = `tree-row ${node.type} ${state.activePath === fileKey ? 'selected' : ''}`
    row.style.setProperty('--depth', depth)
    if (node.type === 'directory') {
      row.innerHTML = `${svg('chevron')} ${svg('folder')}<span>${node.name}</span>`
      const children = document.createElement('div')
      children.className = 'tree-children'
      row.addEventListener('click', () => { row.classList.toggle('collapsed'); children.hidden = !children.hidden })
      host.append(row, children)
      renderTree(node.children || [], children, depth + 1, namespace)
    } else {
      row.innerHTML = `${fileGlyph(node.name)}<span>${node.name}</span>${state.dirty.has(node.path) ? '<i class="dirty-mark"></i>' : ''}`
      row.addEventListener('click', () => openFile(fileKey))
      host.append(row)
    }
  }
}

export async function refreshTree() {
  try {
    state.files = await api.tree()
    const tree = document.querySelector('#file-tree')
    tree.innerHTML = ''
    renderTree(state.files, tree)
  } catch (error) { toast(error.message, 'error') }
}

export async function refreshDecompTree() {
  const tree = document.querySelector('#decomp-tree')
  try {
    const files = await api.referenceTree()
    tree.innerHTML = ''
    renderTree(files, tree, 0, 'decomp')
  } catch {
    tree.innerHTML = `<div class="decomp-unavailable">${t('Set {variable} to see the reference.', { variable: '<code>DWE_DECOMP</code>' })}</div>`
  }
}

function flatten(files, result = []) {
  for (const node of files) node.type === 'directory' ? flatten(node.children || [], result) : result.push(node.path)
  return result
}

export function openQuickFile() {
  const existing = document.querySelector('.quick-open')
  if (existing) { existing.remove(); return }
  const modal = document.createElement('div'); modal.className = 'quick-open'
  modal.innerHTML = `<input placeholder="${t('Find a file by name…')}" autofocus><div class="quick-results"></div>`
  document.body.append(modal)
  const input = modal.querySelector('input'); input.focus()
  const draw = () => {
    const query = input.value.toLowerCase(); const matches = flatten(state.files).filter((file) => file.toLowerCase().includes(query)).slice(0, 12)
    modal.querySelector('.quick-results').innerHTML = matches.map((file) => `<button>${fileGlyph(file)} ${escapeHtml(file)}</button>`).join('')
    modal.querySelectorAll('button').forEach((button, index) => button.addEventListener('click', () => { openFile(matches[index]); modal.remove() }))
  }
  input.addEventListener('input', draw); draw()
  modal.addEventListener('click', (event) => { if (event.target === modal) modal.remove() })
  input.addEventListener('keydown', (event) => { if (event.key === 'Escape') modal.remove(); if (event.key === 'Enter') modal.querySelector('button')?.click() })
}

