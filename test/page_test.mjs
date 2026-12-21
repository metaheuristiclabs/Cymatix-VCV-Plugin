// Opens the Hydra page in headless Chrome against bridge_harness and checks
// that CV arrives, outputs go back, code is saved, and a preview is sent.
// usage: node page_test.mjs <chrome> <port> <outDir>
import { createRequire } from 'module'
const require = createRequire(import.meta.url)
const { chromium } = require('/opt/node-tools/node_modules/playwright-core')

const [chrome, port, outDir] = process.argv.slice(2)
const url = `http://127.0.0.1:${port}/`
const browser = await chromium.launch({
  executablePath: chrome,
  args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--ignore-gpu-blocklist', '--use-gl=angle'],
})
const page = await browser.newPage({ viewport: { width: 1100, height: 640 } })
const errors = []
page.on('console', (m) => { if (m.type() === 'error' || m.type() === 'warning') errors.push(`${m.type()}: ${m.text()}`) })
page.on('pageerror', (e) => errors.push('pageerror: ' + e.message))
await page.goto(url)
await page.waitForTimeout(4000)
const s1 = await page.evaluate(() => {
  const b = window.__hydraBridge
  return {
    status: document.getElementById('status').textContent,
    cv: b.rack.cv.slice(0, 3), con: b.rack.con.slice(0, 3), k: b.rack.k, bpm: b.rack.bpm, beats: b.rack.beats,
    outVolts: b.outVolts, uni1: uni(1, 4, 60)(), bi2: bi(2)(), voct3: voct(3, 2)(), gate3: gate(3)(), knob1: knob(1, 0, 10)(),
    pixel: pixel(0.5, 0.5), avg: average(), phase: phase()(), beat: beat()(), lagged: uni(1).lag(0.5)(), step: uni(1, 0, 10).step(2)(),
    time: window.time, glVendor: (() => { const c = document.getElementById('hydra'); return c.width + 'x' + c.height })(),
  }
})
console.log('STATE1', JSON.stringify(s1))
await page.screenshot({ path: `${outDir}/page-default.png` })

// Edit the code in the editor and run all with the keyboard
await page.click('#editor')
await page.evaluate(() => { document.getElementById('editor').value = 'shape(4, uni(1, 0.1, 0.8), 0.01).color(1, 0.3, knob(1)).out()\noutUni(3, () => average())\noutGate(4, gate(3))\noutVolts(1, 7.5)' })
await page.keyboard.press('Control+Shift+Enter')
await page.waitForTimeout(1500)
const s2 = await page.evaluate(() => ({ log: document.getElementById('log').textContent, outVolts: window.__hydraBridge.outVolts }))
console.log('STATE2', JSON.stringify(s2))
await page.screenshot({ path: `${outDir}/page-edited.png` })

// A second page takes over as primary; the first page is told
const page2 = await browser.newPage({ viewport: { width: 640, height: 360 } })
await page2.goto(url)
await page2.waitForTimeout(2500)
const p1 = await page.evaluate(() => ({ primary: window.__hydraBridge.rack.primary, status: document.getElementById('status').textContent }))
const p2 = await page2.evaluate(() => ({ primary: window.__hydraBridge.rack.primary, editor: document.getElementById('editor').value.slice(0, 40) }))
console.log('PRIMARY', JSON.stringify({ p1, p2 }))
await page2.close()
await page.waitForTimeout(1500)
const p1b = await page.evaluate(() => window.__hydraBridge.rack.primary)
console.log('PRIMARY_AFTER_CLOSE', p1b)

// Hide UI, error handling
const before = await page.evaluate(() => window.__hydraBridge.outVolts.slice())
await page.evaluate(() => window.__hydraBridge.run('osc(.oops', true))
await page.waitForTimeout(300)
console.log('ERRLOG', await page.evaluate(() => document.getElementById('log').textContent), 'outs kept:', JSON.stringify(await page.evaluate(() => [window.__hydraBridge.outVolts[0], window.__hydraBridge.outVolts[3], !!window.__hydraBridge.outs[0]])))
await page.waitForTimeout(6000)  // stay around for the harness's half-time code push
const s3 = await page.evaluate(() => ({ editor: document.getElementById('editor').value.slice(0, 60) }))
console.log('STATE3', JSON.stringify(s3))
await page.keyboard.press('Control+Shift+H')
await page.waitForTimeout(500)
await page.screenshot({ path: `${outDir}/page-hidden.png` })
console.log('ERRORS', JSON.stringify(errors.slice(0, 10)))

// security checks: wrong Host / Origin are refused
const http = await import('http')
const req = (headers, path = '/') => new Promise((res) => {
  const r = http.request({ host: '127.0.0.1', port, path, headers }, (resp) => { res(resp.statusCode) })
  r.on('upgrade', (resp, socket) => { socket.destroy(); res(resp.statusCode) })
  r.on('error', () => res('err')); r.end()
})
console.log('HOST_EVIL', await req({ Host: 'evil.example:' + port }))
console.log('WS_BAD_ORIGIN', await req({ Host: '127.0.0.1:' + port, Upgrade: 'websocket', Connection: 'Upgrade', 'Sec-WebSocket-Key': 'dGhlIHNhbXBsZSBub25jZQ==', 'Sec-WebSocket-Version': '13', Origin: 'http://evil.example' }, '/ws'))
console.log('WS_GOOD_ORIGIN', await req({ Host: '127.0.0.1:' + port, Upgrade: 'websocket', Connection: 'Upgrade', 'Sec-WebSocket-Key': 'dGhlIHNhbXBsZSBub25jZQ==', 'Sec-WebSocket-Version': '13', Origin: 'http://127.0.0.1:' + port }, '/ws'))
const trav = await new Promise((res) => { http.get({ host: '127.0.0.1', port, path: '/..%2f..%2fplugin.json' }, (r) => res(r.statusCode)) })
console.log('TRAVERSAL', trav)
await browser.close()
