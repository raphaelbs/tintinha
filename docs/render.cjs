// Rebuild the README from the native simulator. See SETUP.md for the two
// optional Node packages. Each panel pixel becomes a 2 x 2 square.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const { GifWriter, GifReader } = require('omggif');
const { PNG } = require('pngjs');

const [source, destination = __dirname] = process.argv.slice(2);
assert(source, 'Usage: node docs/render.cjs CAPTURES [DESTINATION]');
fs.mkdirSync(destination, { recursive: true });
const size = 400;

function pixels(name) {
  const file = fs.readFileSync(path.join(source, name + '.pbm'));
  assert.equal(file.subarray(0, 11).toString(), 'P4\n200 200\n');
  assert.equal(file.length, 5011);
  const frame = Buffer.alloc(size * size);
  for (let i = 0; i < 40000; ++i) {
    const color = file[11 + (i >> 3)] & (128 >> (i % 8)) ? 0 : 1;
    const p = 2 * (Math.floor(i / 200) * size + i % 200);
    frame[p] = frame[p + 1] = frame[p + size] = frame[p + size + 1] = color;
  }
  return frame;
}

function gif(name, sequence) {
  const bytes = Buffer.alloc(sequence.length * size * size);
  const writer = new GifWriter(bytes, size, size, { palette: [0, 0xffffff], loop: 0 });
  const frames = [];
  for (const [key, delay] of sequence) {
    const frame = pixels(key);
    // Most timeline ticks change just the bottom 36 rows of the panel.
    const last = frames.at(-1);
    const same = y => frame.subarray(y * size, (y + 1) * size).equals(last.subarray(y * size, (y + 1) * size));
    let top = 0, end = size;
    while (last && top < end - 1 && same(top)) ++top;
    while (last && end > top + 1 && same(end - 1)) --end;
    writer.addFrame(0, top, size, end - top, frame.subarray(top * size, end * size), { delay, disposal: 1 });
    frames.push(frame);
  }
  const file = bytes.subarray(0, writer.end());
  const reader = new GifReader(file);
  assert.equal(reader.numFrames(), frames.length);
  const rgba = Buffer.alloc(4 * size * size);
  frames.forEach((frame, i) => {
    reader.decodeAndBlitFrameRGBA(i, rgba);
    assert.equal(reader.frameInfo(i).delay, sequence[i][1]);
    for (let p = 0; p < frame.length; ++p) assert.equal(rgba[p * 4], 255 * frame[p]);
  });
  fs.writeFileSync(path.join(destination, name + '.gif'), file);
  console.log(name, frames.length, 'frames verified');
}

// GIF delays are in hundredths of a second. Pause at the four-hour
// boundary, the first fully visible block, nightfall and the reminder.
const evening = [['evening-free', 180]];
for (let m = 240; m >= 10; m -= 5) {
  const hold = { 240: 125, 210: 85, 150: 95, 115: 95, 10: 165 };
  evening.push(['evening-' + m, hold[m] || 15]);
}
gif('timeline', evening);

// Follow two 15-minute calls from 09:45 through 10:45. The badge wakes
// every five minutes and once per minute during each countdown.
const morning = [];
for (let m = 45; m <= 105; ++m) {
  const countdown = (m >= 50 && m < 60) || (m >= 80 && m < 90);
  if (!countdown && m % 5) continue;
  const hold = { 45: 135, 50: 95, 59: 75, 60: 135, 75: 130, 80: 80, 89: 70, 90: 115, 105: 190 };
  morning.push(['morning-' + m, hold[m] || (countdown ? 18 : 34)]);
}
gif('meetings', morning);
gif('sleep-sync', [['sleep-boot', 150], ['sleep-boot-calendar', 215], ['sleep-boot', 90]]);

for (const [name, prefix] of [['sincronizar', 'boot-0'], ['sincronizar-lembrete', 'boot-countdown-0']]) {
  const poses = Array.from({ length: 6 }, (_, i) => [prefix + '-' + i, i === 5 ? 180 : 12]);
  gif(name, [[prefix, 125], ...poses, [prefix, 85]]);
}

const carousel = [['drop3d-main-1', 110]];
let from = 1;
for (const target of [2, 3, 4, 3, 2, 1]) {
  const direction = target > from ? '-next-' : '-prev-';
  const key = 'drop3d-main-' + target;
  for (let i = 0; i < 5; ++i) carousel.push([key + direction + i, i === 4 ? 10 : 8]);
  carousel.push([key, target === 1 ? 55 : 110]);
  from = target;
}
gif('gota-3d', carousel);
gif('bateria', [['battery-0', 145], ['battery-1', 145], ['battery-2', 145], ['battery-0', 85]]);

const stills = {
  lembrete: 'ten-minutes', reuniao: 'busy', cansada: 'tired',
  morning: 'weather-0-6', afternoon: 'weather-1-1', night: 'weather-2-3',
  fome: 'hungry', sexta: 'friday', natal: 'christmas',
  animations: 'animations-on', 'meeting-over': 'confirm', pulso: 'tones-0', 'weather-settings': 'clima-on',
};
for (const [name, key] of Object.entries(stills)) {
  const image = new PNG({ width: size, height: size });
  pixels(key).forEach((bit, i) => image.data.writeUInt32BE(bit ? 0xffffffff : 0xff, i * 4));
  const encoded = PNG.sync.write(image, { colorType: 0 });
  assert.deepEqual(PNG.sync.read(encoded).data, image.data);
  fs.writeFileSync(path.join(destination, name + '.png'), encoded);
}
