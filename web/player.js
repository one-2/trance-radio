// SPDX-License-Identifier: GPL-3.0-or-later
// The player of both pages. The worker renders; this page sends the audio to one of two outputs.
// stream (the default): an <audio> element that MediaSource feeds with FLAC (flac.js). The browser buffers it
// and plays it with its own media threads, so it goes on while the page is hidden or slow.
// live (?route=live): each buffer is scheduled on an audio context's clock. Also where there is no such stream.
// No AudioWorklet: it needs HTTPS.
const FRAMES = 4096, RATE = 48000, DUR = FRAMES / RATE;
// Seconds to keep ahead. The radio page (`keep`) takes more than the tracker page, whose pictures are large.
// A station change drops what is ahead, so more does not slow a button.
const AHEAD = 1, AHEAD_KEEP = 3, AHEAD_HIDDEN = { stream: 30, live: 20 };
const IN_FLIGHT = 8;                   // render requests at once: a new profile does not wait behind more
const FADE = 0.01;                     // seconds: where the sound is cut or begins in the middle of a note
// live: a start time is a whole frame plus this. A browser that rounds down or up then treats every buffer
// alike, so no join is a frame short or long.
const PAST_FRAME = 1e-3;
// stream: the seconds left unused on the stream's clock at a station change, and how much of the new station
// must be there before the element jumps to it.
const HOLE = 1, JUMP = 0.25;
window.radioPeak = 0;
window.radioGaps = 0;                  // times the audio ran out
const fadeIn = (audio) => {
  for (let i = 0; i < FADE * RATE; i++) {
    audio[i * 2] *= i / (FADE * RATE);
    audio[i * 2 + 1] *= i / (FADE * RATE);
  }
};

// Both outputs have a clock in seconds: now(), and put(audio) returns where on it the buffer starts.
// `note` takes what is wrong, for the report after the page was hidden. `changed`: started or held. `paused`: the system holds it.
// mute(on) silences an output and leaves it running: the radio is always on.

// live. ?route=direct also leaves out the <audio> element, to hear whether that causes a fault on a device.
function liveOutput({ direct, note, changed, ended, wanted, paused }) {
  // 'playback' asks for a larger output buffer: a button may sound later, the output runs out less.
  const context = new AudioContext({ sampleRate: RATE, latencyHint: 'playback' });
  const out = context.createGain();
  const newBus = () => { const g = context.createGain(); g.connect(out); return g; };
  let bus = newBus();                  // what the scheduled buffers play into, until they are dropped
  let next = 0;                        // the frame of the context's clock where the next buffer starts
  const sources = new Set();           // scheduled and not ended

  // Android treats a playing <audio> element as media. The sound goes there or to the context, never both.
  let element = null, stream = null;
  const route = (to) => { out.disconnect(); out.connect(to); };
  route(context.destination);
  if (!direct) try {
    stream = context.createMediaStreamDestination();
    element = new Audio();
    element.srcObject = stream.stream;
    element.onpause = () => { if (wanted() && element.paused) { note('element paused'); paused(); } };
    element.onplay = changed;
  } catch { element = null; }
  context.addEventListener('statechange', () => {
    if (wanted() && context.state !== 'running') { note(`context ${context.state}`); paused(); }
    changed();
  });
  window.radioContext = context;
  window.radioElement = element;

  return {
    name: 'live',
    context,
    running: () => context.state === 'running',
    now: () => context.currentTime,
    mute(on) {
      out.gain.value = on ? 0 : 1;
      if (element) element.muted = on;
    },
    ahead: () => Math.max(next / RATE - context.currentTime, 0),
    put(audio) {
      const now = context.currentTime;
      if (!next || next < now * RATE) {
        if (next) { window.radioGaps++; note('ran out'); }
        next = Math.ceil((now + 0.05) * RATE);   // counted in frames, so that the buffers join
        fadeIn(audio);
      }
      const buffer = context.createBuffer(2, FRAMES, RATE);
      const left = buffer.getChannelData(0), right = buffer.getChannelData(1);
      for (let i = 0; i < FRAMES; i++) {
        left[i] = audio[i * 2];
        right[i] = audio[i * 2 + 1];
      }
      const time = next / RATE;
      const source = context.createBufferSource();
      source.buffer = buffer;
      source.connect(bus);
      source.onended = () => { sources.delete(source); ended(); };
      sources.add(source);
      source.start((next + PAST_FRAME) / RATE);
      next += FRAMES;
      return time;
    },
    // Drops everything scheduled.
    flush() {
      const now = context.currentTime;
      bus.gain.setValueAtTime(1, now);
      bus.gain.linearRampToValueAtTime(0, now + FADE);
      for (const source of sources) { source.onended = null; source.stop(now + FADE); }
      bus = newBus();
      sources.clear();
      next = 0;
    },
    resume() {
      context.resume();
      element?.play().then(() => route(stream), () => route(context.destination));
    },
    heard() {
      const stamp = context.getOutputTimestamp?.();
      return stamp?.contextTime > 0
        ? stamp.contextTime + (performance.now() - stamp.performanceTime) / 1000
        : context.currentTime - (context.outputLatency || 0);
    },
  };
}

// stream. The clock is the element's. A station change removes what is buffered, appends the new station after
// a hole and jumps there: a jump also drops what the browser has already decoded.
function streamOutput({ note, changed, ended, wanted, paused, unsupported, failed }) {
  const element = new Audio();
  const media = new MediaSource();
  let sink = null;                     // the SourceBuffer
  let next = 0, number = 0;            // the next sample on the stream's clock, the next frame's number
  let queue = [FlacMp4.init()];        // segments not appended yet
  let begun = false;                   // the first of them, the init segment, has been appended
  let jump = null;                     // where the new station starts, until the element is there
  let cut = null;                      // everything before this time is to be removed
  let fresh = true, flowing = false;   // fade the next buffer in; the element has played since the last jump
  let removed = 0, broken = false;
  let last = -1, seen = 0;             // heard(): the element's last time and when it changed

  const fail = (what) => {
    if (broken) return;
    broken = true;
    note(what);
    // Nothing has played: this browser has no such stream, whatever it said before. Firefox can say yes, then no.
    if (element.currentTime === 0) return unsupported();
    // It broke while it played. It takes nothing more, so the player makes another output.
    setTimeout(() => failed(what), 0);
  };
  const within = (time) => {
    const ranges = element.buffered;
    for (let i = 0; i < ranges.length; i++) {
      if (ranges.start(i) <= time && time < ranges.end(i)) return ranges.end(i) - time;
    }
    return 0;
  };
  const feed = () => {
    if (!sink || sink.updating || broken) return;
    if (jump !== null && within(jump + 0.001) >= JUMP) {
      element.currentTime = jump + 0.001;
      jump = null;
    }
    try {
      if (cut !== null || element.currentTime - removed > 10) {
        const to = cut ?? element.currentTime - 5;
        cut = null;
        if (to > removed) {
          removed = to;
          return sink.remove(0, to);
        }
      }
      if (!queue.length) return;
      const bytes = new Uint8Array(queue.reduce((sum, s) => sum + s.length, 0));
      queue.reduce((at, s) => { bytes.set(s, at); return at + s.length; }, 0);
      sink.appendBuffer(bytes);
      begun = true;
      queue = [];
    } catch (e) {
      // A full buffer: what was played goes as the element goes on, then the queue is tried again.
      if (e.name !== 'QuotaExceededError') fail(`stream ${e.name}`);
    }
  };

  media.addEventListener('sourceopen', () => {
    try {
      media.duration = Infinity;       // a live stream: it has no end
      sink = media.addSourceBuffer(FlacMp4.TYPE);
    } catch (e) { return fail(`stream ${e.name}`); }
    sink.addEventListener('updateend', () => { feed(); ended(); });
    sink.addEventListener('error', () => fail('stream append error'));
    feed();
  }, { once: true });
  element.src = URL.createObjectURL(media);

  element.addEventListener('playing', () => { flowing = true; changed(); });
  element.addEventListener('play', changed);
  element.addEventListener('seeked', () => { if (!element.paused) flowing = true; });
  element.addEventListener('pause', () => {
    if (!broken && wanted() && element.paused) { note('element paused'); paused(); }
    changed();
  });
  element.addEventListener('waiting', () => {
    if (!flowing || element.seeking || jump !== null || !wanted()) return;
    flowing = false;
    window.radioGaps++;
    note('ran out');
  });
  element.addEventListener('timeupdate', () => { feed(); ended(); });
  element.addEventListener('error', () => fail(`media error ${element.error?.code}`));

  window.radioElement = element;
  window.radioContext = {              // what web/smoke.mjs reads, as of an AudioContext
    get state() { return element.paused ? 'suspended' : 'running'; },
    get currentTime() { return element.currentTime; },
  };

  return {
    name: 'stream',
    context: null,
    running: () => !element.paused,
    now: () => element.currentTime,
    mute(on) { element.muted = on; },
    // Lets go of a broken element, so that it is not the page's media any more.
    release() {
      element.pause();
      element.removeAttribute('src');
      element.load();
    },
    ahead: () => Math.max(next / RATE - (jump ?? element.currentTime), 0),
    put(audio) {
      if (fresh) fadeIn(audio);
      fresh = false;
      const time = next / RATE;
      queue.push(FlacMp4.segment(audio, number++, next));
      next += FRAMES;
      feed();
      return time;
    },
    flush() {
      if (!next) return;
      queue = begun ? [] : queue.slice(0, 1);   // the init segment is still needed
      next += HOLE * RATE;
      jump = next / RATE;
      cut = jump;                      // the old station goes at once
      window.radioJumpTo = jump;
      fresh = true;
      flowing = false;
    },
    resume() {
      element.play().catch(() => {});  // refused, also when muted: the first press starts it
    },
    // The element's time moves in steps; between them the clock goes on.
    heard() {
      const at = element.currentTime, now = performance.now();
      if (at !== last) { last = at; seen = now; }
      const going = flowing && !element.paused && !element.seeking;
      return going ? at + Math.min((now - seen) / 1000, 0.1) : at;
    },
  };
}

// The radio starts muted and is never stopped. The system's media controls work the mute.
// hold: until the output runs, keep the buffers back, for the page to skip() by its own clock.
// onMute: the mute changed. onReport: what went wrong while hidden, or ''.
// keep: samples() is wanted. Uses `beats` of monkey.js.
function createPlayer(worker, { hold = false, keep = false, onMute, onReport }) {
  const held = [];                     // chunks not sent to the output yet
  let due = [];                        // { time, state } or { time, picture }, oldest first
  const tape = [];                     // { time, audio }: the buffers sent, if `keep`
  let ready = false, pending = 0, wanted = false, tune = 0;
  let muted = true;
  let stalled = false;                 // the browser or the system holds the sound: join live when it goes on
  let late = false;                    // the audio ran out since the last join
  let away = null;                     // while hidden and playing: since when, and what went wrong
  const hidden = () => document.visibilityState === 'hidden';

  let failures = 0;                    // streams that broke while they played
  const route = new URLSearchParams(location.search).get('route');
  const hooks = {
    direct: route === 'direct',
    note: (what) => {
      if (what === 'ran out') late = true;
      if (away) away.faults.set(what, (away.faults.get(what) ?? 0) + 1);
    },
    changed: () => { rejoin(); release(); player.onstatechange?.(); },
    ended: () => pump(),
    wanted: () => wanted,
    paused: () => { stalled = true; },
    unsupported: () => fallBack(),
    failed: (what) => recover(what),
  };
  const streams = route !== 'live' && route !== 'direct' && !!window.MediaSource?.isTypeSupported(FlacMp4.TYPE);
  let output = streams ? streamOutput(hooks) : liveOutput(hooks);
  window.radioRoute = output.name;
  output.mute(muted);
  const ahead = () => output.ahead() + held.length * DUR;
  // Goes on with another output. What was sent to the old one is dropped.
  const replace = (to) => {
    output = to;
    window.radioRoute = output.name;
    output.mute(muted);
    due = [];
    tape.length = 0;
    beats.length = 0;
    if (wanted) output.resume();
  };
  // The stream was refused: go on with the live output.
  const fallBack = () => {
    replace(liveOutput(hooks));
    pump();
  };
  // A stream broke while it played: one new stream, and if that one breaks too, the live output.
  // Where the new output may not start by itself, the next press starts it.
  const recover = (what) => {
    output.release();
    const again = ++failures < 2;
    replace(again ? streamOutput(hooks) : liveOutput(hooks));
    join();
    onReport?.(`Audio restarted${again ? '' : ' on the live route'} after: ${what}`);
  };

  const session = navigator.mediaSession;
  if (session) {
    session.metadata = new MediaMetadata({ title: 'Headgun' });
    session.setActionHandler('play', () => player.mute(false));
    // A browser may keep showing pause while muted audio plays: pause then unmutes.
    session.setActionHandler('pause', () => player.mute(!muted));
  }

  const pump = () => {
    const target = hidden() && !hold ? AHEAD_HIDDEN[output.name] : keep ? AHEAD_KEEP : AHEAD;
    while (ready && pending < IN_FLIGHT && ahead() + pending * DUR < target) {
      pending++;
      worker.postMessage({ type: 'render', pictures: !hidden() });
    }
  };

  const schedule = ({ audio, beats: at, state, screens }) => {
    for (let i = 0; i < FRAMES; i++) {
      const a = Math.abs(audio[i * 2]);
      if (a > window.radioPeak) window.radioPeak = a;
    }
    const time = output.put(audio);
    for (const frame of at) beats.push({ time: time + frame / RATE, bpm: state.bpm });
    due.push({ time, state });
    if (keep) tape.push({ time, audio });
    // Each picture shows the song at the end of its part of the buffer.
    screens.forEach((picture, i) => due.push({ time: time + ((i + 1) * DUR) / screens.length, picture }));
    // A page that is not painted keeps no backlog.
    const now = output.now();
    while (due.length && due[0].time < now - 1) due.shift();
    while (beats.length > 1 && beats[1].time < now - 1) beats.shift();
    while (tape.length && tape[0].time + DUR < now - 1) tape.shift();
  };

  const release = () => {
    if (!hold || !output.running()) return;
    hold = false;
    held.splice(0).forEach(schedule);
    pump();
  };

  // Back in front: one short line if the sound did not go on all the time.
  const report = (gone) => {
    const time = (Date.now() - gone.since) / 1000;
    const lost = time - (output.now() - gone.at);
    const faults = [...gone.faults].map(([what, n]) => (n > 1 ? `${what} x${n}` : what));
    if (lost > 2 && !gone.jumped) faults.unshift(`audio stopped ${Math.round(lost)} s`);
    if (wanted && !output.running()) faults.push('not playing');
    if (!faults.length) return onReport?.('');
    onReport?.(`Hidden ${Math.round(time)} s (${output.name}): ${faults.join(', ')}`);
    // A stream that ran out goes on late: join live again.
    if (output.name === 'stream' && wanted && (lost > 2 || gone.faults.has('ran out'))) join();
  };

  document.addEventListener('visibilitychange', () => {
    if (hidden()) {                    // 20 s of pictures is hundreds of MB
      due = due.filter((d) => !d.picture);
      for (const chunk of held) chunk.screens = [];
      if (wanted && !hold) away = { since: Date.now(), at: output.now(), faults: new Map() };
    } else if (away) {
      // A moment for the events and the clock that waited.
      const gone = away;
      setTimeout(() => {
        if (hidden()) return;
        if (away === gone) away = null;
        report(gone);
      }, 300);
    }
    if (!hidden()) wake();
    pump();
  });

  // Another station, or the same one live again: everything ahead or held goes.
  const join = (profile) => {
    late = false;
    worker.postMessage({ type: 'tune', profile, tune: ++tune });
    if (away) away.jumped = true;      // the clock jumps: it does not count the time
    output.flush();
    held.length = 0;
    due = [];
    tape.length = 0;
    beats.length = 0;
    pump();
  };

  // Starts the sound again where the browser or the system holds it: at a press, and back in front.
  const wake = () => {
    if (!wanted || (!stalled && output.running())) return;
    stalled = true;
    output.resume();
  };
  const rejoin = () => {
    if (!stalled || !output.running()) return;
    stalled = false;
    join();
  };
  for (const type of ['pointerdown', 'pointerup', 'keydown']) document.addEventListener(type, wake, true);
  // A held context takes no audio focus from others, so it can be asked again and again. An element is left to
  // the browser: play() on a timer would take the sound back from another player.
  setInterval(() => { if (stalled && output.name === 'live') output.resume(); }, 2000);

  Object.defineProperty(window, 'radioAhead', { get: ahead, configurable: true });

  const player = {
    get context() { return output.context; },
    running: () => output.running(),
    onstatechange: null,
    // Once, at the start. A browser lets muted audio start by itself.
    resume() {
      wanted = true;
      output.resume();
      if (session) session.playbackState = muted ? 'paused' : 'playing';
      release();
      pump();
    },
    mute(on) {
      muted = on;
      output.mute(on);
      if (session) session.playbackState = on ? 'paused' : 'playing';
      if (!on) {
        wake();
        if (late) join();              // muted, it ran out: the sound is live again
      }
      onMute?.(on);
    },
    // The worker's 'ready' and 'audio' messages.
    message(data) {
      if (data.type === 'joined') { window.radioJoined = data; return; }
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
    // Another station, at once.
    tune: join,
    // While held: drops up to `count` buffers and returns the last one.
    skip(count) {
      const gone = held.splice(0, Math.max(count, 0));
      pump();
      return gone.pop();
    },
    // The time on the output's clock of what is heard now, not what is rendered.
    heard: () => output.heard(),
    // Fills `out` with the mono audio that ends at `time` on the output's clock; silence where none.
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
  return player;
}
