// The start page. She is the menu, tells a day in six scenes and answers to
// her own buttons. The 3D model and the firmware are the simulator's.
import { t } from './i18n.js';
import { awake, chime, key, shot } from './takes.js';
import * as sound from './sound.js';

const $ = id => document.getElementById(id);
const stage = $('stage');
const box = $('model');
const reduce = matchMedia('(prefers-reduced-motion: reduce)');
const clamp = (value, low, high) => Math.min(high, Math.max(low, value));
const lerp = (from, to, k) => from + (to - from) * k;

// view: camera angles in degrees, millimeters that fit the height, camera height.
// Each scene opens wide enough to see her desk, then moves in to her display.
// place: what the desk looks like by then. meet: Rabisco introduces himself in the
// middle of the scene.
const day = [
  { time: 585, shot: 'morning', say: 'Hi! I’m Tintinha. I help you never miss a meeting.', meet: 'And this is Rabisco! He sings to remind you.', seconds: 12, view: [16, 80, 98, 6], sky: 'dawn', sun: [.68, .06], place: 'morning', wide: [14, 70, 400, 50] },
  { time: 590, shot: 'reminder', ring: 'Tweet-tweet!', say: 'Psst! Your meeting starts in 10 minutes.', view: [-6, 80, 100, 4], sky: 'dawn', sun: [.7, .05], place: 'reminder', wide: [-14, 72, 210, 18] },
  { time: 600, shot: 'start', ring: 'Tweedle-dee!', say: 'Your meeting has started. Anyone passing by can see that you’re busy.', view: [-4, 82, 104, 4], sky: 'noon', sun: [.76, .04], place: 'call', wide: [18, 72, 330, 40] },
  { time: 608, shot: 'meeting', then: 'over', say: 'Did the meeting end early? Press Ploc and I’ll show that you’re free.', view: [40, 78, 80, -2], sky: 'noon', sun: [.8, .04], place: 'done', wide: [34, 70, 230, 26] },
  { time: 870, shot: 'free', say: 'You have no more meetings this afternoon. Enjoy it!', view: [10, 82, 98, 4], sky: 'dusk', sun: [.9, .1], place: 'free', wide: [-16, 70, 340, 40] },
  { time: 1395, shot: 'night', say: 'It’s late, so I’m going to sleep too. See you tomorrow!', view: [4, 80, 112, 8], sky: 'night', place: 'night', wide: [10, 72, 390, 56] },
];
const seconds = 8;  // time to read the longest balloon
// at: the point each name is tied to, in the axes of the case CAD.
const spots = [
  { name: 'The screen', at: [-13.5, 34, 4.6], side: -1, lift: -.05, view: [6, 87, 46, -4], shot: 'morning', say: 'No glare, always in sight.' },
  { name: 'Plic and Ploc', at: [22.6, 14.7, -1.6], side: 1, lift: .02, view: [58, 80, 47, -13], shot: 'over', say: 'Ploc confirms. Plic opens the menu.' },
  { name: 'The back', at: [20, 47, -3], side: 1, lift: -.09, view: [205, 80, 75, 0], shot: 'free', say: 'Clip me to your pocket!', light: 'back' },
  { name: 'Inside', at: [-20.6, 8, -2], side: -1, lift: .03, view: [32, 68, 75, 0], shot: 'morning' },
];
const swap = [
  [.16, 'I come in a white case.'], [.43, 'Take it off, keep the rest.'], [.6, 'You reuse all of this!'],
  [.97, 'Print the drop and move me in.'], [2, 'Ta-da! New outfit.'],
];
let mode, zooming, playing, elapsed = 0, step = 0, running = false, timer, typing, ticking, minutes = 585;
let body;  // the 3D model, once it is ready
let sky = { x: .06, y: .08, sun: true };

/* Paper: 200 × 200 bits from the firmware */
const ink = $('paper').getContext('2d');
let wanted;
function paint(bits) {
  const image = ink.createImageData(200, 200);
  for (let i = 0; i < 40000; i++) {
    const white = bits[i >> 3] & 128 >> (i & 7);
    image.data.set(white ? [221, 224, 210, 255] : [27, 31, 32, 255], i * 4);
  }
  ink.putImageData(image, 0, 0);
  body?.repaint();
}
async function show(name) {
  wanted = name;
  try {
    const bits = await shot(name);
    if (wanted !== name) return false;
    paint(bits);
    return true;
  } catch (error) {
    console.warn(error);
  }
}

/* Sound, and the same in writing */
// One word pops up beside her for every group of notes, also when she is muted.
let ringing = [];
function silence() {
  sound.hush();
  ringing.forEach(clearTimeout);
  ringing = [];
  $('rings').replaceChildren();
}
// `short` keeps only the first group.
function ring(name, word, short) {
  let mono = chime(name);
  if (!mono?.length) return;
  silence();
  if (short) mono = mono.slice(0, Math.ceil(sound.beats(mono)[0][1] * 32000));
  sound.play(mono);
  const beats = sound.beats(mono);
  body.sing(beats);
  ringing = beats.map(([at], i) => setTimeout(() => {
    const note = document.createElement('b');
    note.textContent = t(word);
    note.className = 'ring-' + i % 3;
    $('rings').append(note);
    note.onanimationend = () => note.remove();
  }, at * 1000));
}
function speaker() {
  const on = sound.audible(), sign = 'icons.svg#' + (on ? 'sound' : 'mute');
  $('tip').textContent = t(on ? 'Sound on' : 'Sound off');
  $('sound').setAttribute('aria-pressed', on);
  $('sound').title = t(on ? 'Mute' : 'Turn sound on');
  for (const id of ['sound', 'go']) $(id).querySelector('use').setAttribute('href', sign);
}

/* Balloon, clock and sky */
// Lines break evenly, then the balloon closes around the widest one.
function fit(text) {
  const bubble = $('bubble');
  const range = document.createRange();
  bubble.style.width = '';
  $('words').textContent = text;
  range.selectNodeContents($('words'));
  const lines = [...range.getClientRects()];
  if (!lines.length) return;
  const wide = Math.max(...lines.map(line => line.right)) - Math.min(...lines.map(line => line.left));
  bubble.style.width = Math.ceil(wide + 2 * parseFloat(getComputedStyle(bubble).paddingLeft) + 1) + 'px';
}
function speak(english) {
  const bubble = $('bubble');
  const text = english && t(english);
  clearInterval(typing);
  bubble.hidden = !text;
  $('said').textContent = text;
  if (!text) return;
  bubble.classList.remove('pop');  // the entrance would scale the measurement
  fit(text);
  bubble.classList.add('pop');
  if (reduce.matches) return;
  // Words still to come keep their place, so the balloon never changes size.
  const letters = [...text];
  let n = 0;
  const write = () => {
    const rest = document.createElement('i');
    rest.textContent = letters.slice(n).join('');
    $('words').replaceChildren(letters.slice(0, n).join(''), rest);
  };
  write();
  typing = setInterval(() => { n++; write(); if (n >= letters.length) clearInterval(typing); }, 32);
}
document.fonts?.ready.then(() => { if ($('said').textContent && reduce.matches) fit($('said').textContent); });

function clockTo(target) {
  const write = m => { $('clock').textContent = [m / 60, m % 60].map(n => String(Math.floor(n)).padStart(2, '0')).join(':'); };
  const from = minutes, start = performance.now();
  cancelAnimationFrame(ticking);
  $('clock').hidden = false;
  minutes = target;
  if (reduce.matches || from === target) return write(target);
  const run = now => {
    const k = clamp((now - start) / 1100, 0, 1);
    write(Math.round(lerp(from, target, 1 - (1 - k) ** 3)));
    if (k < 1) ticking = requestAnimationFrame(run);
  };
  run(start);
}

const stacked = () => stage.clientWidth < 968;
// No star sits behind the clock, the moon or the balloon.
const taken = (x, y) => (x < 50 && y < 22) || (x > 32 && x < 88 && y > 9 && y < 45) || (x > 82 && y < 17);
$('stars').innerHTML = Array.from({ length: 44 }, (_, i) => [i * 61.8 % 100, i * 37.7 % 64, i % 5 ? 3 : 6, .35 + i % 3 * .25])
  .filter(([x, y]) => !taken(x, y))
  .map(([x, y, size, opacity]) => `<rect x="${x}%" y="${y}%" width="${size}" height="${size}" opacity="${opacity}"/>`).join('');
function orbs() {
  const put = (orb, x, y, on) => {
    orb.style.transform = `translate(${x * (stage.clientWidth - orb.clientWidth)}px, ${y * stage.clientHeight}px)`;
    orb.style.opacity = Number(on);
  };
  // Stacked, both stay beside the clock. The balloon needs the rest of the top.
  if (stacked()) {
    put($('sun'), .9 + sky.x * .06, .02, sky.sun);
    put($('moon'), .94, .03, !sky.sun);
  } else {
    put($('sun'), sky.x, sky.sun ? sky.y : 1.05, sky.sun);
    put($('moon'), .88, sky.sun ? 1.05 : .06, !sky.sun);
  }
}
function setSky(name, sun) {
  stage.dataset.sky = name;
  sky = { x: sun?.[0], y: sun?.[1], sun: !!sun };
  orbs();
  body?.light(name);
}
new ResizeObserver(() => { orbs(); body?.touch(); }).observe(stage);

/* Controls */
function controls(...ids) {
  for (const id of ['out', 'go', 'live', 'print', 'sound', 'play']) $(id).hidden = !ids.includes(id);
  $('live').className = 'go quiet';
}
function icon(on) {
  $('toggle').setAttribute('d', on ? 'M6 5h4v14H6zM14 5h4v14h-4z' : 'M7 4v16l13-8z');
  $('pause').setAttribute('aria-label', t(on ? 'Pause' : 'Continue'));
}
// Fills in blocks of 6 px, like the other pixels of the page.
function progress(total, current, part) {
  const bar = $('time');
  bar.hidden = false;
  while (bar.childElementCount > total) bar.lastChild.remove();
  while (bar.childElementCount < total) bar.append(document.createElement('i'));
  [...bar.children].forEach((piece, i) => {
    const full = i < current ? 1 : i > current ? 0 : clamp(part, 0, 1);
    piece.style.setProperty('--full', full === 1 ? '100%' : Math.round(piece.clientWidth * full / 6) * 6 + 'px');
  });
}
// Whoever touches the model wants to look around, so the story waits.
function wait() {
  if (mode !== 'day' || !running) return;
  running = false;
  icon(false);
}

function leave(next) {
  mode = next;
  stage.dataset.mode = next;
  stage.classList.toggle('menu', next === 'menu');
  clearTimeout(timer);
  clearTimeout(zooming);
  silence();
  playing = undefined;
  running = false;
  $('hello').hidden = next !== 'menu';
  $('time').hidden = true;
  $('clock').hidden = true;
  body?.leave();
}

function home() {
  leave('menu');
  controls('go', 'live');
  speak('');
  minutes = 585;
  show('morning');
  setSky('dawn', [.06, .08]);
  body?.look([21, 82, 76, 0], 4);
  body?.name(spots.map((spot, i) => ({ ...spot, label: t(spot.name), open: () => visit(i) })));
}

function visit(i) {
  const spot = spots[i];
  leave('spot');
  controls('out', spot.say ? '' : 'print');
  show(spot.shot);
  setSky('dawn', [.06, .08]);
  body.light(spot.light || 'dawn');
  body.look(spot.view, 3.2);
  if (spot.say) speak(spot.say);
  else unbox();
}

// The parts leave the white case and move into the drop.
function unbox() {
  let time = -.6, line;
  const tell = at => {
    const [, text] = swap.find(([until]) => at < until);
    if (text !== line) speak(line = text);
  };
  const at = reduce.matches ? .56 : 0;
  body.swap(at);
  tell(at);
  progress(1, 0, reduce.matches ? 1 : 0);
  if (reduce.matches) return;
  playing = dt => {
    time += dt;
    const now = clamp(time < 3.6 ? .56 * time / 3.6 : time < 6.2 ? .56 : .56 + .44 * (time - 6.2) / 4, 0, 1);
    progress(1, 0, (time + .6) / 10.8);
    body.swap(now);
    tell(now);
    if (now < 1) return;
    playing = undefined;
    body.look([18, 82, 75, 0], 3.2);
  };
}

function story(play) {
  const scene = day[step], end = step === day.length - 1, last = scene.seconds || seconds;
  leave('day');
  running = play && !end;
  elapsed = 0;
  controls('out', 'sound', end ? 'live' : 'play');
  if (end) $('live').className = 'go end';
  $('back').disabled = !step;
  $('tip').hidden = step > 0;
  icon(running);
  progress(day.length, step, end ? 1 : 0);
  const now = step;
  show(scene.shot).then(shown => { if (shown && scene.ring && mode === 'day' && step === now) ring(scene.shot, scene.ring); });
  speak(scene.say);
  clockTo(scene.time);
  setSky(scene.sky, scene.sun);
  body.place(scene.place);
  if (reduce.matches || !scene.wide) body.look(scene.view, 2.4);
  else {
    body.look(scene.wide, 3.2);
    zooming = setTimeout(() => body.look(scene.view, 1.9), 1900);
  }
  if (scene.then) timer = setTimeout(() => {
    body.press('power', true);
    show(scene.then);
    timer = setTimeout(() => body.press('power', false), 420);
  }, reduce.matches ? 0 : 3400);
  if (scene.meet) timer = setTimeout(async () => {
    speak(scene.meet);
    body.greet();
    await shot('reminder').catch(() => {});  // his song comes from that scene
    if (mode === 'day' && step === now) ring('reminder', 'Tweet-tweet!', true);
  }, 5600);
  if (!end) playing = dt => {
    if (!running) return;
    elapsed += dt;
    progress(day.length, step, elapsed / last);
    if (elapsed >= last) { step++; story(true); }
  };
}

const held = new Map();
function press(name, source) {
  if (mode !== 'live' || held.has(name)) return;
  held.set(name, source);
  body.press(name, true);
  key(name, true);
  speak('');
}
function release(source) {
  for (const [name, from] of held) if (from === source) {
    held.delete(name);
    body.press(name, false);
    key(name, false);
  }
}
function play() {
  leave('live');
  controls('out', 'sound');
  wanted = undefined;
  setSky('dawn', [.1, .5]);
  clockTo(585);
  body.look([24, 82, 74, 0], 4);
  body.name([['boot', 'Plic', 'plic', 20, -.03], ['power', 'Ploc', 'ploc', 9.5, .03]].map(([name, title, sign, y, lift]) => (
    { key: name, title, sign, at: [22.6, y, -1.65], side: 1, lift })));
  const badge = awake({
    // She may still be drawing after you leave.
    frame: bits => { if (mode === 'live') paint(bits); },
    audio: mono => { if (mode === 'live') sound.play(mono); },
    keys: data => {
      for (const name of ['boot', 'power']) body.job(name, t(data[name][0]));
    },
    error: () => { if (mode === 'live') speak('I can’t wake up here. Try the full simulator!'); },
  });
  if (badge.bits) paint(badge.bits);
  speak('Press Plic!');
}

$('go').onclick = async () => { if (await ready) { step = 0; story(!reduce.matches); } };
$('live').onclick = async () => { if (await ready) play(); else location.href = 'simulator.html'; };
$('sound').onclick = () => { sound.mute(sound.audible()); speaker(); };
speaker();
$('out').onclick = $('brand').onclick = home;
$('next').onclick = () => { step++; story(running); };
$('back').onclick = () => { step--; story(running); };
$('pause').onclick = () => { running = !running; icon(running); };
for (const type of ['pointerup', 'pointercancel']) addEventListener(type, event => release(event.pointerId));
addEventListener('blur', () => { for (const source of [...held.values()]) release(source); });
addEventListener('keyup', event => release(event.code));
addEventListener('keydown', event => {
  if (event.metaKey || event.ctrlKey || event.altKey) return;
  if (event.key === 'Escape' && mode !== 'menu') return home();
  const name = { b: 'boot', p: 'power' }[event.key.toLowerCase()];
  if (name && !event.repeat) press(name, event.code);
  body?.keyboard(event);
});

// Without WebGL she stays a picture, and Play opens the simulator.
async function start() {
  const probe = document.createElement('canvas').getContext('webgl2');
  probe?.getExtension('WEBGL_lose_context')?.loseContext();
  if (!probe) return false;
  try {
    const { create } = await import('./figure.js');
    body = await create({ stage, box, paper: $('paper'), reduce, stacked, press, release, wait, tick: dt => playing?.(dt), waiting: () => !!playing && (mode !== 'day' || running), mode: () => mode });
    stage.classList.add('ready');
    return true;
  } catch (error) {
    console.warn(error);
    return false;
  }
}
home();
const ready = start().then(on => {
  if (on) home();
  else $('go').hidden = true;
  // Later scenes pose while nobody is waiting for them.
  shot('morning').then(() => { for (const { shot: name, then } of day) for (const one of [name, then]) if (one) shot(one).catch(() => {}); }, () => {});
  return on;
});
