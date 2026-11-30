// OURS. The web build (tools/build_web.sh) in a headless Chromium,
// driven over the DevTools protocol: the page loaded, the cover clicked
// to begin, the demo waited for until it runs, then a list of steps -
// keys, waits, canvas captures, frame-rate counts and page expressions -
// with every console message and WebGL warning logged.
//
//     node tools/webdrive.mjs OUTDIR STEPS
//
// STEPS is a list separated by |:
//
//     key:K       a key: one character, 'space' or 'Escape'
//     hold:K:MS   a key held down for MS milliseconds
//     wait:MS     milliseconds of wall time
//     shot:NAME   OUTDIR/NAME.png, the canvas's own pixels
//     page:NAME   OUTDIR/NAME.png, the whole viewport as the page shows it
//     fps:MS      the browser's frames counted over MS, and g_demoTime
//     eval:EXPR   a page expression, its value logged
//
//     node tools/webdrive.mjs build/webdrive/a "wait:5000|fps:5000|shot:main"
//
// OUTDIR/log.txt holds the log, written as it goes to live.txt. Serve
// build/web first (cd build/web && py -3.10 -m http.server 8001).
//
// Environment:
//     BROWSER   required: the browser, Chrome for Testing's
//               chrome-headless-shell.exe
//     PAGE      the page, by default http://127.0.0.1:8001/?mute=1 - test
//               runs are always without music (CLAUDE.md 11)
//     VIEW      the browser window, WxH, by default 1100x1300
//
// It runs on the GPU through ANGLE on Direct3D 11, in a throwaway
// profile it deletes. Node 18 or later: emsdk's node is enough.
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';

const BROWSER = process.env.BROWSER || '';
const PAGE = process.env.PAGE || 'http://127.0.0.1:8001/?mute=1';
const VIEW = (process.env.VIEW || '1100x1300').split('x').map(Number);
const PORT = 9335;
const KEYS = {
  ' ': ['Space', 32], '.': ['Period', 190], Escape: ['Escape', 27],
  ']': ['BracketRight', 221], '[': ['BracketLeft', 219],
};

if (process.argv.length < 4) {
  console.log('node tools/webdrive.mjs OUTDIR STEPS - see the header');
  process.exit(2);
}
if (!BROWSER || !fs.existsSync(BROWSER)) {
  console.log('set BROWSER to chrome-headless-shell.exe - see the header');
  process.exit(2);
}
if (!/[?&]mute=1/.test(PAGE)) {
  console.log('PAGE must carry mute=1: test runs are without music');
  process.exit(2);
}
const out = process.argv[2];
const steps = process.argv[3].split('|');
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, 'live.txt'), '');
const prof = fs.mkdtempSync(path.join(os.tmpdir(), 'webdrive-'));
const proc = spawn(BROWSER, [`--remote-debugging-port=${PORT}`, `--user-data-dir=${prof}`,
  '--use-angle=d3d11', '--enable-gpu', '--ignore-gpu-blocklist',
  '--autoplay-policy=no-user-gesture-required', 'about:blank'], { stdio: 'ignore' });
const t0 = Date.now();
const log = [];
const pending = new Map();
let ws;
let id = 0;
let warnings = 0;

function sleep(ms) {
  return new Promise(r => setTimeout(r, ms));
}

function note(s) {
  const l = `[${((Date.now() - t0) / 1000).toFixed(1)}] ${s}`;
  log.push(l);
  console.log(l);
  fs.appendFileSync(path.join(out, 'live.txt'), l + '\n');
}

function send(method, params = {}) {
  return new Promise((res, rej) => {
    const i = ++id;
    const t = setTimeout(() => rej(new Error('timeout: ' + method)), 60000);
    pending.set(i, m => { clearTimeout(t); res(m); });
    ws.send(JSON.stringify({ id: i, method, params }));
  });
}

async function evaluate(expr, awaitPromise = false) {
  const r = await send('Runtime.evaluate', { expression: expr, returnByValue: true, awaitPromise });
  return r.result && r.result.result ? r.result.result.value : undefined;
}

async function key(k, holdMs = 0) {
  const known = KEYS[k];
  const code = known ? known[0] : (/[0-9]/.test(k) ? 'Digit' : 'Key') + k.toUpperCase();
  const vk = known ? known[1] : k.toUpperCase().charCodeAt(0);

  await send('Input.dispatchKeyEvent', { type: 'keyDown', key: k, code, windowsVirtualKeyCode: vk,
    text: k.length === 1 ? k : undefined });
  if (holdMs > 0) {
    await sleep(holdMs);
  }
  await send('Input.dispatchKeyEvent', { type: 'keyUp', key: k, code, windowsVirtualKeyCode: vk });
}

async function shot(name) {
  const r = await evaluate("(function () { var c = document.getElementById('canvas'), b = c.getBoundingClientRect();"
    + ' return [b.left, b.top, b.width, b.height, c.width]; })()');
  const s = await send('Page.captureScreenshot',
    { format: 'png', clip: { x: r[0], y: r[1], width: r[2], height: r[3], scale: r[4] / r[2] } });
  fs.writeFileSync(path.join(out, name + '.png'), Buffer.from(s.result.data, 'base64'));
  note(`shot ${name} title="${await evaluate('document.title')}"`);
}

async function fps(ms) {
  const r = await evaluate(`new Promise(function (done) {
      var n = 0, t0 = performance.now(), d0 = Module._web_clock(), worst = 0, last = t0;
      function tick(t) {
        n++;
        worst = Math.max(worst, t - last);
        last = t;
        if (t - t0 < ${ms}) { requestAnimationFrame(tick); }
        else { done([n, t - t0, Module._web_clock() - d0, worst]); }
      }
      requestAnimationFrame(tick);
    })`, true);
  note(`fps ${(r[0] * 1000 / r[1]).toFixed(1)} over ${(r[1] / 1000).toFixed(1)} s, worst frame ${r[3].toFixed(1)} ms,`
    + ` g_demoTime moved ${r[2].toFixed(2)} s`);
}

function message(ev) {
  const m = JSON.parse(ev.data);

  if (m.id && pending.has(m.id)) {
    pending.get(m.id)(m);
    pending.delete(m.id);
  } else if (m.method === 'Runtime.consoleAPICalled') {
    note('console.' + m.params.type + ': ' + m.params.args.map(a => a.value ?? a.description).join(' '));
  } else if (m.method === 'Runtime.exceptionThrown') {
    const d = m.params.exceptionDetails;
    note('EXCEPTION: ' + (d.exception && d.exception.description || d.text));
  } else if (m.method === 'Log.entryAdded' && warnings++ < 40) {
    note('log.' + m.params.entry.level + ': ' + m.params.entry.text);
  }
}

async function main() {
  let status = '';
  let state = '';

  for (let i = 0; i < 50; i++) {
    try {
      await (await fetch(`http://127.0.0.1:${PORT}/json/version`)).json();
      break;
    } catch (e) {
      await sleep(200);
    }
  }
  const page = await (await fetch(`http://127.0.0.1:${PORT}/json/new?about:blank`, { method: 'PUT' })).json();
  ws = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise(r => ws.addEventListener('open', r));
  ws.addEventListener('message', message);
  await send('Runtime.enable');
  await send('Log.enable');
  await send('Page.enable');
  await send('Emulation.setDeviceMetricsOverride', { width: VIEW[0], height: VIEW[1], deviceScaleFactor: 1, mobile: false });
  await send('Page.navigate', { url: PAGE });
  for (let i = 0, last = ''; i < 2400 && status !== 'CLICK TO BEGIN'; i++) {
    status = await evaluate("document.getElementById('status') && document.getElementById('status').textContent");
    if (status !== last) {
      note('status: ' + status);
      last = status;
    }
    await sleep(50);
  }
  if (status !== 'CLICK TO BEGIN') {
    throw new Error('never ready: ' + status);
  }
  await evaluate("document.getElementById('cover').click()");
  note('begun');
  for (let i = 0; i < 1200 && state !== 'running'; i++) {
    state = await evaluate('window.Module && Module.eryxState');
    await sleep(50);
  }
  if (state !== 'running') {
    throw new Error('never ran');
  }
  note('running');
  for (const s of steps) {
    const at = s.indexOf(':');
    const op = s.slice(0, at);
    const arg = s.slice(at + 1);

    if (op === 'key') {
      await key(arg === 'space' ? ' ' : arg);
    } else if (op === 'hold') {
      const [k, ms] = arg.split(':');
      await key(k, Number(ms));
    } else if (op === 'wait') {
      await sleep(Number(arg));
    } else if (op === 'shot') {
      await shot(arg);
    } else if (op === 'page') {
      const p = await send('Page.captureScreenshot', { format: 'png' });
      fs.writeFileSync(path.join(out, arg + '.png'), Buffer.from(p.result.data, 'base64'));
      note('page ' + arg);
    } else if (op === 'fps') {
      await fps(Number(arg));
    } else if (op === 'eval') {
      note('eval ' + arg + ' = ' + JSON.stringify(await evaluate(arg)));
    } else {
      note('unknown step ' + s);
    }
  }
}

try {
  await main();
} catch (e) {
  note('DRIVER ERROR ' + e.stack);
} finally {
  fs.writeFileSync(path.join(out, 'log.txt'), log.join('\n') + '\n');
  try {
    ws && ws.close();
  } catch (e) {
    // already closed
  }
  proc.kill();
  await sleep(500);
  try {
    fs.rmSync(prof, { recursive: true, force: true });
  } catch (e) {
    // the browser may still hold a file; the OS temp folder takes it
  }
}
process.exit(0);
