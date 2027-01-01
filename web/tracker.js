// SPDX-License-Identifier: GPL-3.0-or-later
// The read-only tracker page. The worker generates, renders and draws; player.js plays the audio, and the
// page shows each picture when its sound is heard. It starts muted; **Sound on** unmutes. A browser may hold
// even muted audio until a click: until then the page takes the buffers by the clock, so the screen moves at once.
const canvas = document.getElementById('screen').getContext('2d');
const button = document.getElementById('sound');
let silentFrom = null, silentTaken = 0;
let muted = true;
const loaded = Date.now();             // the station has played since now
window.radioPictures = 0;              // pictures shown, for web/smoke.mjs
window.radioError = null;

const worker = new Worker('worker.js');
const fail = (what) => { window.radioError = what; document.getElementById('status').textContent = `Error: ${what}`; };
loadMonkey(document.getElementById('monkey'), fail);
worker.onerror = (e) => fail(e.message);
worker.onmessage = ({ data }) => {
  if (data.type === 'error') return fail(data.message);
  if (data.type === 'profiles') {
    const query = new URLSearchParams(location.search);
    const asked = Number(query.get('seed'));
    const seed = Number.isInteger(asked) && asked > 0 && asked < 2 ** 32 ? asked : (Date.now() % (2 ** 32 - 1)) + 1;
    const profile = Math.max(data.names.indexOf(query.get('profile')), 0);
    return worker.postMessage({ type: 'start', seed, loaded, profile, screen: true });
  }
  player.message(data);
};

const show = (picture) => {
  if (!picture || document.visibilityState === 'hidden') return;
  canvas.putImageData(new ImageData(picture, 640, 480), 0, 0);
  window.radioPictures++;
};

const player = createPlayer(worker, {
  hold: true,
  onMute: (on) => { muted = on; offer(); },
  onReport: (line) => { if (line) document.getElementById('status').textContent = line; },
  onError: fail,
});

// The pictures follow what is heard now, not what is rendered.
function paint() {
  const heard = player.heard();
  show(player.take(heard).picture);
  pose(!muted && player.running() ? opening(heard) : 1);
  requestAnimationFrame(paint);
}
paint();

// No sound yet: drop buffers at the speed they would play. After the first sound the player holds none.
setInterval(() => {
  if (player.running()) return;
  if (silentFrom === null) silentFrom = performance.now();
  const owed = Math.floor(((performance.now() - silentFrom) / 1000) * RATE / FRAMES) - silentTaken;
  const last = player.skip(owed);
  silentTaken += Math.max(owed, 0);   // buffers that were not there in time are not made up
  show(last?.screens.at(-1));
}, 40);

function offer() { button.hidden = !muted && player.running(); }
player.onstatechange = offer;
button.onclick = () => player.mute(false);
player.resume();                       // muted, so a browser lets it start by itself
offer();
