// What the badge plays, shared by the start page and the simulator. Sound is on
// until someone mutes it. Browsers stay silent before the first tap or key, so
// that one wakes the speaker.
const key = 'tintinha.sound';
let context, gain, next = 0, on = true;
try { on = localStorage.getItem(key) !== 'off'; } catch { /* Private browsing. */ }

export const audible = () => on;
export const awake = () => context?.state === 'running';

function wake() {
  if (!on || awake()) return;
  try {
    if (!context) {
      context = new AudioContext();
      hush();
    }
    context.resume().catch(() => {});
  } catch { /* No sound in this browser. The words still show. */ }
}
for (const type of ['pointerdown', 'pointerup', 'click', 'keydown']) addEventListener(type, wake, { capture: true });

// Stops what is playing and what was queued.
export function hush() {
  if (!context) return;
  gain?.disconnect();
  gain = context.createGain();
  gain.gain.value = .4;
  gain.connect(context.destination);
  next = 0;
}

export function mute(value) {
  on = !value;
  try { localStorage.setItem(key, on ? 'on' : 'off'); } catch { /* It lasts until you reload. */ }
  if (on) wake();
  else hush();
}

// The badge writes 32 kHz stereo I²S. Both channels carry the same sample.
// Chunks follow each other on the audio clock, so small delays are inaudible.
export function play(mono) {
  if (!on || !awake()) return;
  const buffer = context.createBuffer(1, mono.length, 32000);
  const values = buffer.getChannelData(0);
  for (let i = 0; i < values.length; i++) values[i] = mono[i] / 32768;
  const node = context.createBufferSource();
  node.buffer = buffer;
  node.connect(gain);
  next = Math.max(context.currentTime + .025, next);
  node.start(next);
  next += buffer.duration;
}

// When each group of notes begins and ends, in seconds. A fifth of a second of
// silence parts two groups.
export function beats(mono) {
  const window = 320, groups = [];
  let loudest = 1, quiet = 20;
  for (const value of mono) loudest = Math.max(loudest, Math.abs(value));
  for (let i = 0; i < mono.length; i += window) {
    let peak = 0;
    for (let j = i; j < Math.min(i + window, mono.length); j++) peak = Math.max(peak, Math.abs(mono[j]));
    if (peak < loudest * .06) { quiet++; continue; }
    if (quiet >= 20) groups.push([i / 32000]);
    groups.at(-1)[1] = (i + window) / 32000;
    quiet = 0;
  }
  return groups;
}
