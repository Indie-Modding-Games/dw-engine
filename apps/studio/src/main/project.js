import { promises as fs } from 'node:fs'
import path from 'node:path'
import { studio, t } from './state.js'

const ignoredNames = new Set(['.git', 'node_modules', 'build', 'dist', 'out', 'content/base', '.cache', 'target'])
export const ignoredDecompNames = new Set(['.git', 'build', 'asm', 'disks', 'node_modules', '.claude', '.codex', '.venv', 'venv', '__pycache__', '.github', '.devcontainer'])
const sourceExtensions = new Set(['.c', '.cc', '.cpp', '.h', '.hh', '.hpp', '.lua', '.yaml', '.yml', '.json', '.md', '.cmake', '.txt', '.sh', '.py'])
const readLimit = 2_000_000

export function isIgnored(relativePath) {
  const normalized = relativePath.split(path.sep).join('/')
  if (normalized === 'content/base' || normalized.startsWith('content/base/')) return true
  const parts = normalized.split('/')
  return parts.some((part) => ignoredNames.has(part)) || parts.some((part) => part.startsWith('.') && !['.github', '.agents'].includes(part))
}

const leaves = (root, candidate) => {
  const relative = path.relative(root, candidate)
  return relative.startsWith('..') || path.isAbsolute(relative)
}

function resolveProjectPath(relativePath) {
  const candidate = path.resolve(studio.projectRoot, relativePath || '.')
  if (leaves(studio.projectRoot, candidate)) throw new Error(t('The path leaves the project.'))
  return candidate
}

export async function resolveProjectFile(relativePath) {
  const candidate = resolveProjectPath(relativePath)
  const realRoot = await fs.realpath(studio.projectRoot)
  const realCandidate = await fs.realpath(candidate)
  if (leaves(realRoot, realCandidate)) throw new Error(t('The path leaves the project.'))
  return realCandidate
}

export async function resolveReadOnlyReference(relativePath) {
  const candidate = path.resolve(studio.decompRoot, relativePath || '.')
  const realRoot = await fs.realpath(studio.decompRoot)
  const realCandidate = await fs.realpath(candidate)
  if (leaves(realRoot, realCandidate)) throw new Error(t('The path leaves the decomp reference.'))
  return realCandidate
}

/** A text file of at most 2 MB, for the editor. */
export async function readTextFile(absolute, relativePath, tooBig) {
  const stat = await fs.stat(absolute)
  if (!stat.isFile() || stat.size > readLimit) throw new Error(tooBig)
  return { path: relativePath, content: await fs.readFile(absolute, 'utf8'), modifiedAt: stat.mtimeMs }
}

export async function writeProjectFile(relativePath, content) {
  if (typeof content !== 'string' || content.length > readLimit) throw new Error(t('The content exceeds the 2 MB limit.'))
  const absolute = await resolveProjectFile(relativePath)
  await fs.writeFile(absolute, content, 'utf8')
  return { path: relativePath, savedAt: Date.now() }
}

const directoriesFirst = (a, b) => a.isDirectory() === b.isDirectory() ? a.name.localeCompare(b.name) : a.isDirectory() ? -1 : 1

/** The source files of a tree, five folders deep, directories first. */
export async function listTreeAt(root, directory = '', depth = 0, ignored = ignoredNames) {
  if (depth > 5) return []
  const absolute = path.resolve(root, directory || '.')
  if (leaves(root, absolute)) throw new Error(t('The path leaves the selected root.'))
  const entries = await fs.readdir(absolute, { withFileTypes: true })
  const output = []
  for (const entry of entries.sort(directoriesFirst)) {
    const normalized = path.join(directory, entry.name).split(path.sep).join('/')
    if (normalized.split('/').some((part) => ignored.has(part)) || (root === studio.projectRoot && isIgnored(normalized)) || entry.isSymbolicLink()) continue
    if (entry.isDirectory()) {
      output.push({ name: entry.name, path: normalized, type: 'directory', children: await listTreeAt(root, normalized, depth + 1, ignored) })
    } else if (sourceExtensions.has(path.extname(entry.name)) || entry.name === 'CMakeLists.txt') {
      output.push({ name: entry.name, path: normalized, type: 'file' })
    }
  }
  return output
}
