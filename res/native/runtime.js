// Cymatix in-module renderer: the JavaScript side.
//
// Runs inside the module (QuickJS), with no browser. It builds the shaders
// with hydra-synth's own generator code (./hydra-synth, unchanged, AGPL-3.0),
// keeps the same CV functions as the browser page (uni, bi, knob, lfo, outUni,
// pixel, ...), and hands each frame's shaders and uniform values to the C++
// renderer, which draws them with OpenGL on the panel.
//
// The C++ side provides globalThis.__host:
//   log(msg, isError), now() in ms, readWeb(name) -> text or null,
//   fetchStart(url) -> id, fetchPoll(id) -> null while waiting, else [ok, textOrError]
import GeneratorFactory from './hydra-synth/generator-factory.js'
import ArrayUtils from './hydra-synth/lib/array-utils.js'

const host = globalThis.__host
const NUM_IN = 8, NUM_KNOB = 4, NUM_OUT = 4
const NUM_HYDRA_OUT = 4

globalThis.window = globalThis
globalThis.console = {
  log: (...a) => host.log(a.map(String).join(' '), false),
  info: (...a) => host.log(a.map(String).join(' '), false),
  warn: (...a) => host.log(a.map(String).join(' '), true),
  error: (...a) => host.log(a.map(String).join(' '), true),
}
const performance = { now: () => host.now() }
globalThis.performance = performance

const clamp = (v, a, b) => Math.min(b, Math.max(a, v))
const num = (v) => (typeof v === 'function' ? v() : v)
const chan = (n, count) => clamp(Math.floor(n) || 1, 1, count) - 1

let lastLog = ''
function log (msg, isError) {
  msg = String(msg)
  lastLog = msg
  host.log(msg.slice(0, 300), !!isError)
}

// ------------------------------------------------------------ outputs and sources
let shaderSerial = 0
class NativeOutput {
  constructor (id, label) {
    this.id = id
    this.label = label
    this.precision = 'highp'
    this.pass = null
    this.version = 0
    this.uniforms = {}
  }
  render (passes) {
    this.pass = passes[0]
    this.version = ++shaderSerial
    this.sent = false
  }
  clear () { this.pass = null; this.version = ++shaderSerial; this.sent = false }
  getTexture () { return { __tex: 'o', id: this.id } }
  getCurrent () { return this.getTexture() }
  resize () {}
  tick () {}
}

// Camera, video, image and screen sources need a browser; here they stay black.
class NativeSource {
  constructor (id) { this.id = id; this.label = `s${id}` }
  getTexture () { return { __tex: 's', id: this.id } }
  _browserOnly (what) { log(`s${this.id}.${what}: cameras, videos, images and screens need the browser mode`, true) }
  init () { this._browserOnly('init') }
  initCam () { this._browserOnly('initCam') }
  initVideo () { this._browserOnly('initVideo') }
  initImage () { this._browserOnly('initImage') }
  initScreen () { this._browserOnly('initScreen') }
  initStream () { this._browserOnly('initStream') }
  clear () {}
  tick () {}
  resize () {}
}

const outputs = []
for (let i = 0; i < NUM_HYDRA_OUT; i++) outputs.push(new NativeOutput(i, `o${i}`))
// a hidden fifth output stands in for datamosh's second Hydra (see mosh below)
const moshOut = new NativeOutput(NUM_HYDRA_OUT, 'mosh')
const allOutputs = outputs.concat([moshOut])
const sources = [0, 1, 2, 3].map((i) => new NativeSource(i))

let renderTarget = 0 // -1 = all four
const synth = {
  time: 0,
  bpm: 30,
  width: 1280,
  height: 720,
  fps: undefined,
  stats: { fps: 0 },
  speed: 1,
  mouse: { x: 0, y: 0 },
  render: (o) => { renderTarget = o && typeof o.id === 'number' && o.id < NUM_HYDRA_OUT ? o.id : -1 },
  setResolution: () => {},
  update: () => {},
  afterUpdate: () => {},
  hush: () => {
    for (const o of outputs) o.clear()
    renderTarget = 0
    globalThis.update = () => {}
    globalThis.afterUpdate = () => {}
  },
  tick: () => {},
}
outputs.forEach((o) => { synth[o.label] = o; globalThis[o.label] = o })
sources.forEach((s) => { synth[s.label] = s; globalThis[s.label] = s })

ArrayUtils.init()
const generator = new GeneratorFactory({
  defaultOutput: outputs[0],
  defaultUniforms: {},
  changeListener: ({ type, method, synth: g }) => {
    if (type === 'add') {
      synth[method] = g.generators[method]
      globalThis[method] = g.generators[method]
    }
  },
})
synth.setFunction = generator.setFunction.bind(generator)

// globals the way Hydra makes them
globalThis.setFunction = synth.setFunction
globalThis.render = synth.render
globalThis.hush = synth.hush
globalThis.time = 0
globalThis.bpm = 30
globalThis.speed = 1
globalThis.update = () => {}
globalThis.afterUpdate = () => {}
globalThis.width = synth.width
globalThis.height = synth.height
globalThis.mouse = synth.mouse
// audio input needs the browser; a.fft stays at 0 so patches still run
globalThis.a = {
  fft: [0, 0, 0, 0], vol: 0,
  setBins (n) { this.fft = new Array(Math.max(1, n | 0)).fill(0) },
  setSmooth () {}, setCutoff () {}, setScale () {}, show () {}, hide () {}, onBeat () {},
}
// extensions such as hyper-hydra look for the instance here
const hydraInstance = { synth, sandbox: { makeGlobal: true }, o: outputs, s: sources, output: outputs[0], regl: {} }
globalThis.hydraSynth = hydraInstance
globalThis._hydra = hydraInstance

// ------------------------------------------------------------ state from Rack
const rack = {
  cv: new Array(NUM_IN).fill(0),
  con: new Array(NUM_IN).fill(false),
  k: new Array(NUM_KNOB).fill(0.5),
  bpm: 0, beats: 0, beatsAt: 0, rst: null,
}

// ------------------------------------------------------------ CV functions (same as the browser page)
function signal (read) {
  const f = () => read()
  f.lag = (seconds = 0.1) => {
    let y = null, last = performance.now()
    return signal(() => {
      const now = performance.now()
      const x = read()
      if (y === null) y = x
      const k = 1 - Math.exp(-(now - last) / 1000 / Math.max(1e-4, seconds))
      last = now
      y += (x - y) * k
      return y
    })
  }
  f.step = (s = 1) => signal(() => Math.round(read() / s) * s)
  return f
}

let lfos = []
globalThis.lfo = (rate = 0.1, min = -1, max = 1, shape = 'sine', offset = 0) => {
  const st = { phase: offset % 1, start: offset % 1, last: null }
  lfos.push(st)
  return signal(() => {
    const now = performance.now()
    const dt = st.last === null ? 0 : Math.min(0.1, (now - st.last) / 1000)
    st.last = now
    st.phase = (st.phase + (+num(rate) || 0) * dt) % 1
    if (st.phase < 0) st.phase += 1
    const p = st.phase
    const w = shape === 'tri' ? (p < 0.25 ? 4 * p : p < 0.75 ? 2 - 4 * p : 4 * p - 4) : Math.sin(2 * Math.PI * p)
    return min + (w + 1) / 2 * (max - min)
  })
}
const lfoReset = () => { for (const st of lfos) st.phase = st.start }

globalThis.cv = (n = 1) => rack.cv[chan(n, NUM_IN)]
globalThis.patched = (n = 1) => !!rack.con[chan(n, NUM_IN)]
globalThis.uni = (n = 1, min = 0, max = 1) => {
  const i = chan(n, NUM_IN)
  return signal(() => min + clamp(rack.cv[i] / 10, 0, 1) * (max - min))
}
globalThis.bi = (n = 1, min = -1, max = 1) => {
  const i = chan(n, NUM_IN)
  return signal(() => min + clamp((rack.cv[i] + 5) / 10, 0, 1) * (max - min))
}
globalThis.voct = (n = 1, base = 1) => {
  const i = chan(n, NUM_IN)
  return signal(() => base * Math.pow(2, clamp(rack.cv[i], -10, 10)))
}
globalThis.gate = (n = 1, thresh = 1) => {
  const i = chan(n, NUM_IN)
  return signal(() => (rack.cv[i] >= thresh ? 1 : 0))
}
globalThis.knob = (n = 1, min = 0, max = 1) => {
  const i = chan(n, NUM_KNOB)
  return signal(() => min + rack.k[i] * (max - min))
}
function beatsNow () {
  if (rack.bpm <= 0) return rack.beats
  const ahead = (performance.now() - rack.beatsAt) / 60000 * rack.bpm
  return rack.beats + Math.min(ahead, 0.25)
}
globalThis.beat = (mul = 1) => signal(() => beatsNow() * mul)
globalThis.phase = (mul = 1) => signal(() => {
  const b = beatsNow() * mul
  return b - Math.floor(b)
})

// ------------------------------------------------------------ out to CV
const outs = new Array(NUM_OUT).fill(null)
const outVolts = new Array(NUM_OUT).fill(0)
function setOut (n, fn, map) { outs[chan(n, NUM_OUT)] = { fn, map } }
globalThis.outVolts = (n, fn) => setOut(n, fn, (v) => clamp(v, -10, 10))
globalThis.outUni = (n, fn, min = 0, max = 1) =>
  setOut(n, fn, (v) => 10 * clamp((v - min) / ((max - min) || 1), 0, 1))
globalThis.outBi = (n, fn, min = -1, max = 1) =>
  setOut(n, fn, (v) => -5 + 10 * clamp((v - min) / ((max - min) || 1), 0, 1))
globalThis.outGate = (n, fn, thresh = 0.5) => setOut(n, fn, (v) => (v >= thresh ? 10 : 0))
globalThis.clearOuts = () => { outs.fill(null); outVolts.fill(0); lfos = [] }

// ------------------------------------------------------------ reading the picture
// The renderer copies a small version of the picture when a patch reads it.
let grab = null // { w, h, data: Uint8Array RGBA, top row first }
let wantPixels = false
let avgCache = null
globalThis.pixel = (x = 0.5, y = 0.5, ch = 'l') => {
  wantPixels = true
  if (!grab) return 0
  const px = clamp(Math.floor(num(x) * grab.w), 0, grab.w - 1)
  const py = clamp(Math.floor(num(y) * grab.h), 0, grab.h - 1)
  const i = (py * grab.w + px) * 4
  const d = grab.data
  if (ch === 'r') return d[i] / 255
  if (ch === 'g') return d[i + 1] / 255
  if (ch === 'b') return d[i + 2] / 255
  return (0.2126 * d[i] + 0.7152 * d[i + 1] + 0.0722 * d[i + 2]) / 255
}
globalThis.average = (ch = 'l') => {
  wantPixels = true
  if (!grab) return 0
  if (!avgCache) {
    const d = grab.data
    let r = 0, g = 0, b = 0
    const n = d.length / 4
    for (let i = 0; i < d.length; i += 4) { r += d[i]; g += d[i + 1]; b += d[i + 2] }
    r /= n * 255; g /= n * 255; b /= n * 255
    avgCache = { r, g, b, l: 0.2126 * r + 0.7152 * g + 0.0722 * b }
  }
  return avgCache[ch] ?? avgCache.l
}

// ------------------------------------------------------------ libraries
// loadScript('hydra-arithmetics.js') runs the copy included with the plugin.
// A web address is fetched once by the module and kept in its cache folder.
const scripts = new Map()
const fetches = new Map() // id -> { resolve, reject, url }
function runScriptText (text, name) {
  ;(0, eval)(text)
  return name
}
globalThis.loadScript = (url = '') => {
  url = String(url)
  if (!scripts.has(url)) {
    scripts.set(url, new Promise((resolve, reject) => {
      if (/^https:\/\//.test(url)) {
        const short = url.replace(/^https?:\/\/[^/]+\/(gh\/)?/, '').split('@')[0]
        log(`loading ${short}…`)
        const id = host.fetchStart(url)
        fetches.set(id, {
          url,
          resolve: (text) => {
            try { runScriptText(text, url); log('ran all'); resolve() } catch (e) { scripts.delete(url); reject(e) }
          },
          reject: (err) => { scripts.delete(url); reject(new Error(`could not load ${short}: ${err} (the first load needs the internet)`)) },
        })
        return
      }
      const name = url.replace(/^\.?\//, '')
      const text = /^[A-Za-z0-9_.-]+\.js$/.test(name) ? host.readWeb(name) : null
      if (text === null || text === undefined) {
        scripts.delete(url)
        reject(new Error(`could not load ${url}`))
        return
      }
      try { runScriptText(text, name); resolve() } catch (e) { scripts.delete(url); reject(e) }
    }))
  }
  return scripts.get(url)
}
function pollFetches () {
  for (const [id, f] of fetches) {
    const r = host.fetchPoll(id)
    if (r === null || r === undefined) continue
    fetches.delete(id)
    if (r[0]) f.resolve(r[1]); else f.reject(r[1])
  }
}

// mosh(h => ..., opts): in the browser this runs hydra-datamosh, which needs
// the browser's video encoder. Here the patch inside still plays, drawn into a
// hidden output, without the datamosh effect.
let moshWarned = false
globalThis.mosh = async (patch) => {
  if (!moshWarned) {
    moshWarned = true
    setTimeout0(() => log('datamosh needs the browser mode, so this scene plays without the mosh'))
  }
  const prev = generator.defaultOutput
  generator.defaultOutput = moshOut
  try {
    patch(synth)
  } finally {
    generator.defaultOutput = prev
  }
  return moshOut
}
function moshIdle () { moshOut.clear() }

// small timer support (setTimeout/setInterval), run from the frame loop
let timers = []
let timerId = 1
function setTimeout0 (fn, ms = 0) {
  const id = timerId++
  timers.push({ id, at: performance.now() + (+ms || 0), fn, every: 0 })
  return id
}
globalThis.setTimeout = setTimeout0
globalThis.setInterval = (fn, ms = 0) => {
  const id = timerId++
  timers.push({ id, at: performance.now() + Math.max(1, +ms || 0), fn, every: Math.max(1, +ms || 0) })
  return id
}
globalThis.clearTimeout = globalThis.clearInterval = (id) => { timers = timers.filter((t) => t.id !== id) }
function runTimers () {
  const now = performance.now()
  const due = timers.filter((t) => t.at <= now)
  if (!due.length) return
  timers = timers.filter((t) => t.at > now || t.every)
  for (const t of due) {
    if (t.every) t.at = now + t.every
    try { t.fn() } catch (e) { log(String(e), true) }
  }
}

// ------------------------------------------------------------ running code
const AsyncFunction = Object.getPrototypeOf(async function () {}).constructor
let ranOk = false
function run (code, all) {
  try {
    // check the syntax first, so a typo leaves the running patch alone
    new AsyncFunction(code)
  } catch (e) {
    log(String(e), true)
    return false
  }
  if (all) {
    clearOuts()
    moshIdle()
    timers = []
  }
  const wrapped = `(async () => {\n${code}\n})()`
  try {
    lastLog = ''
    const p = (0, eval)(wrapped)
    if (p && p.catch) p.catch((e) => log(String(e), true))
    if (!lastLog) log(all ? 'ran all' : 'ran selection')
    ranOk = true
  } catch (e) {
    log(String(e), true)
  }
  return true
}

function onReset () {
  lfoReset()
  synth.time = 0
  globalThis.time = 0
  rack.beats = 0
  rack.beatsAt = performance.now()
}

// ------------------------------------------------------------ frame
let last = null
let fps = 0
function uniformValue (v, props) {
  try {
    if (typeof v === 'function') v = v(null, props)
  } catch (e) {
    v = 0
  }
  if (v && v.__tex) return ['t', v.__tex === 'o' ? v.id : -1 - v.id]
  if (typeof v === 'number') return ['f', Number.isFinite(v) ? v : 0]
  if (Array.isArray(v)) return ['v', ...v.slice(0, 4).map((x) => (Number.isFinite(+x) ? +x : 0))]
  if (typeof v === 'boolean') return ['f', v ? 1 : 0]
  return ['f', 0]
}

// state: [cv x8, con x8, k x4, bpm, beats, resets]
function frame (dtMs, state, w, h) {
  for (let i = 0; i < NUM_IN; i++) { rack.cv[i] = +state[i] || 0; rack.con[i] = !!state[NUM_IN + i] }
  for (let i = 0; i < NUM_KNOB; i++) rack.k[i] = +state[2 * NUM_IN + i] || 0
  const base = 2 * NUM_IN + NUM_KNOB
  rack.bpm = +state[base] || 0
  rack.beats = +state[base + 1] || 0
  rack.beatsAt = performance.now()
  const rst = state[base + 2]
  if (rack.rst !== null && rst !== rack.rst) onReset()
  rack.rst = rst
  if (rack.bpm > 0) globalThis.bpm = rack.bpm
  synth.width = globalThis.width = w
  synth.height = globalThis.height = h

  pollFetches()
  runTimers()

  const dt = Math.min(dtMs, 250)
  fps += (1000 / Math.max(dt, 1) - fps) * 0.05
  synth.stats.fps = Math.round(fps)
  // Hydra's sandbox reads these globals back every frame
  synth.speed = +globalThis.speed
  if (!Number.isFinite(synth.speed)) synth.speed = 1
  synth.bpm = +globalThis.bpm || 30
  synth.time += dt * 0.001 * synth.speed
  globalThis.time = synth.time
  avgCache = null

  if (typeof globalThis.update === 'function') {
    try { globalThis.update(dt) } catch (e) { log(String(e), true); globalThis.update = () => {} }
  }

  const props = { time: synth.time, bpm: synth.bpm, mouse: synth.mouse, resolution: [w, h] }
  const shaders = []
  const passes = []
  for (const o of allOutputs) {
    if (!o.pass) {
      if (!o.sent) { shaders.push([o.id, o.version, '']); o.sent = true }
      continue
    }
    if (!o.sent) {
      shaders.push([o.id, o.version, o.pass.frag])
      o.sent = true
    }
    const u = []
    for (const name of Object.keys(o.pass.uniforms)) {
      if (name === 'time' || name === 'resolution' || name === 'prevBuffer') continue
      u.push([name, ...uniformValue(o.pass.uniforms[name], props)])
    }
    passes.push([o.id, o.version, u])
  }

  if (typeof globalThis.afterUpdate === 'function') {
    try { globalThis.afterUpdate(dt) } catch (e) { log(String(e), true); globalThis.afterUpdate = () => {} }
  }

  for (let i = 0; i < NUM_OUT; i++) {
    const o = outs[i]
    if (!o) continue
    try {
      const v = +num(o.fn)
      if (Number.isFinite(v)) outVolts[i] = o.map(v)
    } catch (e) {
      log(`OUT ${i + 1}: ${e}`, true)
      outs[i] = null
    }
  }

  const want = wantPixels
  wantPixels = false
  return { s: shaders, p: passes, r: renderTarget, o: outVolts, os: outs.map(Boolean), px: want }
}

// After a frame ran too long (an endless loop in update(), say): drop the
// per-frame hooks, then, if it keeps happening, the whole patch.
function recover (hard) {
  globalThis.update = () => {}
  globalThis.afterUpdate = () => {}
  if (hard) {
    synth.hush()
    clearOuts()
    log('the patch kept taking too long each frame, so it was stopped', true)
  }
}

globalThis.__native = {
  recover,
  run: (code) => run(String(code), true),
  frame,
  setPixels: (w, h, buf) => { grab = { w, h, data: new Uint8Array(buf) }; avgCache = null },
  shaderError: (id, msg) => log(`shader for ${id === NUM_HYDRA_OUT ? 'the mosh feed' : 'o' + id} could not compile: ${msg}`, true),
}
