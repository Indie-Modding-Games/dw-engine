async function decodeFrame(dataUrl) {
  const image = new Image()
  image.src = dataUrl
  await image.decode()
  return image
}

export async function comparisonImage(frames) {
  if (!frames.duckstation.length || !frames.engine.length) return null
  const images = await Promise.all(['duckstation', 'engine'].map((kind) => decodeFrame(frames[kind].at(-1))))
  const canvas = document.createElement('canvas')
  canvas.width = images[0].width + images[1].width + 16
  canvas.height = Math.max(...images.map((image) => image.height)) + 32
  const context = canvas.getContext('2d', { alpha: false })
  context.fillStyle = '#101419'
  context.fillRect(0, 0, canvas.width, canvas.height)
  context.fillStyle = '#ffffff'
  context.font = '16px sans-serif'
  const labels = ['PS1 original · DuckStation', 'Remake · DWE']
  let x = 0
  for (const [index, image] of images.entries()) {
    context.fillText(labels[index], x + 8, 22)
    context.drawImage(image, x, 32)
    x += image.width + 16
  }
  return canvas.toDataURL('image/jpeg', 0.8)
}

export async function motionSheet(frames, kind) {
  const count = Math.min(12, frames[kind].length)
  if (!count) return null
  const indices = Array.from({ length: count }, (_, index) => Math.round(index * (frames[kind].length - 1) / Math.max(1, count - 1)))
  const images = await Promise.all(indices.map((index) => decodeFrame(frames[kind][index])))
  const width = 320
  const height = Math.round(images[0].height * width / images[0].width)
  const canvas = document.createElement('canvas')
  canvas.width = width * 4
  canvas.height = (height + 28) * Math.ceil(count / 4)
  const context = canvas.getContext('2d', { alpha: false })
  context.fillStyle = '#101419'
  context.fillRect(0, 0, canvas.width, canvas.height)
  context.font = '14px sans-serif'
  const start = Date.parse(frames.frameTimes[kind][0])
  for (const [index, image] of images.entries()) {
    const x = (index % 4) * width
    const y = Math.floor(index / 4) * (height + 28)
    const elapsed = Date.parse(frames.frameTimes[kind][indices[index]]) - start
    context.fillStyle = '#ffffff'
    context.fillText(`${kind === 'duckstation' ? 'PS1' : 'DWE'} · #${indices[index] + 1} · ${elapsed} ms`, x + 6, y + 19)
    context.drawImage(image, x, y + 28, width, height)
  }
  return canvas.toDataURL('image/jpeg', 0.8)
}

