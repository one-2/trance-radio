// SPDX-License-Identifier: GPL-3.0-or-later
// Loads the built page in headless Chromium over the DevTools protocol: it plays muted; presses MUTE and listens.
// No packages: Node 22, python3 for the server, the runner's browser.
// Then tracker.html: its screen moves, takes no input and plays.
//   CHROMIUM_BIN=... node web/smoke.mjs <site dir> <screenshot file> [<tracker screenshot file>]
import { spawn } from 'node:child_process';
import { mkdtempSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';

const [site, shot, trackerShot] = process.argv.slice(2).map((p) => resolve(p));
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const children = [
  spawn('python3', ['-I', '-m', 'http.server', '8000', '--bind', '127.0.0.1', '--directory', site], { stdio: 'ignore' }),
  spawn(process.env.CHROMIUM_BIN || 'chromium', [
    '--headless=new', '--no-sandbox', '--remote-debugging-port=9222', '--no-first-run',
    // Firefox lets muted <audio> start by itself, and this makes Chromium do so. A refusal is tested below.
    '--autoplay-policy=no-user-gesture-required',
    `--user-data-dir=${mkdtempSync(join(tmpdir(), 'radio-chrome-'))}`, 'about:blank',
  ], { stdio: 'inherit' }),
];

const errors = [];
const pending = new Map();
let ws, nextId = 1;
function send(method, params = {}) {
  const id = nextId++;
  ws.send(JSON.stringify({ id, method, params }));
  return new Promise((res, rej) => {
    const timer = setTimeout(() => rej(new Error(`${method}: no answer in 30 s`)), 30000);
    pending.set(id, { res, rej, timer });
  });
}
async function evaluate(expression) {
  const r = await send('Runtime.evaluate', { expression, returnByValue: true });
  if (r.exceptionDetails) throw new Error(`evaluate ${expression}: ${r.exceptionDetails.text}`);
  return r.result.value;
}
// A real click: the browser counts it as the user's. The page lays itself out again after a size change, so the
// click waits until the button stays where it is.
async function click(id) {
  const where = () => evaluate(`(() => { const b = document.getElementById('${id}'); b.scrollIntoView({ block: 'nearest' });
    const r = b.getBoundingClientRect();
    return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; })()`);
  let at, next = await where();
  do {
    at = next;
    await sleep(250);
    next = await where();
  } while (next.x !== at.x || next.y !== at.y);
  await send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...at });
  await send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...at });
}
async function press(key) {
  await send('Input.dispatchKeyEvent', { type: 'keyDown', key, text: key === ' ' || /^\d$/.test(key) ? key : undefined });
  await send('Input.dispatchKeyEvent', { type: 'keyUp', key });
}
// A phone held upright and desktop windows: no scrolling, buttons of 44 px or more, the monkey's feet on the unit,
// and each button on top at its middle (the knob too).
async function fits(width, height) {
  await send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: 1, mobile: false });
  await until(`fits ${width}x${height}`, `(() => {
    const d = document.documentElement, unit = document.getElementById('unit').getBoundingClientRect();
    const monkey = document.getElementById('monkey').getBoundingClientRect();
    return innerWidth === ${width} && d.scrollWidth <= ${width} && d.scrollHeight <= ${height} &&
      [...document.querySelectorAll('button')].every((b) => {
        const r = b.getBoundingClientRect();
        return r.width >= 43.9 && r.height >= 43.9 && r.left >= 0 && r.right <= ${width} && r.bottom <= ${height} &&
          document.elementFromPoint(r.x + r.width / 2, r.y + r.height / 2) === b;
      }) && monkey.top >= 0 && Math.abs(monkey.top + monkey.height * 496.5 / 512 - unit.top) < 2; })()`, 5000);
}
async function until(what, expression, ms = 60000) {
  const end = Date.now() + ms;
  while (Date.now() < end) {
    const failed = await evaluate('window.radioError || null').catch(() => null);
    if (failed || errors.length) throw new Error(`page error while waiting for ${what}: ${failed || errors[0]}`);
    if (await evaluate(expression).catch(() => false)) return console.log(`ok: ${what}`);
    await sleep(250);
  }
  throw new Error(`timed out: ${what}`);
}

// A hidden page is faked: it must keep far ahead, and play on while its main thread does nothing.
const see = (state) => evaluate(`Object.defineProperty(document, 'visibilityState',
  { configurable: true, get: () => '${state}' }); document.dispatchEvent(new Event('visibilitychange'))`);
const status = `document.getElementById('status').textContent`;
async function background(page) {
  await see('hidden');
  await until(`${page}: 10 s scheduled while hidden`, `window.radioAhead > 10`);
  const pictures = await evaluate('window.radioPictures || 0');
  const gaps = await evaluate('window.radioGaps');
  const time = await evaluate('window.radioContext.currentTime');
  await evaluate(`(() => { const end = Date.now() + 5000; while (Date.now() < end); })()`);
  await sleep(500);
  await evaluate('window.radioPeak = 0');
  await until(`${page}: audio goes on after a 5 s block`,
    `window.radioContext.currentTime > ${time + 4} && window.radioPeak > 0.01`);
  if (await evaluate('window.radioGaps') !== gaps) throw new Error(`${page}: the audio ran out while hidden`);
  if (await evaluate('window.radioPictures || 0') !== pictures) throw new Error(`${page}: drew while hidden`);
  await see('visible');
  await sleep(1000);                   // the report comes a moment after the page is back
  if (/Hidden/.test(await evaluate(status))) throw new Error(`${page}: reports a fault: ${await evaluate(status)}`);
}

try {
  let target;
  for (let n = 0; n < 100 && !target; n++) {
    await sleep(200);
    try {
      target = (await (await fetch('http://127.0.0.1:9222/json/list')).json()).find((t) => t.type === 'page');
    } catch { /* not listening yet */ }
  }
  if (!target) throw new Error('Chromium did not start');
  ws = new WebSocket(target.webSocketDebuggerUrl);
  await new Promise((res, rej) => { ws.onopen = res; ws.onerror = rej; });
  ws.onmessage = (m) => {
    const msg = JSON.parse(m.data);
    if (msg.id) {
      const p = pending.get(msg.id);
      if (!p) return;
      pending.delete(msg.id);
      clearTimeout(p.timer);
      if (msg.error) p.rej(new Error(msg.error.message));
      else p.res(msg.result);
    } else if (msg.method === 'Runtime.exceptionThrown') {
      errors.push(msg.params.exceptionDetails.exception?.description ?? msg.params.exceptionDetails.text);
    }
  };
  await send('Runtime.enable');
  await send('Page.enable');
  await send('Page.navigate', { url: 'http://127.0.0.1:8000/?seed=7' });
  await until('the page title', `document.title === 'Headgun'`);
  await until('the six presets', `document.querySelectorAll('.preset:not(:disabled)').length === 6`);
  await until('the monkey, arms open', `document.getElementById('arm-left')?.getAttribute('transform') === 'translate(-9 -2)' &&
    document.getElementById('arm-right')?.getAttribute('transform') === 'translate(9 -2)' && window.radioOpening === 1`);
  await until('the head unit, before any input', `window.radioPictures > 5`);
  for (const [w, h] of [[360, 640], [320, 568], [1280, 720], [800, 600]]) await fits(w, h);
  await send('Emulation.clearDeviceMetricsOverride');
  // No press so far: the radio plays, muted.
  await until('muted playing without a press', `window.radioElement && !window.radioElement.paused &&
    window.radioElement.muted && window.radioElement.currentTime > 1 && window.radioOpening === 1 &&
    window.radioHeard === 0 && /^Muted\\. Press MUTE/.test(${status})`);
  await click('mute');
  await until('unmuted', `!window.radioElement.muted && document.getElementById('mute').getAttribute('aria-pressed') === 'false'`);
  await until('the audio context to run', `window.radioContext?.state === 'running'`);
  await until('sound', `window.radioPeak > 0.01`);
  // The audio comes from the <audio> element that MediaSource feeds, and it plays.
  await until('the element to play the stream', `window.radioRoute === 'stream' && window.radioElement.currentTime > 1 &&
    !window.radioElement.paused && !window.radioElement.error`);
  await until('the state on the page', `document.getElementById('bpm').textContent >= 130 &&
    document.getElementById('seed').textContent === '7' && document.getElementById('key').textContent !== '-' &&
    /^(intro|build|drop|breakdown) [0-9]+\\/[0-9]+, bar [1-8]\\/8$/.test(document.getElementById('section').textContent)`);
  await until('the cymbals to meet', `window.radioOpening < 0.3`);
  await until('the cymbals to part', `window.radioOpening > 0.8`);
  const firstBar = await evaluate(`document.getElementById('section').textContent`);
  await until('the next bar', `document.getElementById('section').textContent !== ${JSON.stringify(firstBar)}`, 20000);
  await until('the analyzer to get the audio', `window.radioHeard > 0.01`);
  // Switch while playing: the new station starts at once, and the sound goes on.
  await click('preset2');
  const clicked = Date.now();
  await until('the element to be at the new station',
    `!window.radioElement.seeking && window.radioElement.currentTime > window.radioJumpTo`, 5000);
  // until() looks each 250 ms, and the click waits for its answer: 1.5 s here is under 1 s on the page.
  if (Date.now() - clicked > 1500) throw new Error(`the station change took ${Date.now() - clicked} ms`);
  await until('the new station', `document.getElementById('playing').textContent === 'Harthouse'`, 5000);
  await evaluate('window.radioPeak = 0');
  await until('sound after the switch', `window.radioPeak > 0.01`);
  await press('3');
  await until('key 3', `document.getElementById('playing').textContent === 'Logic'`, 5000);
  await press('ArrowLeft');
  await until('left arrow', `document.getElementById('playing').textContent === 'Harthouse'`, 5000);
  await click('next');
  await until('the next button', `document.getElementById('playing').textContent === 'Logic'`, 5000);
  await click('disp');
  await until('the next display mode', `window.radioMode === 1`, 2000);
  await click('face');                    // the display takes no input
  if (await evaluate('window.radioContext.state') !== 'running') throw new Error('input on the display stopped the audio');
  // Banks of six: BAND and b change what the keys pick, and the link follows the station tuned.
  const label = (id) => `document.getElementById('${id}').getAttribute('aria-label')`;
  const original = `document.getElementById('originals')`;
  await until('the link of bank 1', `${original}.href.startsWith('https://') && ${original}.textContent.includes('Logic')`);
  await click('band');
  await until('bank 2 on the keys', `${label('preset1')} === 'Station 7: Kraftwerk'`, 2000);
  await until('BAND leaves the station', `document.getElementById('playing').textContent === 'Logic'`, 2000);
  await press('1');
  await until('key 1 of bank 2', `document.getElementById('playing').textContent === 'Kraftwerk'`, 5000);
  await until('the link of the new station', `${original}.href.startsWith('https://') &&
    ${original}.textContent.includes('Kraftwerk') && ${original}.textContent.includes('not this station')`, 2000);
  await press('b');
  await until('b: bank 3, no sixth station', `${label('preset1')} === 'Station 13: Torsten Fenslau' &&
    document.getElementById('preset6').disabled`, 2000);
  await press('5');
  await until('the last station and its link', `document.getElementById('playing').textContent === 'Capricorn' &&
    ${original}.href.startsWith('https://') && ${original}.textContent.includes('Capricorn')`, 5000);
  await click('next');
  await until('next wraps to the first station, and its bank', `document.getElementById('playing').textContent === 'Eye Q' &&
    ${label('preset1')} === 'Station 1: Eye Q'`, 5000);
  await click('prev');
  await until('previous wraps to the last', `document.getElementById('playing').textContent === 'Capricorn'`, 5000);
  await click('next');
  // Space on a focused button toggles once.
  await evaluate(`document.getElementById('disp').focus()`);
  await press(' ');
  await until('space mutes: arms open, bars flat, still running', `window.radioElement.muted && window.radioMode === 1 &&
    window.radioOpening === 1 && window.radioHeard === 0 && window.radioContext.state === 'running'`, 5000);
  // The banks work on a muted radio too, and leave it muted.
  await press('b');
  await until('b while muted: bank 2, still muted',
    `${label('preset1')} === 'Station 7: Kraftwerk' && window.radioElement.muted`, 2000);
  const muted = await evaluate('window.radioContext.currentTime');
  await until('the clock to go on while muted', `window.radioContext.currentTime > ${muted} + 2`, 10000);
  await background('the muted radio page');
  await press(' ');
  await until('space unmutes', `!window.radioElement.muted && window.radioHeard > 0.01 && window.radioMode === 1`, 5000);
  writeFileSync(shot, Buffer.from((await send('Page.captureScreenshot', { format: 'png' })).data, 'base64'));
  await background('the radio page');
  // The system pauses the element of a hidden page: the status line says so on return.
  await see('hidden');
  await evaluate('window.radioElement.pause()');
  await sleep(500);
  await see('visible');
  await until('the report of the pause', `/^Hidden \\d+ s \\(stream\\): .*element paused/.test(${status})`, 5000);
  await until('playing again by itself', `window.radioContext.state === 'running'`, 5000);
  await click('mute');
  await until('mute clears the report', `window.radioElement.muted && !/Hidden/.test(${status})`, 5000);

  // The old route, for comparison.
  await send('Page.navigate', { url: 'http://127.0.0.1:8000/?seed=7&route=live' });
  await until('the presets on the old route', `document.querySelectorAll('.preset:not(:disabled)').length === 6`);
  await click('mute');
  await until('sound on the old route',
    `window.radioRoute === 'live' && window.radioContext.state === 'running' && window.radioPeak > 0.01`);

  // A stream that breaks while it plays: a new one takes over, then the live output. The keys go on working.
  await send('Page.navigate', { url: 'http://127.0.0.1:8000/?seed=7' });
  await until('the presets before a break', `document.querySelectorAll('.preset:not(:disabled)').length === 6`);
  await click('mute');
  await until('sound before a break', `window.radioRoute === 'stream' && window.radioElement.currentTime > 1 &&
    window.radioHeard > 0.01`);
  await evaluate(`window.broken = window.radioElement; window.broken.dispatchEvent(new Event('error'))`);
  await until('a new stream after a break', `window.radioElement !== window.broken && window.radioRoute === 'stream' &&
    window.radioElement.currentTime > 1 && !window.radioElement.paused && !window.radioElement.muted &&
    /^Audio restarted after/.test(${status})`, 10000);
  await click('preset2');
  await until('the keys after a break', `document.getElementById('playing').textContent === 'Harthouse'`, 5000);
  await evaluate(`window.radioElement.dispatchEvent(new Event('error'))`);
  await until('the live output after a second break', `window.radioRoute === 'live' &&
    window.radioContext.state === 'running' && window.radioAhead > 0.5 && window.radioHeard > 0.01`, 10000);
  await click('preset1');
  await until('the keys on the live output', `document.getElementById('playing').textContent === 'Eye Q'`, 5000);

  // A browser that says it has the stream and then refuses it: the page plays on the old route.
  const { identifier } = await send('Page.addScriptToEvaluateOnNewDocument', { source:
    `MediaSource.prototype.addSourceBuffer = () => { throw new DOMException('refused', 'NotSupportedError'); };` });
  await send('Page.navigate', { url: 'http://127.0.0.1:8000/?seed=7' });
  await until('the presets without a stream', `document.querySelectorAll('.preset:not(:disabled)').length === 6`);
  await click('mute');
  await until('sound when the stream is refused',
    `window.radioRoute === 'live' && window.radioContext.state === 'running' && window.radioPeak > 0.01 &&
     window.radioAhead > 0.5 && document.getElementById('mute').getAttribute('aria-pressed') === 'false'`);
  await send('Page.removeScriptToEvaluateOnNewDocument', { identifier });

  // A browser that refuses even muted audio before a press: the first press on MUTE starts it and unmutes.
  const refusal = await send('Page.addScriptToEvaluateOnNewDocument', { source: `{ const play = HTMLMediaElement.prototype.play;
    HTMLMediaElement.prototype.play = function () { return navigator.userActivation.hasBeenActive ? play.call(this)
      : Promise.reject(new DOMException('refused', 'NotAllowedError')); }; }` });
  await send('Page.navigate', { url: 'http://127.0.0.1:8000/?seed=7' });
  await until('the presets when refused', `document.querySelectorAll('.preset:not(:disabled)').length === 6`);
  await until('muted and waiting', `window.radioElement.paused && window.radioElement.muted &&
    window.radioElement.readyState > 2 && /^Muted/.test(${status})`);
  await click('mute');
  await until('one press starts and unmutes', `!window.radioElement.paused && !window.radioElement.muted &&
    window.radioElement.currentTime > 1 && window.radioHeard > 0.01`);
  await send('Page.removeScriptToEvaluateOnNewDocument', { identifier: refusal.identifier });

  await send('Page.navigate', { url: 'http://127.0.0.1:8000/tracker.html?seed=7' });
  await until('the tracker screen, before any input', `window.radioPictures > 5`);
  const picture = `document.getElementById('screen').toDataURL()`;
  await evaluate(`window.first = ${picture}`);
  await until('the screen to move', `${picture} !== window.first`);
  await until('the monkey on the tracker page', `!!document.getElementById('arm-left')`);
  // A click and keys on the screen change nothing: no audio state, no error, and the screen goes on.
  const before = await evaluate('window.radioContext.state');
  const middle = await evaluate(`(() => { const r = document.getElementById('screen').getBoundingClientRect();
    return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; })()`);
  await send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...middle });
  await send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...middle });
  for (const key of [' ', 'Enter', 'ArrowDown']) {
    await send('Input.dispatchKeyEvent', { type: 'keyDown', key });
    await send('Input.dispatchKeyEvent', { type: 'keyUp', key });
  }
  await sleep(500);
  if (await evaluate('window.radioContext.state') !== before) throw new Error('input on the screen changed the audio');
  await evaluate(`window.first = ${picture}`);
  await until('the screen to go on after input', `${picture} !== window.first`);
  if (await evaluate(`!document.getElementById('sound').hidden`)) {
    const button = await evaluate(`(() => { const b = document.getElementById('sound'); b.scrollIntoView({ block: 'center' });
      const r = b.getBoundingClientRect();
      return { x: r.x + r.width / 2, y: r.y + r.height / 2 }; })()`);
    await send('Input.dispatchMouseEvent', { type: 'mousePressed', button: 'left', clickCount: 1, ...button });
    await send('Input.dispatchMouseEvent', { type: 'mouseReleased', button: 'left', clickCount: 1, ...button });
  }
  await until('the tracker page to play, the button gone',
    `window.radioContext.state === 'running' && window.radioPeak > 0.01 && document.getElementById('sound').hidden`);
  await until('the cymbals to meet on the tracker page', `window.radioOpening < 0.3`);
  await until('the cymbals to part on the tracker page', `window.radioOpening > 0.8`);
  if (trackerShot) {
    writeFileSync(trackerShot, Buffer.from((await send('Page.captureScreenshot', { format: 'png' })).data, 'base64'));
  }
  await background('the tracker page');
} catch (e) {
  console.error(`FAIL: ${e.message}`);
  for (const err of errors) console.error(`page error: ${err}`);
  process.exitCode = 1;
} finally {
  ws?.close();
  for (const c of children) c.kill();
}
