// SPDX-License-Identifier: GPL-3.0-or-later
let ready = false, frames = 0;
let pictures = 0;                      // where the tracker screen's two pictures are, if tracker.html asked
let seed = 0, screen = false, tune = 0; // tune counts station changes: the player drops older audio
let loaded = 0, station = 0;           // when the page loaded (Date.now), and the station chosen
const PICTURE = 640 * 480 * 4;
var Module = {
  onRuntimeInitialized() {
    ready = true;
    const list = Module.UTF8ToString(Module._radio_profiles()).trim().split('\n').map((l) => l.split('\t'));
    postMessage({ type: 'profiles', names: list.map((l) => l[0]), titles: list.map((l) => l[1]) });
    if (waiting) start(waiting);
  },
  onAbort(what) { postMessage({ type: 'error', message: String(what) }); },
};
let waiting = null;
importScripts('trance.js');

// A station starts at once: a new radio, not a change at the next 8-bar unit. It joins where that station
// is now: every station has played on since the page loaded.
function open() {
  const since = Math.max(Date.now() - loaded, 0) / 1000;
  frames = Module._radio_start(seed >>> 0, station, since);
  if (!frames) return postMessage({ type: 'error', message: 'a built-in profile is wrong' });
  if (screen) pictures = Module._radio_screen();
  postMessage({ type: 'joined', station, since });
  return true;
}
function start(data) {
  waiting = null;
  ({ seed, loaded, screen = false } = data);
  station = data.profile;
  if (open()) postMessage({ type: 'ready' });
}

onmessage = ({ data }) => {
  if (data.type === 'start') {
    if (ready) start(data);
    else waiting = data;
    return;
  }
  if (data.type === 'tune') {            // without a profile: the same station, live again
    tune = data.tune;
    station = data.profile ?? station;
    if (waiting) waiting.profile = station;
    else if (frames) open();
    return;
  }
  const at = Module._radio_render(data.pictures) >> 2;
  const audio = Module.HEAPF32.slice(at, at + frames * 2);
  const b = Module._radio_beats() >> 2;
  const beats = Array.from(Module.HEAP32.subarray(b + 1, b + 1 + Module.HEAP32[b]));
  const state = JSON.parse(Module.UTF8ToString(Module._radio_state()));
  const screens = pictures && data.pictures
    ? [0, 1].map((i) => new Uint8ClampedArray(Module.HEAPF32.buffer, pictures + i * PICTURE, PICTURE).slice())
    : [];
  postMessage({ type: 'audio', audio, beats, state, screens, tune }, [audio.buffer, ...screens.map((p) => p.buffer)]);
};
