// SPDX-License-Identifier: GPL-3.0-or-later
// The player of both pages. The worker renders; each buffer is scheduled on the audio context's clock.
// A hidden page is slowed, so it keeps much more scheduled. No AudioWorklet: it needs HTTPS.
const FRAMES = 4096, RATE = 48000, DUR = FRAMES / RATE;
const AHEAD = 1, AHEAD_HIDDEN = 20;    // seconds to keep scheduled
const IN_FLIGHT = 8;                   // render requests at once: a new profile does not wait behind more
window.radioPeak = 0;
window.radioGaps = 0;                  // buffers that came too late to follow the one before

// hold: until the context has run, keep the buffers unscheduled, for the page to skip() by its own clock.
// onPlay, onPause: the system's media controls. keep: samples() is wanted. Uses `beats` of monkey.js.
function createPlayer(worker, { hold = false, keep = false, onPlay, onPause }) {
  const context = new AudioContext({ sampleRate: RATE });
  const out = context.createGain();
  const held = [];                     // chunks not scheduled yet
  let due = [];                        // { time, state } or { time, picture }, oldest first
  const tape = [];                     // { time, audio }: the scheduled buffers, if `keep`
  let ready = false, pending = 0, next = 0, wanted = false, tune = 0;
  const sources = new Set();           // scheduled and not ended
  const hidden = () => document.visibilityState === 'hidden';
  const ahead = () => Math.max(next - context.currentTime, 0) + held.length * DUR;

  // Android treats a playing <audio> element as media. The sound goes there or to the context, never both.
  let element = null, stream = null;
  const route = (to) => { out.disconnect(); out.connect(to); };
  route(context.destination);
  try {
    stream = context.createMediaStreamDestination();
    element = new Audio();
    element.srcObject = stream.stream;
    element.onpause = () => { if (wanted && element.paused) onPause(); };
  } catch { element = null; }
  const session = navigator.mediaSession;
  if (session) {
    session.metadata = new MediaMetadata({ title: 'Trance Radio' });
    session.setActionHandler('play', onPlay);
    session.setActionHandler('pause', onPause);
  }

  const pump = () => {
    const target = hidden() && !hold ? AHEAD_HIDDEN : AHEAD;
    while (ready && pending < IN_FLIGHT && ahead() + pending * DUR < target) {
      pending++;
      worker.postMessage({ type: 'render', pictures: !hidden() });
    }
  };

  const schedule = ({ audio, beats: at, state, screens }) => {
    const buffer = context.createBuffer(2, FRAMES, RATE);
    const left = buffer.getChannelData(0), right = buffer.getChannelData(1);
    for (let i = 0; i < FRAMES; i++) {
      left[i] = audio[i * 2];
      right[i] = audio[i * 2 + 1];
      const a = Math.abs(left[i]);
      if (a > window.radioPeak) window.radioPeak = a;
    }
    const now = context.currentTime;
    if (!next || next < now) {
      if (next) window.radioGaps++;
      next = Math.ceil((now + 0.05) * RATE) / RATE;   // on a sample, so that the buffers join
    }
    const source = context.createBufferSource();
    source.buffer = buffer;
    source.connect(out);
    source.onended = () => { sources.delete(source); pump(); };
    sources.add(source);
    source.start(next);
    for (const frame of at) beats.push({ time: next + frame / RATE, bpm: state.bpm });
    due.push({ time: next, state });
    if (keep) tape.push({ time: next, audio });
    // Each picture shows the song at the end of its part of the buffer.
    screens.forEach((picture, i) => due.push({ time: next + ((i + 1) * DUR) / screens.length, picture }));
    next += DUR;
    // A page that is not painted keeps no backlog.
    while (due.length && due[0].time < now - 1) due.shift();
    while (beats.length > 1 && beats[1].time < now - 1) beats.shift();
    while (tape.length && tape[0].time + DUR < now - 1) tape.shift();
  };

  const release = () => {
    if (!hold || context.state !== 'running') return;
    hold = false;
    held.splice(0).forEach(schedule);
    pump();
  };
  context.addEventListener('statechange', release);

  document.addEventListener('visibilitychange', () => {
    if (hidden()) {                    // 20 s of pictures is hundreds of MB
      due = due.filter((d) => !d.picture);
      for (const chunk of held) chunk.screens = [];
    }
    pump();
  });

  window.radioContext = context;
  Object.defineProperty(window, 'radioAhead', { get: ahead, configurable: true });

  return {
    context,
    // Call from a click where there is one: the browser may refuse sound without it.
    resume() {
      wanted = true;
      context.resume();
      element?.play().then(() => route(stream), () => route(context.destination));
      if (session) session.playbackState = 'playing';
      pump();
    },
    pause() {
      wanted = false;
      context.suspend();
      element?.pause();
      if (session) session.playbackState = 'paused';
    },
    // The worker's 'ready' and 'audio' messages.
    message(data) {
      if (data.type === 'ready') ready = true;
      else {
        pending--;
        if (data.tune !== tune) return pump();   // the station before
        if (hidden()) data.screens = [];
        release();
        if (hold) held.push(data); else schedule(data);
      }
      pump();
    },
    // Another station, at once: everything scheduled or held goes.
    tune(profile) {
      worker.postMessage({ type: 'tune', profile, tune: ++tune });
      for (const source of sources) { source.onended = null; source.stop(); }
      sources.clear();
      held.length = 0;
      due = [];
      tape.length = 0;
      beats.length = 0;
      next = 0;
      pump();
    },
    // While held: drops up to `count` buffers and returns the last one.
    skip(count) {
      const gone = held.splice(0, Math.max(count, 0));
      pump();
      return gone.pop();
    },
    // The time on the context's clock of what is heard now, not what is rendered.
    heard() {
      const stamp = context.getOutputTimestamp?.();
      return stamp?.contextTime > 0
        ? stamp.contextTime + (performance.now() - stamp.performanceTime) / 1000
        : context.currentTime - (context.outputLatency || 0);
    },
    // Fills `out` with the mono audio that ends at `time` on the context's clock; silence where none.
    samples(time, out) {
      out.fill(0);
      const first = Math.round(time * RATE) - out.length;
      for (const { time: at, audio } of tape) {
        const start = Math.round(at * RATE) - first;   // where this buffer begins in `out`
        const end = Math.min(start + FRAMES, out.length);
        for (let i = Math.max(start, 0); i < end; i++) {
          out[i] = (audio[(i - start) * 2] + audio[(i - start) * 2 + 1]) / 2;
        }
      }
    },
    // The newest state and picture that are due at `time`, each at most once.
    take(time) {
      const now = {};
      while (due.length && due[0].time <= time) Object.assign(now, due.shift());
      return now;
    },
  };
}
