import { app } from 'electron'
import { execFileSync } from 'node:child_process'
import { promises as fs } from 'node:fs'
import path from 'node:path'
import { emit, observerFolder, pendingControlPath, studio, t, writeJson, x11WindowId } from './state.js'

// The observer loop's control mailbox: an agent writes a short button sequence to
// `.dwe-studio/observer/control/pending.json`; Studio claims it, sends it to the selected windows
// with X11 and records what ran in `result.json`, then waits for the capture after it.
const buttons = ['up', 'down', 'left', 'right', 'confirm', 'cancel', 'start']
const targetsOf = { duckstation: ['duckstation'], engine: ['engine'], both: ['duckstation', 'engine'] }
let lastCommandId = null
let busy = false

const inputActionFor = (game, action) => ({
  up: 'up', down: 'down', left: 'left', right: 'right',
  confirm: game === 'duckstation' ? 'ps_confirm' : 'confirm',
  cancel: game === 'duckstation' ? 'ps_cancel' : 'cancel',
  start: game === 'duckstation' ? 'ps_start' : 'start'
}[action])

export async function writeControlResult(result) {
  const resultPath = path.join(observerFolder(), 'control', 'result.json')
  await fs.mkdir(path.dirname(resultPath), { recursive: true })
  await writeJson(resultPath, result)
}

export async function failActionObservation(id, message) {
  const pending = studio.pendingActionObservation
  if (!pending || pending.id !== id) return
  studio.observerActive = false
  await writeControlResult({ ...pending, observation: {
    status: 'failed', error: message, failedAt: new Date().toISOString()
  } })
  studio.pendingActionObservation = null
  emit('observer:status', { status: 'action-capture-error', message })
}

/** Turns the loop on or off; off drops the pending sequence and fails a capture still awaited. */
export async function setObserverActive(active) {
  studio.observerActive = active === true
  if (studio.observerActive) return true
  const pending = studio.pendingActionObservation
  if (pending) await failActionObservation(pending.id, t('The loop stopped before the capture after the control was saved.'))
  await fs.unlink(pendingControlPath()).catch(() => {})
  return false
}

/** Takes the pending sequence (renamed so nobody else reads it), or null. */
async function claimCommand() {
  const pendingPath = pendingControlPath()
  const claimPath = `${pendingPath}.${process.pid}.claimed`
  try { await fs.rename(pendingPath, claimPath) }
  catch (error) {
    if (error.code !== 'ENOENT') emit('observer:status', { status: 'error', message: t('Could not take the control sequence: {message}', { message: error.message }) })
    return null
  }
  try { return { claimPath, command: JSON.parse(await fs.readFile(claimPath, 'utf8')) } }
  catch {
    await fs.unlink(claimPath).catch(() => {})
    emit('observer:status', { status: 'error', message: t('An unreadable control sequence was discarded.') })
    return null
  }
}

/** An action's checked parts, or an error: allowed targets and buttons, short text, bounded times. */
function checkAction(action) {
  const isText = action.type === 'text' || typeof action.text === 'string'
  if (!Object.hasOwn(targetsOf, action.target) || (isText ? action.target !== 'engine' : !buttons.includes(action.button))) {
    throw new Error(t('The command contains a target or button that is not allowed.'))
  }
  if (isText && (typeof action.text !== 'string' || !/^[A-Za-z0-9 ]{1,6}$/.test(action.text))) {
    throw new Error(t('The text may only contain up to 6 letters, numbers or spaces and is only sent to DWE.'))
  }
  const holdMs = Number(action.holdMs ?? 100)
  const delayAfterMs = Number(action.delayAfterMs ?? 100)
  if ((!isText && (!Number.isInteger(holdMs) || holdMs < 40 || holdMs > 1200)) || !Number.isInteger(delayAfterMs) || delayAfterMs < 0 || delayAfterMs > 2000) {
    throw new Error(t('The input durations exceed the allowed limits.'))
  }
  const targets = targetsOf[action.target]
  const costMs = ((isText ? action.text.length * 100 : holdMs) + delayAfterMs) * targets.length
  return { isText, holdMs, delayAfterMs, targets, costMs }
}

/** Sends one action to one game's window with the X11 helper. */
function sendToWindow(game, action, checked) {
  const windowId = x11WindowId(studio.captureSources.get(game) || '')
  if (!windowId) throw new Error(t('Select the {game} window before sending controls.', { game }))
  const helper = path.join(app.getAppPath(), 'out', 'native', 'x11-input')
  if (checked.isText) {
    execFileSync(helper, [windowId, 'type', action.text], { timeout: 3000, stdio: 'pipe' })
    return { game, type: 'text', text: action.text }
  }
  execFileSync(helper, [windowId, inputActionFor(game, action.button), String(checked.holdMs)], { timeout: 2500, stdio: 'pipe' })
  return { game, button: action.button, holdMs: checked.holdMs }
}

/** Runs a sequence's actions in order, adding each one sent to `executed`. */
async function runActions(actions, executed) {
  if (!Array.isArray(actions) || actions.length === 0 || actions.length > 12) throw new Error(t('The command must contain between 1 and 12 actions.'))
  let budgetMs = 0
  for (const action of actions) {
    if (!studio.observerActive) break
    const checked = checkAction(action)
    budgetMs += checked.costMs
    if (budgetMs > 20_000) throw new Error(t('The control sequence cannot exceed 20 seconds.'))
    for (const game of checked.targets) {
      executed.push(sendToWindow(game, action, checked))
      if (checked.delayAfterMs) await new Promise((resolve) => setTimeout(resolve, checked.delayAfterMs))
    }
  }
}

/** What ran is still awaited by a capture; a sequence that sent nothing only records its error. */
async function recordFailure(command, error, executed) {
  const result = { id: command?.id || null, error: error.message, executed, failedAt: new Date().toISOString() }
  if (executed.length) {
    studio.pendingActionObservation = { ...result, executedAt: result.failedAt, actions: executed, observation: { status: 'pending' } }
    await writeControlResult(studio.pendingActionObservation)
    emit('observer:action', { id: command.id, actions: executed })
  } else {
    studio.pendingActionObservation = null
    await writeControlResult(result)
  }
  emit('observer:status', { status: 'error', message: t('Could not run the game control: {message}', { message: error.message }) })
}

async function runCommand(command) {
  const executed = []
  try {
    if (!command || typeof command.id !== 'string' || command.id.length > 100 || command.id === lastCommandId) return
    await runActions(command.actions, executed)
    lastCommandId = command.id
    studio.pendingActionObservation = { id: command.id, executedAt: new Date().toISOString(), actions: executed, observation: { status: 'pending' } }
    await writeControlResult(studio.pendingActionObservation)
    emit('observer:action', { id: command.id, actions: executed })
  } catch (error) {
    await recordFailure(command, error, executed)
  }
}

/** Fails a capture awaited for more than 15 seconds; true while one is awaited. */
async function awaitingCapture() {
  const pending = studio.pendingActionObservation
  if (!pending) return false
  if (Date.now() - Date.parse(pending.executedAt) > 15_000) {
    await failActionObservation(pending.id, t('The capture after the control did not arrive within 15 seconds. Restart the loop after checking both captures.'))
  }
  return true
}

export async function pollAIInputQueue() {
  if (!studio.observerActive || busy || process.platform !== 'linux') return
  if (await awaitingCapture()) return
  const claimed = await claimCommand()
  if (!claimed) return
  busy = true
  try {
    await runCommand(claimed.command)
  } finally {
    await fs.unlink(claimed.claimPath).catch(() => {})
    busy = false
  }
}
