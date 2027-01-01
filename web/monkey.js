// SPDX-License-Identifier: GPL-3.0-or-later
// The cymbal monkey of both pages: art/monkey.svg, clashing on the hats, cymbals
// and noise that are heard.
const beats = [];                      // the cymbal hits, { time, bpm } on the audio context's clock, oldest first
window.radioOpening = 1;               // 0 = the cymbals meet, 1 = open

// art/monkey.svg; its head comment says how the arms move: by whole pixels of the drawing's grid.
const pose = (opening) => {
  window.radioOpening = opening;
  const out = Math.round(9 * opening), up = Math.round(2 * opening);
  document.getElementById('arm-left')?.setAttribute('transform', `translate(${-out} ${-up})`);
  document.getElementById('arm-right')?.setAttribute('transform', `translate(${out} ${-up})`);
};
const loadMonkey = (element, fail) =>
  fetch('monkey.svg').then((r) => (r.ok ? r.text() : Promise.reject(new Error(r.status)))).then((svg) => {
    element.innerHTML = svg.slice(svg.indexOf('<svg'));
    pose(window.radioOpening);
  }).catch((e) => fail(`monkey.svg: ${e.message}`));

// As radio::BeatClock::opening (src/core/beat.h), in seconds: the cymbals meet on each hit.
const opening = (heard) => {
  while (beats.length > 1 && beats[1].time <= heard) beats.shift();
  if (!beats.length) return 1;
  const past = beats[0].time <= heard ? beats[0] : null;
  const next = past ? beats[1] : beats[0];
  const beat = 60 / (past ?? next).bpm;
  const span = past && next ? Math.min(next.time - past.time, beat) : beat;
  const distance = Math.min(past ? heard - past.time : beat, next ? next.time - heard : beat);
  if (distance <= 1 / 120) return 0;   // one picture of a 60 Hz screen shows them met
  return Math.sin(Math.PI * Math.min(distance / span, 0.5));
};
