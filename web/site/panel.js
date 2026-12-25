// Paints the frames the worker sends. How ink looks comes with the panel's library,
// in lib/epaper154/sim/ink.js, which build.sh puts next to this file.
import { settle, brightness } from './ink.js';
import { t } from './i18n.js';

const $ = id => document.getElementById(id);
const screen = document.querySelector('canvas');
const ctx = screen.getContext('2d', { alpha: false });
const image = ctx.createImageData(200, 200);
const names = ['Full refresh', 'Partial refresh', 'Short drive', 'Hold'];
const reduce = matchMedia('(prefers-reduced-motion: reduce)');
const history = [];
let frozen, index, blink, paper = true;
let ghost = Number($('ghost').value) / 25;  // 1 is what the video shows

// The 3D case shows this same canvas on its display.
function painted() { screen.dispatchEvent(new Event('paint')); }

function pixel(frame, i) {
  if (paper) return brightness(frame, i, ghost);
  return frame.bits[i >> 3] & (128 >> (i & 7)) ? 255 : 0;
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
  settle(frame, prev);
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
  ghost = Number(e.target.value) / 25;
  $('strength').textContent = '×' + ghost;
  setPaper(true);
};
$('strength').textContent = '×' + ghost;
