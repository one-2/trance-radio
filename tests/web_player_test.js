// SPDX-License-Identifier: GPL-3.0-or-later
// web/flac.js and the stream route of web/player.js, in Node with a fake browser: no audio is decoded, and the
// fake element plays what was appended as the fake clock goes on. It is not a browser: web/smoke.mjs is.
//   node tests/web_player_test.js
const assert = require('node:assert');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');
const web = path.join(__dirname, '..', 'web');
const Flac = require(path.join(web, 'flac.js'));
const { RATE, FRAMES } = Flac;
const DUR = FRAMES / RATE;

// The boxes in `bytes` from `from` to `to`: [name, start of the body, end].
function boxes(bytes, from = 0, to = bytes.length) {
  const found = [];
  for (let at = from; at < to;) {
    const size = bytes.readUInt32BE(at);
    assert(size >= 8 && at + size <= to, `box size ${size} at ${at}`);
    found.push([bytes.toString('latin1', at + 4, at + 8), at + 8, at + size]);
    at += size;
  }
  return found;
}
const inside = (bytes, box, name) => boxes(bytes, box[1], box[2]).find((b) => b[0] === name);
const crc = (bytes, bits, poly) => bytes.reduce((c, byte) => {
  c ^= byte << (bits - 8);
  for (let k = 0; k < 8; k++) c = (c & (1 << (bits - 1)) ? (c << 1) ^ poly : c << 1) & ((1 << bits) - 1);
  return c;
}, 0);

// The muxer: boxes, the data offset, the decode time, both checksums and the samples.
{
  const init = Buffer.from(Flac.init());
  assert.deepStrictEqual(boxes(init).map((b) => b[0]), ['ftyp', 'moov']);
  const audio = Float32Array.from({ length: FRAMES * 2 }, (_, i) => Math.sin(i / 50) * 1.5);
  for (const [number, at] of [[0, 0], [200, 2 ** 33 + 5]]) {
    const segment = Buffer.from(Flac.segment(audio, number, at));
    const [moof, mdat] = boxes(segment);
    assert.deepStrictEqual([moof[0], mdat[0]], ['moof', 'mdat']);
    const traf = inside(segment, moof, 'traf');
    assert.strictEqual(Number(segment.readBigUInt64BE(inside(segment, traf, 'tfdt')[1] + 4)), at);
    const trun = inside(segment, traf, 'trun')[1];
    assert.strictEqual(segment.readUInt32BE(trun + 8), mdat[1], 'data offset');
    assert.strictEqual(segment.readUInt32BE(trun + 12), FRAMES);
    assert.strictEqual(segment.readUInt32BE(trun + 16), mdat[2] - mdat[1], 'sample size');
    const frame = segment.subarray(mdat[1], mdat[2]);
    const head = frame.length - 2 - 2 * (1 + FRAMES * 2);
    assert.strictEqual(crc(frame.subarray(0, head - 1), 8, 0x07), frame[head - 1]);
    assert.strictEqual(crc(frame.subarray(0, -2), 16, 0x8005), frame.readUInt16BE(frame.length - 2));
    for (const i of [0, 1, 99, FRAMES - 1]) {
      for (const channel of [0, 1]) {
        const got = frame.readInt16BE(head + channel * (1 + FRAMES * 2) + 1 + i * 2);
        const want = Math.max(-32768, Math.min(Math.round(audio[i * 2 + channel] * 32767), 32767));
        assert.strictEqual(got, want);
      }
    }
  }
}

// A browser, as far as player.js needs one. Time goes on only in run().
function browser(query = '') {
  let time = 0;
  const timers = [], tasks = [], listeners = {};
  const on = (target) => (name, fn) => { (target[name] ??= []).push(fn); };
  const emit = (target, name) => tasks.push(() => (target[name] ?? []).forEach((fn) => fn()));
  const env = { element: null, sink: null, visibility: 'visible', frozen: false, asked: 0, mutes: [] };

  class Sink {
    constructor() { this.ranges = []; this.updating = false; this.on = {}; this.addEventListener = on(this.on); }
    finish() { this.updating = true; tasks.push(() => { this.updating = false; (this.on.updateend ?? []).forEach((f) => f()); }); }
    appendBuffer(bytes) {
      assert(!this.updating);
      const b = Buffer.from(bytes);
      for (const box of boxes(b)) {
        if (box[0] !== 'moof') continue;
        const at = Number(b.readBigUInt64BE(inside(b, inside(b, box, 'traf'), 'tfdt')[1] + 4)) / RATE;
        const last = this.ranges.at(-1);
        if (last && Math.abs(last[1] - at) < 1e-6) last[1] = at + DUR;
        else this.ranges.push([at, at + DUR]);
      }
      this.finish();
    }
    remove(from, to) {
      assert(!this.updating && to > from, `remove ${from} ${to}`);
      this.ranges = this.ranges.flatMap(([a, b]) => [[a, Math.min(b, from)], [Math.max(a, to), b]].filter(([x, y]) => y > x));
      this.finish();
    }
  }
  class Audio {
    constructor() {
      env.element = this;
      this.on = {}; this.addEventListener = on(this.on);
      this.paused = true; this.seeking = false; this.at = 0; this.starved = true;
    }
    get currentTime() { return this.at; }
    set currentTime(t) { this.at = t; this.seeking = true; this.starved = true; }
    get buffered() {
      const r = env.sink?.ranges ?? [];
      return { length: r.length, start: (i) => r[i][0], end: (i) => r[i][1] };
    }
    set src(_) { tasks.push(() => env.media.open()); }
    play() { this.paused = false; emit(this.on, 'play'); return Promise.resolve(); }
    pause() { if (!this.paused) { this.paused = true; emit(this.on, 'pause'); } }
    step(s) {
      const range = (env.sink?.ranges ?? []).find(([a, b]) => a <= this.at + 1e-9 && this.at < b - 1e-9);
      if (!range) {
        if (!this.starved && !this.paused) { this.starved = true; emit(this.on, 'waiting'); }
        return;
      }
      if (this.seeking) { this.seeking = false; emit(this.on, 'seeked'); }
      if (this.paused) return;
      if (this.starved) { this.starved = false; emit(this.on, 'playing'); }
      this.at = Math.min(this.at + s, range[1]);
      emit(this.on, 'timeupdate');
    }
  }
  class MediaSource {
    static isTypeSupported(type) { return type === Flac.TYPE; }
    constructor() { env.media = this; this.on = {}; this.addEventListener = on(this.on); }
    addSourceBuffer() { return (env.sink = new Sink()); }
    open() { (this.on.sourceopen ?? []).forEach((f) => f()); }
  }
  const document = { get visibilityState() { return env.visibility; }, addEventListener: on(listeners) };
  const session = { handlers: {}, setActionHandler(name, fn) { this.handlers[name] = fn; } };
  const window = { MediaSource };
  const intervals = [];
  const context = vm.createContext({
    window, document, Audio, MediaSource, FlacMp4: Flac, URLSearchParams, URL: { createObjectURL: () => 'blob:' },
    location: { search: query }, navigator: { mediaSession: session }, MediaMetadata: class {},
    performance: { now: () => time * 1000 }, Date: { now: () => time * 1000 },
    setTimeout: (fn, ms) => timers.push({ at: time + ms / 1000, fn }), setInterval: (fn) => intervals.push(fn), console,
  });
  vm.runInContext('const beats = [];', context);
  vm.runInContext(fs.readFileSync(path.join(web, 'player.js'), 'utf8'), context);

  let tune = 0;
  const reports = [];
  const worker = {
    postMessage(m) {
      if (m.type === 'tune') tune = m.tune;
      if (m.type !== 'render') return;
      env.asked++;
      const stamp = tune;
      tasks.push(() => player.message({ type: 'audio', tune: stamp, audio: new Float32Array(FRAMES * 2).fill(0.5),
        beats: [0], state: { bpm: 138, stamp }, screens: [] }));
    },
  };
  const player = context.createPlayer(worker, {
    keep: true, onMute: (on) => env.mutes.push(on), onReport: (line) => reports.push(line),
  });
  const drain = () => { for (let n = 0; tasks.length; n++) { assert(n < 100000, 'no end'); tasks.shift()(); } };
  // `frozen`: the element plays what it has, and no script runs.
  env.run = (seconds) => {
    for (let t = 0; t < seconds; t += 0.05) {
      time += 0.05;
      env.element?.step(0.05);
      if (env.frozen) continue;
      for (const timer of timers.filter((x) => x.at <= time)) { timers.splice(timers.indexOf(timer), 1); timer.fn(); }
      drain();
    }
  };
  env.press = () => { (listeners.pointerdown ?? []).forEach((fn) => fn()); drain(); };
  env.see = (state) => { env.visibility = state; emit(listeners, 'visibilitychange'); if (!env.frozen) drain(); };
  Object.assign(env, { player, window, reports, session });
  return env;
}
const start = () => {
  const env = browser();
  env.player.resume();
  env.player.message({ type: 'ready' });
  env.run(5);
  return env;
};

{ // The clap of monkey.js, as BeatClock::opening (tests/test_beat.cpp): 120 BPM, a beat is 0.5 s.
  const context = vm.createContext({ window: {} });
  vm.runInContext(fs.readFileSync(path.join(web, 'monkey.js'), 'utf8'), context);
  const at = (times, heard) => vm.runInContext(
    `beats.length = 0; beats.push(...${JSON.stringify(times)}.map((time) => ({ time, bpm: 120 }))); opening(${heard})`, context);
  const near = (a, b) => assert(Math.abs(a - b) < 0.01, `opening ${a}, not ${b}`);
  const arc = (part) => Math.sin(Math.PI * part);
  near(at([], 1), 1);
  near(at([1, 1.5, 2], 1.125), arc(0.25));          // evenly spaced beats: one arc
  near(at([1, 1.5, 2], 1.5), 0);
  near(at([1, 3], 2), 1);                           // a long gap: open,
  near(at([1, 3], 2.875), arc(0.25));               // then closing just before the next hit
  near(at([1, 1.125], 1.0625), 1);                  // 16ths: fully open between two hits
  near(at([1, 1.125], 1.129), 0);
  near(at([1], 0.875), arc(0.25));
  near(at([1], 1.5), 1);                            // no next hit: stays open
}

{ // It plays, 3 s ahead; 30 s while hidden; no report when all was well; memory behind is removed.
  const env = start();
  assert.strictEqual(env.window.radioRoute, 'stream');
  assert(env.element.currentTime > 4.5, `played ${env.element.currentTime}`);
  assert(env.window.radioAhead > 2.8 && env.window.radioAhead < 4, `ahead ${env.window.radioAhead}`);
  env.see('hidden');
  env.run(60);
  assert(env.window.radioAhead > 29, `hidden ahead ${env.window.radioAhead}`);
  env.see('visible');
  env.run(1);
  assert.deepStrictEqual(env.reports, ['']);
  assert.strictEqual(env.window.radioGaps, 0);
  assert(env.sink.ranges[0][0] > env.element.currentTime - 16, 'old audio stays');
}
{ // A station change: the new station within 1 s, no count of a run-out, only the new state after it.
  const env = start();
  env.player.take(env.player.heard());
  env.player.tune(3);
  env.run(0.2);
  assert(env.window.radioJumpTo > 0 && env.element.currentTime >= env.window.radioJumpTo, 'jumped');
  assert.strictEqual(env.player.take(env.player.heard()).state.stamp, 1);
  const samples = new Float32Array(2048);
  env.player.samples(env.player.heard(), samples);
  assert(samples.some((v) => v !== 0), 'analyser');
  env.run(2);
  assert.strictEqual(env.window.radioGaps, 0);
  assert.strictEqual(env.sink.ranges.length, 1);
}
{ // Two changes before the element is there, and one before the stream is open.
  const env = browser();
  env.player.resume();
  env.player.message({ type: 'ready' });
  env.player.tune(2);
  env.run(1);
  env.player.tune(4);
  env.player.tune(5);
  env.run(2);
  assert(env.element.currentTime > env.window.radioJumpTo, 'jumped');
  assert.strictEqual(env.window.radioGaps, 0);
}
{ // It starts muted and runs. Mute and unmute leave the clock running: no jump.
  const env = start();
  assert.strictEqual(env.element.muted, true);
  env.session.handlers.play();
  assert.strictEqual(env.element.muted, false);
  env.session.handlers.pause();
  assert.strictEqual(env.element.muted, true);
  const at = env.element.currentTime;
  env.run(3);
  assert(env.element.currentTime > at + 2.5, 'stopped');
  env.session.handlers.pause();        // pause on a muted radio unmutes
  assert.strictEqual(env.element.muted, false);
  assert.deepStrictEqual(env.mutes, [false, true, false]);
  assert.strictEqual(env.window.radioJumpTo, undefined);
}
{ // The system pauses the element and plays it again: live, by itself. A press starts one that stays paused.
  for (const again of [(env) => env.element.play(), (env) => env.press()]) {
    const env = start();
    env.element.pause();
    env.run(5);
    assert.strictEqual(env.window.radioJumpTo, undefined);
    again(env);
    env.run(1);
    assert(!env.element.paused && env.element.currentTime > env.window.radioJumpTo, 'joined again');
  }
}
{ // No script for longer than the buffer: the report says so, and the station is joined again.
  const env = start();
  env.see('hidden');
  env.run(2);
  env.frozen = true;
  env.run(60);
  env.frozen = false;
  env.see('visible');
  env.run(1);
  assert.match(env.reports.at(-1), /^Hidden \d+ s \(stream\): audio stopped \d+ s, ran out$/);
  assert(env.element.currentTime >= env.window.radioJumpTo, 'joined again');
}
{ // A short freeze that the buffer covers is not a fault.
  const env = start();
  env.see('hidden');
  env.run(2);
  env.frozen = true;
  env.run(20);
  env.frozen = false;
  env.see('visible');
  env.run(1);
  assert.deepStrictEqual(env.reports, ['']);
}
{ // The system pauses the element: reported. The user's own pause is not.
  const env = start();
  env.see('hidden');
  env.run(1);
  env.element.pause();
  env.run(10);
  env.see('visible');
  env.run(1);
  assert.match(env.reports.at(-1), /element paused/);
  env.run(1);
  env.see('hidden');
  env.session.handlers.pause();        // the user's mute is no fault
  env.run(10);
  env.see('visible');
  env.run(1);
  assert.strictEqual(env.reports.at(-1), '');
}
console.log('ok');
