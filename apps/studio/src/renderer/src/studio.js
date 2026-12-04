import { translate } from '../../shared/i18n.js'

// What every part of the page shares: the main process's calls, the texts and the page's state.
export const api = window.dweStudio
export const t = (text, values) => translate(api.language, text, values)
export const state = { tabs: [], activePath: null, activeGame: null, dirty: new Set(), running: new Set(), managedRunning: new Set(), output: [], changed: [], files: [], workspaceMode: 'compare', discPath: null, captureSources: [], captureStreams: new Map(), observing: false, observingBusy: false, observerTimer: null, observerErrorTimer: null, observerLogCursor: 0 }
export function escapeHtml(text) { return text.replace(/[&<>"']/g, (char) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' })[char]) }
export function toast(message, type = 'info') {
  const el = document.createElement('div'); el.className = `toast ${type}`; el.textContent = message
  document.querySelector('#toasts').append(el); setTimeout(() => el.remove(), 3000)
}

export function pathName(file) { return file.split('/').pop() }
