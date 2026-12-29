// SPDX-License-Identifier: GPL-3.0-or-later
let ready = false, frames = 0;
var Module = {
  onRuntimeInitialized() { ready = true; if (waiting) start(waiting); },
  onAbort(what) { postMessage({ type: 'error', message: String(what) }); },
};
let waiting = null;
importScripts('trance.js');

function start(seed) {
  frames = Module._radio_start(seed >>> 0);
  postMessage({ type: 'ready' });
}

onmessage = ({ data }) => {
  if (data.type === 'start') {
    if (ready) start(data.seed);
    else waiting = data.seed;
    return;
  }
  const at = Module._radio_render() >> 2;
  const audio = Module.HEAPF32.slice(at, at + frames * 2);
  const state = JSON.parse(Module.UTF8ToString(Module._radio_state()));
  postMessage({ type: 'audio', audio, state }, [audio.buffer]);
};
