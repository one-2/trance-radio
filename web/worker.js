// SPDX-License-Identifier: GPL-3.0-or-later
let ready = false, frames = 0;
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

function start({ seed, profile }) {
  frames = Module._radio_start(seed >>> 0, profile);
  if (!frames) return postMessage({ type: 'error', message: 'a built-in profile is wrong' });
  postMessage({ type: 'ready' });
}

onmessage = ({ data }) => {
  if (data.type === 'start') {
    if (ready) start(data);
    else waiting = data;
    return;
  }
  if (data.type === 'profile') {
    Module._radio_set_profile(data.profile);
    return;
  }
  const at = Module._radio_render() >> 2;
  const audio = Module.HEAPF32.slice(at, at + frames * 2);
  const b = Module._radio_beats() >> 2;
  const beats = Array.from(Module.HEAP32.subarray(b + 1, b + 1 + Module.HEAP32[b]));
  const state = JSON.parse(Module.UTF8ToString(Module._radio_state()));
  postMessage({ type: 'audio', audio, beats, state }, [audio.buffer]);
};
