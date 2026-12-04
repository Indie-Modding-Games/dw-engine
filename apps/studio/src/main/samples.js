import { promises as fs } from 'node:fs'
import path from 'node:path'
import { t } from './state.js'

const readReviewed = async (mailbox) => {
  try { return JSON.parse(await fs.readFile(path.join(mailbox, 'processed.json'), 'utf8')) }
  catch (error) {
    if (error.code !== 'ENOENT') throw error
    return { processed: [] }
  }
}

async function keepInHistory(mailbox, oldPath, id) {
  const historyPath = path.join(mailbox, 'history')
  await fs.mkdir(historyPath, { recursive: true })
  try { await fs.rename(oldPath, path.join(historyPath, id)) }
  catch (error) { if (error.code !== 'ENOENT') throw error }
}

/**
 * The samples that left the manifest: reviewed evidence and action results outlive the rolling
 * capture window (moved to `history/`), the rest are deleted. A malformed review ledger must never
 * cause evidence to be deleted.
 */
export async function retireOldSamples(mailbox, previous, retained) {
  const reviewed = await readReviewed(mailbox)
  if (!Array.isArray(reviewed.processed)) throw new Error(t('processed.json must contain a processed list; the evidence is kept uncleaned.'))
  const reviewedIds = new Set(reviewed.processed.map((entry) => entry.id))
  const samplesPath = path.join(mailbox, 'samples')
  for (const old of previous) {
    if (retained.some((entry) => entry.id === old.id)) continue
    const oldPath = path.join(samplesPath, old.id)
    if (old.actionId || reviewedIds.has(old.id)) await keepInHistory(mailbox, oldPath, old.id)
    else await fs.rm(oldPath, { recursive: true, force: true })
  }
}
