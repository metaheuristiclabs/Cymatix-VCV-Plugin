// Browser page for the VCV Rack "Cymatix" module (its browser renderer).
// Runs hydra-synth, defines the CV functions (uni, bi, voct, outUni, ...),
// and talks to the module over a WebSocket on the same local address.
(() => {
  'use strict'

  const NUM_IN = 8, NUM_KNOB = 4, NUM_OUT = 4

  const DEFAULT_CODE = `// Cymatix in VCV Rack. Ctrl+Shift+Enter runs it and saves it in the patch.
// CV 1 (0-10 V) sets the stripes, CV 2 (+/-5 V) scrolls them,
// CV 3 turns the picture, CV 4 sets the mirror count,
// knobs K1 and K2 set the noise warp.
osc(uni(1, 4, 60), bi(2, -0.2, 0.2), 1.2)
  .rotate(bi(3, -3.14, 3.14))
  .kaleid(() => Math.round(uni(4, 2, 8)()))
  .modulate(noise(knob(1, 0.5, 6)), knob(2, 0, 0.4))
  .out()

// Back to Rack: centre brightness on OUT 1 (0-10 V),
// a sine following Hydra's time on OUT 2 (+/-5 V).
outUni(1, () => pixel(0.5, 0.5))
outBi(2, () => Math.sin(time * 2))
`

  // ------------------------------------------------------------ state from Rack
  const rack = {
    cv: new Array(NUM_IN).fill(0),
    con: new Array(NUM_IN).fill(0),
    k: new Array(NUM_KNOB).fill(0.5),
    bpm: 0, beats: 0, beatsAt: 0, rst: null,
    primary: true, port: location.port,
    previewWidth: 256, previewFps: 30,
  }

  const $ = (id) => document.getElementById(id)
  const canvas = $('hydra')
  const editor = $('editor')
  const logEl = $('log')
  const statusEl = $('status')
  const dot = $('dot')
  const ui = $('ui')

  const params = new URLSearchParams(location.search)
  const audioOn = params.get('audio') === '1'
  const resScale = Math.max(0.25, Math.min(2, parseFloat(params.get('scale') || '1') || 1))

  // ------------------------------------------------------------ hydra
  function size () {
    return [Math.max(2, Math.round(innerWidth * resScale)), Math.max(2, Math.round(innerHeight * resScale))]
  }
  const [w0, h0] = size()
  canvas.width = w0
  canvas.height = h0
  const hydra = new Hydra({
    canvas,
    width: w0,
    height: h0,
    detectAudio: audioOn,
    autoLoop: false,
    makeGlobal: true,
    enableStreamCapture: false,
  })
  let resizeTimer = 0
  addEventListener('resize', () => {
    clearTimeout(resizeTimer)
    resizeTimer = setTimeout(() => {
      const [w, h] = size()
      hydra.setResolution(w, h)
    }, 120)
  })

  // ------------------------------------------------------------ libraries
  // Extensions such as hyper-hydra and hydra-datamosh look for the instance here.
  window.hydraSynth = hydra

  // loadScript works like the Hydra editor's, but loads each address once,
  // so switching scenes doesn't fetch it again, and fails with a clear message.
  const scripts = new Map()
  window.loadScript = (url = '') => {
    if (!scripts.has(url)) {
      scripts.set(url, new Promise((resolve, reject) => {
        const el = document.createElement('script')
        el.src = url
        // a first load from the web can take a moment, so say so
        const remote = /^https?:/.test(url)
        if (remote) setTimeout(() => log(`loading ${url.replace(/^https?:\/\/[^/]+\/(gh\/)?/, '').split('@')[0]} from the web…`), 0)
        el.onload = () => { if (remote) log('ran all'); resolve() }
        el.onerror = () => {
          scripts.delete(url)
          el.remove()
          reject(new Error(`could not load ${url}` + (/^https?:/.test(url) ? ' (it needs the internet)' : '')))
        }
        document.head.appendChild(el)
      }))
    }
    return scripts.get(url)
  }

  // Every setFunction is kept, so the second Hydra that feeds datamosh
  // knows the same functions (Hydra-FCS curves, for one).
  const fnDefs = []
  const copyDef = (d) => JSON.parse(JSON.stringify(d))
  const baseSetFunction = window.setFunction
  window.setFunction = (def) => {
    fnDefs.push(copyDef(def))
    if (mosh.hydra) mosh.hydra.synth.setFunction(copyDef(def))
    return baseSetFunction(def)
  }

  // ---- datamosh: hydra-datamosh by emptyflash, loaded from its GitHub at a fixed commit
  const DATAMOSH_URL = 'https://cdn.jsdelivr.net/gh/emptyflash/hydra-datamosh@7ad721d3a0e7d56212e6384a92a25eb8f5128ddb/datamosh.js'
  const mosh = {
    hydra: null, out: null, feed: null, feedSrc: null, params: null, ready: null,
    fallback: false, active: false, ctl: { speed: 2, key: 0 }, lastKey: false, lastProcess: 0,
  }
  // One feed function for every scene, so the library keeps one encoder and
  // one source; each scene redraws the feed instead of starting another loop.
  const moshFeed = (h) => {}
  // The library only encodes when more than 1/60 s passed since its last
  // frame, which a 60 Hz screen hits about half the time and a faster screen
  // never does. Its frames are paced to 20 ms here so it encodes every time.
  const raf = window.requestAnimationFrame.bind(window)
  window.requestAnimationFrame = (cb) => {
    if (cb && cb.name === 'processFrame') {
      const wait = (t) => {
        const now = performance.now()
        if (now - mosh.lastProcess >= 20) { mosh.lastProcess = now; cb(t) } else raf(wait)
      }
      return raf(wait)
    }
    return raf(cb)
  }
  async function moshInit () {
    const c = document.createElement('canvas')
    mosh.hydra = new Hydra({
      canvas: c, width: 640, height: 360,
      makeGlobal: false, autoLoop: false, detectAudio: false, enableStreamCapture: false,
    })
    for (const d of fnDefs) mosh.hydra.synth.setFunction(copyDef(d))
    window.newHydra = mosh.hydra // the library uses this instance as the feed
    if (typeof VideoEncoder === 'undefined' || typeof VideoDecoder === 'undefined') {
      mosh.fallback = true
      mosh.out = hydra.createSource(hydra.s.length)
      mosh.out.init({ src: mosh.hydra.canvas })
      log('this browser has no WebCodecs, so datamosh scenes play without the mosh', true)
      return
    }
    setTimeout(() => log('loading hydra-datamosh from the web…'), 0)
    const lib = await import(DATAMOSH_URL)
    mosh.params = { hydra }
    // speed is read for every encoded frame, so CV can drive it
    Object.defineProperty(mosh.params, 'speed', {
      get: () => clamp(Math.round(+num(mosh.ctl.speed) || 1), 1, 16),
      set: () => {},
      enumerable: true,
    })
    mosh.out = await lib.datamosh(moshFeed, mosh.params)
    mosh.feed = mosh.hydra.s[mosh.hydra.s.length - 1]
    mosh.feedSrc = mosh.feed.src
    log('ran all')
  }
  // mosh(h => h.osc().out(), { speed, key }) returns a source for src().
  // speed: frames repeated per frame (1 to 16, a number or a CV function).
  // key: a function; when it goes high the mosh resets to a clean frame.
  window.mosh = async (patch, opts = {}) => {
    if (!mosh.ready) {
      mosh.ready = moshInit().catch((e) => {
        mosh.ready = null
        throw new Error(`datamosh: ${e.message || e}` + (/fetch|import|load/i.test(String(e)) ? ' (it needs the internet)' : ''))
      })
    }
    await mosh.ready
    mosh.ctl = { speed: opts.speed ?? 2, key: opts.key ?? 0 }
    if (mosh.feed) mosh.feed.src = mosh.feedSrc
    patch(mosh.hydra.synth)
    if (mosh.params) mosh.params.keyFrame = true
    mosh.active = true
    return mosh.out
  }
  // A scene without mosh() lets the encoder rest.
  function moshIdle () {
    if (!mosh.active) return
    mosh.active = false
    if (mosh.feed) mosh.feed.src = null
    if (mosh.hydra) mosh.hydra.synth.solid().out()
  }
  function moshTick (dt) {
    if (!mosh.active) return
    let k = false
    try { k = +num(mosh.ctl.key) > 0.5 } catch (e) {}
    if (k && !mosh.lastKey && mosh.params) mosh.params.keyFrame = true
    mosh.lastKey = k
    if (mosh.fallback) mosh.hydra.tick(dt)
  }

  // ------------------------------------------------------------ helpers
  const clamp = (v, a, b) => Math.min(b, Math.max(a, v))
  const num = (v) => (typeof v === 'function' ? v() : v)
  const chan = (n, count) => clamp(Math.floor(n) || 1, 1, count) - 1

  // A value read every frame. Hydra calls functions it is given, so these
  // drop straight into arguments: osc(uni(1, 4, 60)).
  function signal (read) {
    const f = () => read()
    // .lag(seconds): one-pole smoothing in page time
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
    // .step(size): quantize to multiples of size
    f.step = (s = 1) => signal(() => Math.round(read() / s) * s)
    return f
  }

  // lfo(rate, min, max, shape, offset): a smooth oscillator for second-order
  // control. rate is in Hz and may be a function (a knob, a CV or another lfo),
  // and the phase is accumulated, so turning the rate never makes it jump.
  // shape: 'sine' or 'tri'. offset (0 to 1) starts it part way round, so two
  // lfos can run in quadrature. RST puts every lfo back to its start.
  let lfos = []
  window.lfo = (rate = 0.1, min = -1, max = 1, shape = 'sine', offset = 0) => {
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

  // ------------------------------------------------------------ CV in
  window.cv = (n = 1) => rack.cv[chan(n, NUM_IN)]
  window.patched = (n = 1) => !!rack.con[chan(n, NUM_IN)]
  window.uni = (n = 1, min = 0, max = 1) => {
    const i = chan(n, NUM_IN)
    return signal(() => min + clamp(rack.cv[i] / 10, 0, 1) * (max - min))
  }
  window.bi = (n = 1, min = -1, max = 1) => {
    const i = chan(n, NUM_IN)
    return signal(() => min + clamp((rack.cv[i] + 5) / 10, 0, 1) * (max - min))
  }
  window.voct = (n = 1, base = 1) => {
    const i = chan(n, NUM_IN)
    return signal(() => base * Math.pow(2, clamp(rack.cv[i], -10, 10)))
  }
  window.gate = (n = 1, thresh = 1) => {
    const i = chan(n, NUM_IN)
    return signal(() => (rack.cv[i] >= thresh ? 1 : 0))
  }
  window.knob = (n = 1, min = 0, max = 1) => {
    const i = chan(n, NUM_KNOB)
    return signal(() => min + rack.k[i] * (max - min))
  }
  // Beats from CLK, carried forward between messages so motion stays smooth.
  function beatsNow () {
    if (rack.bpm <= 0) return rack.beats
    const ahead = (performance.now() - rack.beatsAt) / 60000 * rack.bpm
    return rack.beats + Math.min(ahead, 0.25)
  }
  window.beat = (mul = 1) => signal(() => beatsNow() * mul)
  window.phase = (mul = 1) => signal(() => {
    const b = beatsNow() * mul
    return b - Math.floor(b)
  })

  // ------------------------------------------------------------ out to CV
  const outs = new Array(NUM_OUT).fill(null)
  const outVolts = new Array(NUM_OUT).fill(0)
  function setOut (n, fn, map) {
    outs[chan(n, NUM_OUT)] = { fn, map }
  }
  window.outVolts = (n, fn) => setOut(n, fn, (v) => clamp(v, -10, 10))
  window.outUni = (n, fn, min = 0, max = 1) =>
    setOut(n, fn, (v) => 10 * clamp((v - min) / ((max - min) || 1), 0, 1))
  window.outBi = (n, fn, min = -1, max = 1) =>
    setOut(n, fn, (v) => -5 + 10 * clamp((v - min) / ((max - min) || 1), 0, 1))
  window.outGate = (n, fn, thresh = 0.5) => setOut(n, fn, (v) => (v >= thresh ? 10 : 0))
  window.clearOuts = () => { outs.fill(null); outVolts.fill(0); lfos = [] }

  // ------------------------------------------------------------ reading the picture
  // A small copy of the output, used for pixel()/average() and the panel preview.
  const grab = document.createElement('canvas')
  const grabCtx = grab.getContext('2d', { willReadFrequently: true })
  let grabData = null
  let grabbedThisFrame = false
  let avgCache = null
  let wantPixels = false

  function grabFrame (width) {
    const aspect = canvas.height / canvas.width
    const w = Math.max(16, Math.min(1024, Math.round(width)))
    const h = Math.max(9, Math.round(w * aspect))
    if (grab.width !== w || grab.height !== h) { grab.width = w; grab.height = h }
    grabCtx.drawImage(canvas, 0, 0, w, h)
    grabData = grabCtx.getImageData(0, 0, w, h)
    grabbedThisFrame = true
    avgCache = null
  }
  function ensureGrab () {
    wantPixels = true
    if (!grabbedThisFrame) grabFrame(Math.max(64, rack.previewWidth || 64))
  }
  window.pixel = (x = 0.5, y = 0.5, ch = 'l') => {
    ensureGrab()
    if (!grabData) return 0
    const px = clamp(Math.floor(num(x) * grabData.width), 0, grabData.width - 1)
    const py = clamp(Math.floor(num(y) * grabData.height), 0, grabData.height - 1)
    const i = (py * grabData.width + px) * 4
    const d = grabData.data
    if (ch === 'r') return d[i] / 255
    if (ch === 'g') return d[i + 1] / 255
    if (ch === 'b') return d[i + 2] / 255
    return (0.2126 * d[i] + 0.7152 * d[i + 1] + 0.0722 * d[i + 2]) / 255
  }
  window.average = (ch = 'l') => {
    ensureGrab()
    if (!grabData) return 0
    if (!avgCache) {
      const d = grabData.data
      let r = 0, g = 0, b = 0
      const n = d.length / 4
      for (let i = 0; i < d.length; i += 4) { r += d[i]; g += d[i + 1]; b += d[i + 2] }
      r /= n * 255; g /= n * 255; b /= n * 255
      avgCache = { r, g, b, l: 0.2126 * r + 0.7152 * g + 0.0722 * b }
    }
    return avgCache[ch] ?? avgCache.l
  }

  // ------------------------------------------------------------ connection
  let ws = null
  let connected = false
  let retry = 500
  let receivedCode = false

  function setStatus () {
    dot.classList.toggle('on', connected)
    if (!connected) {
      statusEl.textContent = 'not connected: start VCV Rack with the Hydra module, this page reconnects by itself'
      return
    }
    let s = `connected to VCV Rack on port ${rack.port}`
    if (!rack.primary) s += ' · another page drives the outputs and preview'
    if (rack.bpm > 0) s += ` · ${rack.bpm.toFixed(1)} bpm`
    statusEl.textContent = s
  }

  function connect () {
    try {
      ws = new WebSocket(`ws://${location.host}/ws`)
    } catch (e) {
      setTimeout(connect, retry)
      return
    }
    ws.binaryType = 'arraybuffer'
    ws.onopen = () => {
      connected = true
      retry = 500
      setStatus()
    }
    ws.onclose = () => {
      connected = false
      setStatus()
      retry = Math.min(retry * 1.5, 4000)
      setTimeout(connect, retry)
    }
    ws.onerror = () => {}
    ws.onmessage = (ev) => {
      if (typeof ev.data !== 'string') return
      let m
      try { m = JSON.parse(ev.data) } catch (e) { return }
      if (m.t === 's') {
        for (let i = 0; i < NUM_IN; i++) { rack.cv[i] = +m.cv[i] || 0; rack.con[i] = m.con[i] }
        for (let i = 0; i < NUM_KNOB; i++) rack.k[i] = +m.k[i] || 0
        const wasBpm = rack.bpm
        rack.bpm = m.bpm
        rack.beats = m.beats
        rack.beatsAt = performance.now()
        rack.previewWidth = m.pw
        rack.previewFps = m.pf
        if (rack.rst !== null && m.rst !== rack.rst) onReset()
        rack.rst = m.rst
        if ((wasBpm > 0) !== (rack.bpm > 0)) setStatus()
      } else if (m.t === 'hello') {
        rack.primary = !!m.primary
        rack.port = m.port
        rack.previewWidth = m.previewWidth
        rack.previewFps = m.previewFps
        setStatus()
        if (m.code && m.code.trim()) {
          loadCode(m.code)
        } else if (!receivedCode) {
          // a new module: save what this page is running into the patch
          sendCode(editor.value)
        }
        receivedCode = true
      } else if (m.t === 'code') {
        loadCode(m.code || '')
      } else if (m.t === 'primary') {
        rack.primary = !!m.v
        setStatus()
      }
    }
  }

  function send (obj) {
    if (ws && ws.readyState === 1) ws.send(JSON.stringify(obj))
  }
  function sendCode (code) {
    send({ t: 'code', code })
  }

  function onReset () {
    lfoReset()
    hydra.synth.time = 0
    window.time = 0
    rack.beats = 0
    rack.beatsAt = performance.now()
  }

  // ------------------------------------------------------------ code
  function log (msg, isError) {
    logEl.textContent = msg
    logEl.classList.toggle('error', !!isError)
    // the Editor expander in Rack shows this line too
    if (rack.primary) send({ t: 'log', msg: String(msg).slice(0, 300), err: !!isError })
  }

  const AsyncFunction = Object.getPrototypeOf(async function () {}).constructor
  function run (code, all) {
    // Check the syntax first, so a typo leaves the running patch and outputs alone
    try {
      new AsyncFunction(code)
    } catch (e) {
      log(String(e), true)
      return false
    }
    if (all) { clearOuts(); moshIdle() }
    // async wrapper, the way the Hydra editor runs code, so `await` works
    const wrapped = `(async () => {\n${code}\n})()`
    try {
      const p = (0, eval)(wrapped)
      if (p && p.catch) p.catch((e) => log(String(e), true))
      log(all ? 'ran all' : 'ran selection')
    } catch (e) {
      log(String(e), true)
    }
  }

  function loadCode (code) {
    editor.value = code
    run(code, true)
  }

  function runAll () {
    run(editor.value, true)
    sendCode(editor.value)
    toast('saved in the Rack patch')
  }

  function currentLine () {
    const v = editor.value, p = editor.selectionStart
    const a = v.lastIndexOf('\n', p - 1) + 1
    let b = v.indexOf('\n', p)
    if (b < 0) b = v.length
    return v.slice(a, b)
  }
  function currentBlock () {
    const lines = editor.value.split('\n')
    let pos = 0, idx = 0
    for (; idx < lines.length; idx++) {
      if (pos + lines[idx].length >= editor.selectionStart) break
      pos += lines[idx].length + 1
    }
    let a = idx, b = idx
    while (a > 0 && lines[a - 1].trim() !== '') a--
    while (b < lines.length - 1 && lines[b + 1].trim() !== '') b++
    return lines.slice(a, b + 1).join('\n')
  }

  let toastTimer = 0
  function toast (msg) {
    const t = $('toast')
    t.textContent = msg
    t.classList.add('show')
    clearTimeout(toastTimer)
    toastTimer = setTimeout(() => t.classList.remove('show'), 1200)
  }

  function toggleUi () {
    ui.classList.toggle('hidden')
  }
  function fullscreen () {
    if (!document.fullscreenElement) document.documentElement.requestFullscreen().catch(() => {})
    else document.exitFullscreen()
  }

  addEventListener('keydown', (e) => {
    const ctrl = e.ctrlKey || e.metaKey
    if (ctrl && e.shiftKey && e.key === 'Enter') { e.preventDefault(); runAll() }
    else if (ctrl && e.key === 'Enter') { e.preventDefault(); run(editor.selectionStart !== editor.selectionEnd ? editor.value.slice(editor.selectionStart, editor.selectionEnd) : currentLine(), false) }
    else if (e.altKey && e.key === 'Enter') { e.preventDefault(); run(currentBlock(), false) }
    else if (ctrl && e.shiftKey && (e.key === 'H' || e.key === 'h')) { e.preventDefault(); toggleUi() }
    else if (ctrl && e.shiftKey && (e.key === 'F' || e.key === 'f')) { e.preventDefault(); fullscreen() }
  })
  editor.addEventListener('keydown', (e) => {
    if (e.key === 'Tab') {
      e.preventDefault()
      const s = editor.selectionStart
      editor.setRangeText('  ', s, editor.selectionEnd, 'end')
    }
  })
  $('run').onclick = runAll
  $('hide').onclick = toggleUi
  $('full').onclick = fullscreen
  $('helpBtn').onclick = () => { $('help').hidden = !$('help').hidden; $('helpBtn').classList.toggle('on', !$('help').hidden) }
  const micBtn = $('mic')
  micBtn.classList.toggle('on', audioOn)
  micBtn.onclick = () => {
    const p = new URLSearchParams(location.search)
    if (audioOn) p.delete('audio'); else p.set('audio', '1')
    location.search = p.toString()
  }

  // ------------------------------------------------------------ frame loop
  let last = performance.now()
  let lastPreview = 0
  let fps = 0
  function frame (now) {
    const dt = Math.min(now - last, 250)
    last = now
    fps += (1000 / Math.max(dt, 1) - fps) * 0.05
    grabbedThisFrame = false

    if (rack.bpm > 0) window.bpm = rack.bpm
    moshTick(dt)
    try {
      hydra.tick(dt)
    } catch (e) {
      log(String(e), true)
    }

    // Preview for the panel screen, from the primary page only
    const pw = rack.primary && connected ? rack.previewWidth : 0
    // big previews cost more to copy, so they go a little less often
    const previewFps = Math.min(rack.previewFps, pw > 768 ? 15 : pw > 384 ? 20 : 30)
    const sendPreview = pw > 0 && now - lastPreview >= 1000 / Math.max(1, previewFps) &&
      ws && ws.bufferedAmount < 1 << 22
    if (sendPreview || wantPixels || outs.some(Boolean)) {
      // pixel() may already have grabbed this frame; grab at preview size if we send one
      if (sendPreview && (!grabbedThisFrame || grab.width !== Math.round(pw))) grabFrame(pw)
    }

    // Outputs
    let anyOut = false
    for (let i = 0; i < NUM_OUT; i++) {
      const o = outs[i]
      if (!o) continue
      anyOut = true
      try {
        const v = +num(o.fn)
        if (Number.isFinite(v)) outVolts[i] = o.map(v)
      } catch (e) {
        log(`OUT ${i + 1}: ${e}`, true)
        outs[i] = null
      }
    }
    if (connected && rack.primary) send({ t: 'o', v: outVolts, fps: Math.round(fps) })

    if (sendPreview && grabData) {
      lastPreview = now
      const w = grabData.width, h = grabData.height
      const buf = new Uint8Array(8 + w * h * 4)
      buf[0] = 72; buf[1] = 66; buf[2] = 70; buf[3] = 49 // "HBF1"
      buf[4] = w & 255; buf[5] = w >> 8; buf[6] = h & 255; buf[7] = h >> 8
      buf.set(grabData.data, 8)
      ws.send(buf)
    }
    wantPixels = false
    requestAnimationFrame(frame)
  }

  // ------------------------------------------------------------ start
  editor.value = DEFAULT_CODE
  run(DEFAULT_CODE, true)
  setStatus()
  connect()
  requestAnimationFrame(frame)
  window.__hydraBridge = { rack, outs, outVolts, run, loadCode, mosh }
})()
