// The firmware owns the UI. This worker supplies the Arduino clock, GPIO
// edges and transport fixtures while Asyncify yields during blocking waits.
import createFirmware from './firmware.mjs';

const POWER = 1, BOOT = 2;
const pins = { [POWER]: 18, [BOOT]: 0, alarm: 5 };
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
let image, scene, busy = false, requested = null;
let lightWake, interrupt = false, next = 0;
let edgeTail = Promise.resolve(), lastEdge = 0;
const hw = {
  epoch: 0,
  keys: 0,
  frame(kind, bits, pulses, mismatch, faded) {
    const transfer = [bits.buffer];
    if (pulses) transfer.push(pulses.buffer);
    postMessage({ type: 'frame', kind, bits, pulses, mismatch, faded, time: hw.epoch }, transfer);
  },
  async wait(ms, light) {
    // Key timing stays at human speed even if the scenario runs at 300x.
    const t = performance.now();
    if (light) {
      if (!hw.keys) await new Promise(resolve => {
        const timer = setTimeout(resolve, ms);
        lightWake = () => { clearTimeout(timer); resolve(); };
      });
      lightWake = undefined;
      ms = Math.min(ms, Math.round(performance.now() - t));
    } else {
      await sleep(ms);
    }
    const edge = interrupt;
    interrupt = false;
    return ms * 2 + Number(edge);
  },
};

function fail(err) {
  postMessage({ type: 'error', detail: String(err?.stack || err) });
}

async function pump() {
  if (!image || !scene || busy || requested === null) return;
  busy = true;
  const pin = requested;
  requested = null;
  interrupt = false;
  postMessage({ type: 'awake', pin });
  try {
    await image.ccall('wakeBadge', null, ['string', 'number'], [JSON.stringify(scene), pin], {async: true});
  } catch (err) {
    fail(err);
    return;
  }
  busy = false;
  if (next && hw.epoch >= next && requested === null) requested = pins.alarm;
  pump();
}

// A synthetic click can have both edges in one browser turn. Keep each
// contact and release stable past the same 20 ms filter as the real keys.
function edge(key, down) {
  edgeTail = edgeTail.then(async () => {
    const gap = (down ? 42 : 55) - (performance.now() - lastEdge);
    if (gap > 0) await sleep(gap);
    lastEdge = performance.now();
    if (down) {
      hw.keys |= key;
      if (key === POWER) interrupt = true;
      if (!busy) requested = pins[key];
    } else hw.keys &= ~key;
    lightWake?.();
    pump();
  }).catch(fail);
}

self.onmessage = ({ data }) => {
  switch (data.type) {
    case 'load':
      scene = data.scene;
      scene.fast = new URL(self.location).searchParams.has('fast');  // only for web/test.cjs
      hw.epoch = data.epoch;
      requested = -1;
      break;
    case 'time':
      hw.epoch = data.epoch;
      if (data.force || (!busy && next && hw.epoch >= next)) requested = pins.alarm;
      lightWake?.();
      break;
    case 'key':
      edge(data.key === 'power' ? POWER : BOOT, data.down);
      return;
    case 'environment':
      Object.assign(scene, data.patch);
      if (data.repaint) requested = pins.alarm;
      break;
  }
  pump();
};

hw.report = state => {
  next = state.next;
  if (state.installed) {
    scene.update = false;
    requested = -1;
  }
  if (state.rejoined) scene.wifi = true;
  postMessage(state);
};

createFirmware({ hw, onAbort: fail }).then(module => {
  image = module;
  pump();
}).catch(fail);
