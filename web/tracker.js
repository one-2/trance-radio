// SPDX-License-Identifier: GPL-3.0-or-later
// The read-only tracker page. The worker generates, renders and draws; the page plays the audio and shows
// each picture when its sound is heard. A browser may hold the audio until a click: until then the page
// takes the buffers by the clock, so the screen moves at once.
const FRAMES = 4096, RATE = 48000;
const AHEAD = 8;                       // buffers in hand: 0.68 s
const canvas = document.getElementById('screen').getContext('2d');
const button = document.getElementById('sound');
const ring = [];                       // { audio, screens }, oldest first
const due = [];                        // { time, picture } on the audio context's clock
let pending = 0, ready = false, silentFrom = null, silentTaken = 0;
window.radioPeak = 0;
window.radioError = null;
window.radioPictures = 0;              // pictures shown, for web/smoke.mjs

const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; document.getElementById('status').textContent = `Error: ${what}`; };
loadMonkey(document.getElementById('monkey'), fail);
worker.onerror = (e) => fail(e.message);
const ask = () => {
  while (ready && ring.length + pending < AHEAD) { pending++; worker.postMessage({ type: 'render' }); }
};
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type === 'profiles') {
    const query = new URLSearchParams(location.search);
    const asked = Number(query.get('seed'));
    const seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
    const profile = Math.max(data.names.indexOf(query.get('profile')), 0);
    return worker.postMessage({ type: 'start', seed, profile, screen: true });
  }
  if (data.type === 'ready') ready = true;
  else { pending--; ring.push(data); }
  ask();
};

const show = (picture) => {
  canvas.putImageData(new ImageData(picture, 640, 480), 0, 0);
  window.radioPictures++;
};

const context = new AudioContext({ sampleRate: RATE });
const node = context.createScriptProcessor(FRAMES, 0, 2);
node.onaudioprocess = (e) => {
  const left = e.outputBuffer.getChannelData(0), right = e.outputBuffer.getChannelData(1);
  const next = ring.shift();
  if (!next) { left.fill(0); right.fill(0); return; }
  for (let i = 0; i < FRAMES; i++) {
    left[i] = next.audio[i * 2];
    right[i] = next.audio[i * 2 + 1];
    const a = Math.abs(left[i]);
    if (a > window.radioPeak) window.radioPeak = a;
  }
  for (const frame of next.beats) beats.push({ time: e.playbackTime + frame / RATE, bpm: next.state.bpm });
  // Each picture shows the song at the end of its part of the buffer.
  next.screens.forEach((picture, i) => {
    due.push({ time: e.playbackTime + ((i + 1) * FRAMES) / next.screens.length / RATE, picture });
  });
  due.splice(0, due.length - 2 * AHEAD);   // a page that is not painted keeps no backlog
  ask();
};
node.connect(context.destination);
window.radioNode = node;               // keeps it from being collected
window.radioContext = context;

// The pictures follow what is heard now, not what is rendered.
function paint() {
  const stamp = context.getOutputTimestamp?.();
  const heard = stamp?.contextTime > 0
    ? stamp.contextTime + (performance.now() - stamp.performanceTime) / 1000
    : context.currentTime - (context.outputLatency || 0);
  let picture = null;
  while (due.length && due[0].time <= heard) picture = due.shift().picture;
  if (picture) show(picture);
  pose(context.state === 'running' ? opening(heard) : 1);
  requestAnimationFrame(paint);
}
paint();

// No sound yet: drop buffers at the speed they would play.
setInterval(() => {
  if (context.state === 'running' || !ring.length) { silentFrom = null; return; }
  if (silentFrom === null) { silentFrom = performance.now(); silentTaken = 0; due.length = 0; }
  const owed = Math.floor(((performance.now() - silentFrom) / 1000) * RATE / FRAMES) - silentTaken;
  let last = null;
  for (let i = 0; i < owed && ring.length; i++) last = ring.shift();
  silentTaken += Math.max(owed, 0);   // buffers that were not there in time are not made up
  if (last) show(last.screens[last.screens.length - 1]);
  ask();
}, 40);

const offer = () => { button.hidden = context.state === 'running'; };
context.onstatechange = offer;
button.onclick = () => context.resume();
context.resume();                      // starts at once where the browser allows it
offer();
