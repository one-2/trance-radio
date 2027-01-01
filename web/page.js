// SPDX-License-Identifier: GPL-3.0-or-later
// The head unit page. The worker generates and renders the music (player.js plays it). face.wasm draws the
// unit here, from the state and the audio that are heard now, so a button shows at once.
const $ = (id) => document.getElementById(id);
// In face::Button's order (src/face/headunit.h).
const buttons = ['prev', 'mute', 'next', 'disp', 'band', 'preset1', 'preset2', 'preset3', 'preset4', 'preset5', 'preset6']
  .map($);
const PREV = 0, MUTE = 1, NEXT = 2, DISP = 3, BAND = 4, PRESET1 = 5, PRESETS = 6, MODES = 3, SAMPLES = 2048;
// Smallest button side in picture pixels, and the monkey's size, upright and wide.
const BUTTON = 52, MONKEY = { tall: 180, wide: 200 }, FEET = 496.5 / 512;   // art/monkey.svg: the soles

let names = [], titles = [];
let station = 0, bank = 0, mode = 0, muted = true, seed = 0;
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

// The worker loads at once: the radio starts, muted, when it has the list of stations.
const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; $('status').textContent = `Error: ${what}`; };
worker.onerror = (e) => fail(e.message);
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type !== 'profiles') return player.message(data);
  ({ names, titles } = data);
  for (const b of buttons) b.disabled = false;
  keys();
  originals();
  tune(Math.max(names.indexOf(new URLSearchParams(location.search).get('profile')), 0));
  begin();
};

// Another station, at once.
function tune(to) {
  bank = Math.floor(to / PRESETS);     // the keys show the bank of the station tuned
  keys();
  if (to === station) return;
  report = '';
  station = to;
  state = null;
  player?.tune(station);
  originals();
}

// The preset keys' stations in the bank shown. A key without one is off.
function keys() {
  for (let i = 0; i < PRESETS; i++) {
    const at = bank * PRESETS + i, b = buttons[PRESET1 + i];
    b.disabled = at >= titles.length;
    b.setAttribute('aria-label', b.disabled ? 'No station' : `Station ${at + 1}: ${titles[at]}`);
  }
}

// The link under the unit: the originals of the station tuned. It is in face.wasm, with the profiles.
function originals() {
  if (!face || !titles.length) return;
  const link = face.ccall('face_link', 'string', ['number'], [station]);
  const a = $('originals');
  if (link) a.href = link; else a.removeAttribute('href');
  a.textContent = link ? face.ccall('face_link_text', 'string', ['number'], [station])
    : `No link to the originals of ${titles[station]} was found.`;
}

function shown(on) {
  report = '';
  muted = on;
  buttons[MUTE].setAttribute('aria-pressed', on);
  if (on) pose(1);
  status();
}

// Late buffers are shown only when there are some: a click without them has another cause.
function status() {
  const late = window.radioGaps ? ` Late buffers: ${window.radioGaps}` : '';
  $('status').textContent = report || (muted ? 'Muted. Press MUTE to hear.' : 'On air') + late;
}

function begin() {
  const asked = Number(new URLSearchParams(location.search).get('seed'));
  seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
  $('seed').textContent = seed;

  player = createPlayer(worker, {
    keep: true,
    onMute: shown,
    onReport: (line) => { if (line) { report = line; status(); } },
    onError: (what) => { report = `Audio error: ${what}`; status(); },
  });
  shown(muted);
  player.resume();
  worker.postMessage({ type: 'start', seed, loaded, profile: station });
}

buttons[MUTE].onclick = () => player?.mute(!muted);
buttons[PREV].onclick = () => tune((station + titles.length - 1) % titles.length);
buttons[NEXT].onclick = () => tune((station + 1) % titles.length);
// BAND changes what the preset keys pick, not the station that plays.
buttons[BAND].onclick = () => { bank = (bank + 1) % Math.ceil(titles.length / PRESETS); keys(); };
buttons[DISP].onclick = () => { mode = (mode + 1) % MODES; window.radioMode = mode; };
for (let i = 0; i < PRESETS; i++) buttons[PRESET1 + i].onclick = () => tune(bank * PRESETS + i);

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
    : { ' ': MUTE, ArrowLeft: PREV, ArrowRight: NEXT, b: BAND, B: BAND }[e.key];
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
  const down = innerHeight - document.querySelector('footer').offsetHeight - $('original').offsetHeight - 2;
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
  if (player) {
    const heard = player.heard();
    const { state: s } = player.take(heard);
    if (s) show(s);
    if (!muted) {                      // muted: the spectrum is flat and the monkey still
      open = opening(heard);
      if (!hidden) player.samples(heard, samples);
    }
  }
  pose(open);
  if (!face || hidden) return;

  face.HEAPF32.set(samples, face._face_samples() >> 2);
  const s = state;
  const picture = face.ccall('face_draw', 'number',
    ['string', 'string', 'string', ...Array(15).fill('number')],
    [titles[station] ?? 'Headgun', s?.key ?? '', s?.section ?? '', station, s?.bpm ?? 0, s?.bar ?? 0,
      s?.unit_in_section ?? 0, s?.section_units ?? 0, seed, muted, !s, mode, held, open, now / 1000, wide, bank,
      titles.length || PRESETS]);
  const pixels = new Uint8ClampedArray(face.HEAPU8.buffer, picture, size.width * size.height * 4);
  canvas.putImageData(new ImageData(pixels, size.width, size.height), 0, 0);
  window.radioHeard = samples.reduce((peak, v) => Math.max(peak, Math.abs(v)), 0);
  window.radioPictures++;
}

requestAnimationFrame(frame);
createFace().then((module) => {
  face = module;
  fit();
  originals();
}).catch((e) => fail(`face.wasm: ${e.message ?? e}`));
