// Build-only. Reproduce the local vector motif used in Preview 3.
// The shell ships a flattened image in its resources and never executes JS.
const fs = require('node:fs')
const path = require('node:path')
const vm = require('node:vm')
const sharp = require('sharp')
const root = path.resolve(__dirname, '../preview')
const source = fs.readFileSync(path.join(root, 'ui/m-aurora.js'), 'utf8')
const svg = vm.runInNewContext(source, { photos: {}, fileData: value => value }, { timeout: 1500 })
if (typeof svg !== 'string' || !svg.startsWith('<svg ') || !svg.endsWith('</svg>')) throw new Error('Unexpected artwork')
const out = path.join(root, 'desktop/fjord.png')
fs.mkdirSync(path.dirname(out), { recursive: true })
sharp(Buffer.from(svg)).resize(800, 450).png({ compressionLevel: 9 }).toFile(out)
  .then(result => console.log(out, result.width, result.height, result.size))
