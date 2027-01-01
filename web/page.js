// SPDX-License-Identifier: GPL-3.0-or-later
// The head unit page. The worker generates and renders the music (player.js plays it). face.wasm draws the
// unit here, from the state and the audio that are heard now, so a button shows at once.
const $ = (id) => document.getElementById(id);
// In face::Button's order (src/face/headunit.h).
const buttons = ['prev', 'start', 'next', 'disp', 'preset1', 'preset2', 'preset3', 'preset4', 'preset5', 'preset6']
  .map($);
const PREV = 0, PLAY = 1, NEXT = 2, DISP = 3, PRESET1 = 4, STATIONS = 6, MODES = 3, SAMPLES = 2048;
// Smallest button side in picture pixels, and the monkey's size, upright and wide.
const BUTTON = 52, MONKEY = { tall: 180, wide: 200 }, FEET = 496.5 / 512;   // art/monkey.svg: the soles

let names = [], titles = [];
let station = 0, mode = 0, playing = false, seed = 0;
let player = null, state = null;       // state: the newest that is heard, of the station chosen
let report = '';                       // what went wrong while hidden, until the next button
const loaded = Date.now();             // every station has played since now
let face = null, size = null, wide = false, held = 0;
const samples = new Float32Array(SAMPLES);
const canvas = $('face').getContext('2d');
window.radioError = null;
window.radioPictures = 0;              // pictures shown, and these two for web/smoke.mjs
window.radioHeard = 0;                 // the peak of the audio in the last picture
window.radioMode = 0;

loadMonkey($('monkey'), (what) => fail(what));

// The worker loads at once, so that the list of stations is there before Play.
const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; $('status').textContent = `Error: ${what}`; };
worker.onerror = (e) => fail(e.message);
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type !== 'profiles') return player.message(data);
  ({ names, titles } = data);
  titles.forEach((title, i) => buttons[PRESET1 + i]?.setAttribute('aria-label', `Station ${i + 1}: ${title}`));
  for (const b of buttons) b.disabled = false;
  tune(Math.max(names.indexOf(new URLSearchParams(location.search).get('profile')), 0));
};

// Another station, at once. While stopped it is only chosen.
function tune(to) {
  if (to === station) return;
  report = '';
  station = to;
  state = null;
  player?.tune(station);
}

// Stop pauses the audio; Play goes on from there.
function toggle() {
  report = '';
  playing = !playing;
  buttons[PLAY].setAttribute('aria-label', playing ? 'Stop' : 'Play');
  if (!player) return begin();
  if (playing) player.resume(); else { player.pause(); pose(1); }
  status();
}

// Late buffers are shown only when there are some: a click without them has another cause.
function status() {
  const late = window.radioGaps ? ` Late buffers: ${window.radioGaps}` : '';
  $('status').textContent = report || (playing ? 'Playing' : 'Stopped') + late;
}

function begin() {
  const asked = Number(new URLSearchParams(location.search).get('seed'));
  seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
  $('seed').textContent = seed;
  $('status').textContent = 'Loading…';

  player = createPlayer(worker, {
    keep: true,
    onPlay: () => { if (!playing) toggle(); },
    onPause: () => { if (playing) toggle(); },
    onReport: (line) => { if (line) { report = line; status(); } },
    onError: (what) => { report = `Audio error: ${what}`; status(); },
  });
  player.resume();
  worker.postMessage({ type: 'start', seed, loaded, profile: station });
}

buttons[PLAY].onclick = toggle;
buttons[PREV].onclick = () => tune((station + STATIONS - 1) % STATIONS);
buttons[NEXT].onclick = () => tune((station + 1) % STATIONS);
buttons[DISP].onclick = () => { mode = (mode + 1) % MODES; window.radioMode = mode; };
for (let i = 0; i < STATIONS; i++) buttons[PRESET1 + i].onclick = () => tune(i);

// A button that is held looks pressed.
buttons.forEach((b, i) => {
  b.addEventListener('pointerdown', () => { held |= 1 << i; });
  for (const end of ['pointerup', 'pointercancel', 'pointerleave']) {
    b.addEventListener(end, () => { held &= ~(1 << i); });
  }
});

document.addEventListener('keydown', (e) => {
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  const at = /^[1-6]$/.test(e.key) ? PRESET1 + Number(e.key) - 1
    : { ' ': PLAY, ArrowLeft: PREV, ArrowRight: NEXT }[e.key];
  if (at === undefined) return;
  e.preventDefault();                  // space must not also press the focused button
  if (e.repeat || buttons[at].disabled) return;
  buttons[at].click();
  held |= 1 << at;
  setTimeout(() => { held &= ~(1 << at); }, 120);
});
document.addEventListener('keyup', (e) => { if (e.key === ' ') e.preventDefault(); });

// The largest unit that fits with the monkey on it and the lines below, and the buttons at 44 px or more.
function fit() {
  if (!face) return;
  wide = innerWidth > innerHeight && innerWidth >= 640 * 44 / BUTTON;
  const at = face._face_layout(wide ? 1 : 0) >> 2;
  const [width, height, ...rects] = face.HEAP32.subarray(at, at + 2 + 4 * buttons.length);
  size = { width, height };
  $('face').width = width;
  $('face').height = height;

  const across = document.documentElement.clientWidth / width;
  const down = innerHeight - document.querySelector('footer').offsetHeight - 2;
  const monkey = wide ? MONKEY.wide : MONKEY.tall;
  let scale = Math.min(across, down / (height + monkey * FEET), 2);
  scale = Math.max(scale, Math.min(44 / BUTTON, across));   // then the monkey gets smaller
  const side = Math.max(48, Math.min(monkey * scale, (down - height * scale) / FEET));

  $('radio').style.width = `${width * scale}px`;
  $('unit').style.height = `${height * scale}px`;
  Object.assign($('monkey').style, { width: `${side}px`, height: `${side}px`, marginBottom: `${side * (FEET - 1)}px` });
  buttons.forEach((b, i) => {
    const [x, y, w, h] = rects.slice(i * 4, i * 4 + 4);
    Object.assign(b.style, { left: `${(x / width) * 100}%`, top: `${(y / height) * 100}%`,
      width: `${(w / width) * 100}%`, height: `${(h / height) * 100}%` });
  });
}
addEventListener('resize', fit);

function show(s) {
  if (s.profile !== names[station]) return;
  state = s;
  $('playing').textContent = titles[station];
  $('section').textContent = `${s.section} ${s.unit_in_section}/${s.section_units}, bar ${s.bar}/8`;
  $('bpm').textContent = s.bpm;
  $('key').textContent = s.key;
  status();
}

// The clap, the text and the picture follow what is heard now, not what is rendered.
function frame(now) {
  requestAnimationFrame(frame);
  const hidden = document.visibilityState === 'hidden';
  let open = 1;
  samples.fill(0);
  if (playing && player) {
    const heard = player.heard();
    const { state: s } = player.take(heard);
    if (s) show(s);
    open = opening(heard);
    if (!hidden) player.samples(heard, samples);
  }
  pose(open);
  if (!face || hidden) return;

  face.HEAPF32.set(samples, face._face_samples() >> 2);
  const s = state;
  const picture = face.ccall('face_draw', 'number',
    ['string', 'string', 'string', ...Array(13).fill('number')],
    [titles[station] ?? 'Headgun', s?.key ?? '', s?.section ?? '', station, s?.bpm ?? 0, s?.bar ?? 0,
      s?.unit_in_section ?? 0, s?.section_units ?? 0, seed, playing, !s, mode, held, open, now / 1000, wide]);
  const pixels = new Uint8ClampedArray(face.HEAPU8.buffer, picture, size.width * size.height * 4);
  canvas.putImageData(new ImageData(pixels, size.width, size.height), 0, 0);
  window.radioHeard = samples.reduce((peak, v) => Math.max(peak, Math.abs(v)), 0);
  window.radioPictures++;
}

requestAnimationFrame(frame);
createFace().then((module) => {
  face = module;
  fit();
}).catch((e) => fail(`face.wasm: ${e.message ?? e}`));
