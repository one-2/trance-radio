// SPDX-License-Identifier: GPL-3.0-or-later
// The cymbal monkey of both pages: art/monkey.svg, clapping on the beats that are heard.
const beats = [];                      // { time, bpm } on the audio context's clock, oldest first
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

// As radio::BeatClock::opening (src/core/beat.h), in seconds: the cymbals meet on each beat.
const opening = (heard) => {
  while (beats.length > 1 && beats[1].time <= heard) beats.shift();
  if (!beats.length || beats[0].time > heard) return 1;
  const period = beats.length > 1 ? beats[1].time - beats[0].time : 60 / beats[0].bpm;
  const phase = (heard - beats[0].time) / period;
  return phase < 1 ? Math.sin(Math.PI * phase) : 0;
};
