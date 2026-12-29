// SPDX-License-Identifier: GPL-3.0-or-later
// The page only copies audio: the worker generates and renders it. ScriptProcessor, not AudioWorklet:
// it also works over plain HTTP, and there is one path to test.
const $ = (id) => document.getElementById(id);
const FRAMES = 4096;
const AHEAD = 8;                       // buffers in hand: 0.68 s
const ring = Array.from({ length: AHEAD }, () => new Float32Array(FRAMES * 2));
let head = 0, filled = 0, pending = 0;
window.radioPeak = 0;
window.radioError = null;

$('start').onclick = () => {
  $('start').disabled = true;
  const asked = Number(new URLSearchParams(location.search).get('seed'));
  const seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
  $('seed').textContent = seed;
  $('status').textContent = 'Loading…';

  const context = new AudioContext({ sampleRate: 48000 });
  const worker = new Worker('worker.js');
  const fail = (what) => { window.radioError = what; $('status').textContent = `Error: ${what}`; };
  worker.onerror = (e) => fail(e.message);
  const ask = () => {
    while (filled + pending < AHEAD) { pending++; worker.postMessage({ type: 'render' }); }
  };
  worker.onmessage = ({ data }) => {
    if (data.type === 'error') return fail(data.message);
    if (data.type === 'ready') return ask();
    pending--;
    ring[(head + filled) % AHEAD].set(data.audio);
    filled++;
    const s = data.state;
    $('section').textContent = `${s.section} ${s.unit_in_section}/${s.section_units}, bar ${s.bar}/8`;
    $('bpm').textContent = s.bpm;
    $('key').textContent = s.key;
    $('status').textContent = 'Playing';
  };
  const node = context.createScriptProcessor(FRAMES, 0, 2);
  node.onaudioprocess = (e) => {
    const left = e.outputBuffer.getChannelData(0), right = e.outputBuffer.getChannelData(1);
    if (!filled) { left.fill(0); right.fill(0); return; }
    const from = ring[head];
    for (let i = 0; i < FRAMES; i++) {
      left[i] = from[i * 2];
      right[i] = from[i * 2 + 1];
      const a = Math.abs(left[i]);
      if (a > window.radioPeak) window.radioPeak = a;
    }
    head = (head + 1) % AHEAD;
    filled--;
    ask();
  };
  node.connect(context.destination);
  window.radioNode = node;             // keeps it from being collected
  window.radioContext = context;
  context.resume();
  worker.postMessage({ type: 'start', seed });
};
