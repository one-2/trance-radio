// SPDX-License-Identifier: GPL-3.0-or-later
// The page only copies audio: the worker generates and renders it. ScriptProcessor, not AudioWorklet:
// it also works over plain HTTP, and there is one path to test.
const $ = (id) => document.getElementById(id);
const FRAMES = 4096;
const AHEAD = 8;                       // buffers in hand: 0.68 s
const ring = Array.from({ length: AHEAD }, () => new Float32Array(FRAMES * 2));
const ringBeats = Array.from({ length: AHEAD }, () => ({ at: [], bpm: 0 }));
const beats = [];                      // { time, bpm } on the audio context's clock, oldest first
let titles = {};
let head = 0, filled = 0, pending = 0;
window.radioPeak = 0;
window.radioError = null;
window.radioOpening = 1;               // 0 = the cymbals meet, 1 = open

// art/monkey.svg; its head comment says how the arms turn.
const pose = (opening) => {
  window.radioOpening = opening;
  $('arm-left')?.setAttribute('transform', `rotate(${-32 * opening} 150 372)`);
  $('arm-right')?.setAttribute('transform', `rotate(${32 * opening} 362 372)`);
};
fetch('monkey.svg').then((r) => (r.ok ? r.text() : Promise.reject(new Error(r.status)))).then((svg) => {
  $('monkey').innerHTML = svg.slice(svg.indexOf('<svg'));
  pose(window.radioOpening);
}).catch((e) => fail(`monkey.svg: ${e.message}`));

// As radio::BeatClock::opening (src/core/beat.h), in seconds: the cymbals meet on each beat.
const opening = (heard) => {
  while (beats.length > 1 && beats[1].time <= heard) beats.shift();
  if (!beats.length || beats[0].time > heard) return 1;
  const period = beats.length > 1 ? beats[1].time - beats[0].time : 60 / beats[0].bpm;
  const phase = (heard - beats[0].time) / period;
  return phase < 1 ? Math.sin(Math.PI * phase) : 0;
};

// The worker loads at once, so that the list of profiles is there before Start.
const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; $('status').textContent = `Error: ${what}`; };
worker.onerror = (e) => fail(e.message);
let onAudio = () => {};
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type !== 'profiles') return onAudio(data);
  const list = $('profile');
  data.names.forEach((name, i) => { list.add(new Option(data.titles[i], i)); titles[name] = data.titles[i]; });
  const asked = data.names.indexOf(new URLSearchParams(location.search).get('profile'));
  list.value = Math.max(asked, 0);
  list.disabled = false;
};
let context = null, playing = false, frame = 0;
$('profile').onchange = () => {
  if (context) worker.postMessage({ type: 'profile', profile: Number($('profile').value) });
};

// Stop pauses the audio; Play goes on from there.
function toggle() {
  playing = !playing;
  $('start').textContent = playing ? 'Stop' : 'Play';
  if (!context) return begin();
  if (playing) context.resume(); else context.suspend();
  cancelAnimationFrame(frame);
  clap();
  $('status').textContent = playing ? 'Playing' : 'Stopped';
}
$('start').onclick = toggle;
$('monkey').onclick = toggle;
$('monkey').onkeydown = (e) => {
  if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); toggle(); }
};

// The clap follows what is heard now, not what is rendered.
function clap() {
  if (!playing) return pose(1);
  const stamp = context.getOutputTimestamp?.();
  const heard = stamp?.contextTime > 0
    ? stamp.contextTime + (performance.now() - stamp.performanceTime) / 1000
    : context.currentTime - (context.outputLatency || 0);
  pose(opening(heard));
  frame = requestAnimationFrame(clap);
}

function begin() {
  const asked = Number(new URLSearchParams(location.search).get('seed'));
  const seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
  $('seed').textContent = seed;
  $('status').textContent = 'Loading…';

  context = new AudioContext({ sampleRate: 48000 });
  const ask = () => {
    while (filled + pending < AHEAD) { pending++; worker.postMessage({ type: 'render' }); }
  };
  onAudio = (data) => {
    if (data.type === 'ready') return ask();
    pending--;
    ring[(head + filled) % AHEAD].set(data.audio);
    ringBeats[(head + filled) % AHEAD] = { at: data.beats, bpm: data.state.bpm };
    filled++;
    const s = data.state;
    $('playing').textContent = titles[s.profile] ?? s.profile;
    $('section').textContent = `${s.section} ${s.unit_in_section}/${s.section_units}, bar ${s.bar}/8`;
    $('bpm').textContent = s.bpm;
    $('key').textContent = s.key;
    $('status').textContent = playing ? 'Playing' : 'Stopped';
  };
  const node = context.createScriptProcessor(FRAMES, 0, 2);
  node.onaudioprocess = (e) => {
    const left = e.outputBuffer.getChannelData(0), right = e.outputBuffer.getChannelData(1);
    if (!filled) { left.fill(0); right.fill(0); return; }
    const from = ring[head];
    const { at, bpm } = ringBeats[head];
    for (const frame of at) beats.push({ time: e.playbackTime + frame / 48000, bpm });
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
  // An empty list (not loaded yet) means the default.
  worker.postMessage({ type: 'start', seed, profile: Number($('profile').value) || 0 });
  clap();
}
