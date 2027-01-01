// SPDX-License-Identifier: GPL-3.0-or-later
// The page only plays audio (player.js): the worker generates and renders it.
const $ = (id) => document.getElementById(id);
let titles = {};
window.radioError = null;
loadMonkey($('monkey'), (what) => fail(what));

// The worker loads at once, so that the list of profiles is there before Start.
const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; $('status').textContent = `Error: ${what}`; };
worker.onerror = (e) => fail(e.message);
let player = null, playing = false, frame = 0;
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type !== 'profiles') {
    player.message(data);
    if (data.type === 'audio') $('status').textContent = playing ? 'Playing' : 'Stopped';
    return;
  }
  const list = $('profile');
  data.names.forEach((name, i) => { list.add(new Option(data.titles[i], i)); titles[name] = data.titles[i]; });
  const asked = data.names.indexOf(new URLSearchParams(location.search).get('profile'));
  list.value = Math.max(asked, 0);
  list.disabled = false;
};
$('profile').onchange = () => {
  if (player) worker.postMessage({ type: 'profile', profile: Number($('profile').value) });
};

// Stop pauses the audio; Play goes on from there.
function toggle() {
  playing = !playing;
  $('start').textContent = playing ? 'Stop' : 'Play';
  if (!player) return begin();
  if (playing) player.resume(); else player.pause();
  cancelAnimationFrame(frame);
  clap();
  $('status').textContent = playing ? 'Playing' : 'Stopped';
}
$('start').onclick = toggle;
$('monkey').onclick = toggle;
$('monkey').onkeydown = (e) => {
  if (e.key === 'Enter' || e.key === ' ') { e.preventDefault(); toggle(); }
};

// The clap and the text follow what is heard now, not what is rendered.
function clap() {
  if (!playing) return pose(1);
  const heard = player.heard();
  const { state: s } = player.take(heard);
  if (s) {
    $('playing').textContent = titles[s.profile] ?? s.profile;
    $('section').textContent = `${s.section} ${s.unit_in_section}/${s.section_units}, bar ${s.bar}/8`;
    $('bpm').textContent = s.bpm;
    $('key').textContent = s.key;
  }
  pose(opening(heard));
  frame = requestAnimationFrame(clap);
}

function begin() {
  const asked = Number(new URLSearchParams(location.search).get('seed'));
  const seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
  $('seed').textContent = seed;
  $('status').textContent = 'Loading…';

  player = createPlayer(worker, {
    onPlay: () => { if (!playing) toggle(); },
    onPause: () => { if (playing) toggle(); },
  });
  player.resume();
  // An empty list (not loaded yet) means the default.
  worker.postMessage({ type: 'start', seed, profile: Number($('profile').value) || 0 });
  clap();
}
