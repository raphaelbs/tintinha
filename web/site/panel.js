// The worker sends the original GFX framebuffer and the drive levels from
// test/sim/GxEPD2_BW.h. How the ink answers was measured on a video of a badge
// running Settings > Screen & sound > Test screen > Ink: see web/README.md.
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

// What a pulse leaves of the way to black or to white, for a short one and for a
// partial refresh, and the brightness of each amount of white ink on a screen.
const REST = { black: [.2, .01], white: [.28, .02] };
const shade = Float32Array.from({ length: 256 }, (_, i) => (i / 255) ** (1 / 2.2));

// The 3D case shows this same canvas on its display.
function painted() { screen.dispatchEvent(new Event('paint')); }

function pixel(frame, i) {
  // Adafruit stores the left pixel in the high bit. The driver counts low bit first.
  const white = frame.bits[i >> 3] & (128 >> (i & 7));
  if (!paper) return white ? 255 : 0;
  const ink = frame.ink[i] / 65535, end = Number(!!white);
  const settled = !frame.faded && (!frame.pulses || frame.pulses[i ^ 7] === 8 * end);
  // Exaggerate only what is left once a pixel should have arrived.
  const v = settled ? end + ghost * (ink - end) : ink;
  return shade[Math.max(0, Math.min(255, Math.round(255 * v)))];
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
  // Each frame keeps its own ink, so the slider can go back to any of them.
  frame.ink = new Uint16Array(40000);
  for (let i = 0; i < 40000; i++) {
    const mask = 128 >> (i & 7), white = frame.bits[i >> 3] & mask;
    let ink = prev ? prev.ink[i] / 65535 : Number(!!white);
    if (!prev || !frame.kind) ink = Number(!!white);  // a full refresh forgets everything
    else {
      const was = prev.pulses ? prev.pulses[i ^ 7] : prev.bits[i >> 3] & mask ? 8 : 0;
      const now = frame.pulses ? frame.pulses[i ^ 7] : white ? 8 : 0;
      const partial = Number(frame.kind === 1);
      if (now < was) ink *= REST.black[partial];
      else if (now > was) ink = 1 - (1 - ink) * REST.white[partial];
      // More ink is lost toward the right edge.
      else if (frame.faded && !white) ink = Math.max(ink, .13 + .0016 * (i % 200));
    }
    frame.ink[i] = 65535 * ink;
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
  ghost = Number(e.target.value) / 25;
  $('strength').textContent = '×' + ghost;
  setPaper(true);
};
$('strength').textContent = '×' + ghost;
