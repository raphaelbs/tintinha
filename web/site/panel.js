// The worker sends the original GFX framebuffer and the 0–8 drive levels
// from test/sim/GxEPD2_BW.h. Only the persistence of ink is illustrative.
import { t } from './i18n.js';

const $ = id => document.getElementById(id);
const screen = document.querySelector('canvas');
const ctx = screen.getContext('2d', { alpha: false });
const image = ctx.createImageData(200, 200);
const names = ['Full refresh', 'Partial refresh', 'Short drive', 'Hold'];
const reduce = matchMedia('(prefers-reduced-motion: reduce)');
const history = [];
let frozen, index, blink, paper = true;
let ghost = Number($('ghost').value) / 100;

// The 3D case shows this same canvas on its display.
function painted() { screen.dispatchEvent(new Event('paint')); }

function pixel(frame, i) {
  // Adafruit stores the left pixel in the high bit. The driver counts low bit first.
  const white = frame.bits[i >> 3] & (128 >> (i & 7));
  if (!paper) return white ? 255 : 0;
  const drive = frame.pulses ? frame.pulses[i ^ 7] / 8 : Number(!!white);
  return drive + ghost * (frame.trail[i] / 255 - drive);
}

function paint() {
  clearTimeout(blink);
  const list = frozen || history;
  if (!list.length) return;
  const pos = frozen ? index : list.length - 1;
  const frame = list[pos];
  const rgba = image.data;
  for (let i = 0; i < 40000; i++) {
    const v = pixel(frame, i);
    rgba[i * 4] = paper ? 27 + 194 * v : v;
    rgba[i * 4 + 1] = paper ? 31 + 193 * v : v;
    rgba[i * 4 + 2] = paper ? 32 + 178 * v : v;
    rgba[i * 4 + 3] = 255;
  }
  ctx.putImageData(image, 0, 0);
  painted();
  screen.dataset.frame = frame.id;
  screen.dataset.refresh = names[frame.kind];
  screen.dataset.mismatch = frame.mismatch;
  $('scrubber').max = list.length;
  $('scrubber').value = pos + 1;
  $('counter').textContent = t('Frame {n} of {total}', { n: pos + 1, total: list.length });
  $('phase').textContent = t(names[frame.kind]);
  $('scan').textContent = frame.kind === 0 ? t('A full refresh resets the simulated ink.')
    : frame.mismatch ? t('{n} pixels differ from the drawing.', { n: frame.mismatch })
      : t('The controller target matches the drawing.');
  $('previous').disabled = pos === 0;
  $('next').disabled = pos === list.length - 1;
  $('live').disabled = !frozen;
  $('live').textContent = t(frozen ? 'Go live' : 'Live');
}

export function capture(frame) {
  const prev = history.at(-1);
  frame.id = (prev?.id || 0) + 1;
  frame.trail = new Uint8ClampedArray(40000);
  // Keep a separate history so the slider can compare the same scan at
  // different strengths. A full refresh discards accumulated residuals.
  // Inking an area and going straight back to the same picture, both at regular
  // strength, is how the badge cleans up. On a real panel that removed a trace.
  const before = history.at(-2);
  const cleaned = frame.kind === 1 && prev?.kind === 1 &&
    (prev.bits.every(b => !b) || before?.bits.every((b, i) => b === frame.bits[i]));
  for (let i = 0; i < 40000; i++) {
    const drive = frame.pulses ? frame.pulses[i ^ 7] / 8
      : Number(!!(frame.bits[i >> 3] & (128 >> (i & 7))));
    const wiped = cleaned && (prev.bits[i >> 3] ^ frame.bits[i >> 3]) & (128 >> (i & 7));
    const persistence = !prev || !frame.kind || wiped ? 0 : frame.kind === 2 ? .86 : .45;
    frame.trail[i] = 255 * drive * (1 - persistence) + (prev?.trail[i] || 0) * persistence;
  }
  history.push(frame);
  if (history.length > 200) history.shift();
  if (frozen) return;
  clearTimeout(blink);
  if (frame.kind === 0 && prev && paper && !reduce.matches) {
    // The worker independently waits for BUSY. Never delay a button event.
    ctx.fillStyle = '#363b3b';
    ctx.fillRect(0, 0, 200, 200);
    painted();
    blink = setTimeout(() => {
      ctx.fillStyle = '#dde0d2';
      ctx.fillRect(0, 0, 200, 200);
      painted();
      blink = setTimeout(paint, 135);
    }, 115);
  } else paint();
}

export function clearFrames() {
  clearTimeout(blink);
  history.length = 0;
  frozen = undefined;
  delete screen.dataset.frame;
}

export function live() {
  if (!frozen) return;
  frozen = undefined;
  paint();
}

function inspect(position) {
  if (!history.length) return;
  if (!frozen) frozen = history.slice();
  index = Math.min(frozen.length - 1, Math.max(0, position));
  paint();
}

function setPaper(value) {
  paper = value;
  $('ideal').setAttribute('aria-pressed', !paper);
  $('paper').setAttribute('aria-pressed', paper);
  paint();
}

$('scrubber').oninput = e => inspect(Number(e.target.value) - 1);
$('previous').onclick = () => inspect((frozen ? index : history.length - 1) - 1);
$('next').onclick = () => inspect(index + 1);
$('live').onclick = live;
$('ideal').onclick = () => setPaper(false);
$('paper').onclick = () => setPaper(true);
$('ghost').oninput = e => {
  ghost = Number(e.target.value) / 100;
  $('strength').textContent = e.target.value + '%';
  setPaper(true);
};
$('strength').textContent = $('ghost').value + '%';
