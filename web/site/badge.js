import { t } from './i18n.js';
import { capture, clearFrames, live } from './panel.js';

const $ = id => document.getElementById(id);
const device = document.querySelector('.device');
const storageKey = 'tintinha.settings.1';
const down = new Map();
let worker, storage, timer, audio, gain, audioStart = 0, sound = false, lastChime = -Infinity;

export function icon(el, name) {
  el.querySelector('use').setAttribute('href', 'icons.svg#' + name);
}

export function notice(text, ms = 3300) {
  clearTimeout(timer);
  $('notice').hidden = false;
  $('notice').textContent = text;
  timer = setTimeout(() => { $('notice').hidden = true; }, ms);
}

export function resetSettings() {
  storage = undefined;
  try { localStorage.removeItem(storageKey); } catch { /* Private browsing. */ }
}

// A preset is a fresh fictional calendar. Ending or ignoring a call should
// survive a sync, but it must be possible to replay that scenario without a
// factory reset.
export function resetOccurrences() {
  if (!storage) return;
  delete storage.ended;
  delete storage.choices;
}

// The buttons keep their names while their jobs follow the badge's screen.
const names = { boot: 'Plic', power: 'Ploc' };
function label(key, tap, hold) {
  tap = t(tap);
  hold = hold && t(hold);
  $(key).querySelector('b').textContent = tap;
  $(key).querySelector('b').classList.toggle('long', tap.length > 8);
  $(key + '-hold').textContent = hold ? ' · ' + t('hold: {job}', { job: hold }) : '';
  $(key).title = hold ? t('Hold: {job}', { job: hold }) : '';
  $(key).setAttribute('aria-label', `${names[key]}: ${tap}` + (hold ? '. ' + t('Hold: {job}', { job: hold }) : ''));
}

export function send(message) {
  worker?.postMessage(message);
}

try { storage = JSON.parse(localStorage.getItem(storageKey)); } catch { /* Use defaults. */ }

export function load(scene, epoch, onSleep) {
  clearTimeout(timer);
  $('notice').hidden = true;
  worker?.terminate();
  down.clear();
  device.querySelectorAll('.pressed').forEach(key => key.classList.remove('pressed'));
  clearFrames();
  stopSound();
  device.dataset.state = 'loading';
  $('sync').textContent = '';
  const fail = err => {
    console.error(err);
    device.dataset.state = 'error';
    $('loading').hidden = false;
    $('loading').textContent = t('Badge stopped. Reload to try again.');
  };
  worker = new Worker(new URL('./worker.js' + (new URLSearchParams(location.search).has('fast') ? '?fast' : ''), import.meta.url), { type: 'module' });
  worker.onerror = fail;
  worker.onmessage = ({ data }) => {
    switch (data.type) {
      case 'awake':
        device.classList.add('awake');
        device.dataset.state = 'awake';
        break;
      case 'frame':
        $('loading').hidden = true;
        capture(data);
        break;
      case 'audio':
        playSound(data.mono);
        // Chunks of one chime arrive back to back. Explain a silent one once.
        if (!sound && performance.now() - lastChime > 700) notice(t('The badge is chiming. Turn on sound to hear it.'));
        lastChime = performance.now();
        break;
      case 'keys':
        for (const key of ['boot', 'power']) label(key, ...data[key]);
        break;
      case 'phone':
        notice(t('No need to scan. A fictional phone answers in a few seconds.'), 5000);
        break;
      case 'connecting':
        $('sync').textContent = t('Connecting…');
        break;
      case 'disconnected':
        $('sync').textContent = t('Connection closed');
        break;
      case 'sleep':
        device.classList.remove('awake');
        device.dataset.state = 'sleep';
        $('version').textContent = 'v' + data.version;
        storage = data.storage;
        try { localStorage.setItem(storageKey, JSON.stringify(storage)); } catch {
          notice(t('Browser storage is off. Changes will last until you reload.'));
        }
        if (data.installed) notice(t('Simulated update complete. The demo keeps its original firmware.'));
        if (data.synced) {
          const message = data.error ? t('Sync failed') + ' · ' + data.error : t('Sync complete');
          if (data.error) notice(message);
          $('sync').textContent = message;
        }
        onSleep(data);
        break;
      case 'error':
        fail(data.detail);
    }
  };
  send({ type: 'load', scene: { ...scene, storage }, epoch });
}

// The badge writes 32 kHz stereo I²S. Both channels carry the same sample.
// Schedule incoming chunks on the audio clock so small worker delays are inaudible.
function playSound(mono) {
  if (!sound || !audio || audio.state !== 'running') return;
  const buffer = audio.createBuffer(1, mono.length, 32000);
  const values = buffer.getChannelData(0);
  for (let i = 0; i < values.length; i++) values[i] = mono[i] / 32768;
  const node = audio.createBufferSource();
  node.buffer = buffer;
  node.connect(gain);
  audioStart = Math.max(audio.currentTime + .025, audioStart);
  node.start(audioStart);
  audioStart += buffer.duration;
}

function stopSound() {
  if (!audio) return;
  gain?.disconnect();
  gain = audio.createGain();
  gain.gain.value = .4;
  gain.connect(audio.destination);
  audioStart = 0;
}

$('sound').onclick = async () => {
  if (!sound) {
    try {
      audio ||= new AudioContext();
      await audio.resume();
    } catch {
      notice(t('Sound is unavailable in this browser.'));
      return;
    }
  }
  stopSound();
  sound = !sound;
  $('sound').setAttribute('aria-pressed', sound);
  $('sound').title = t(sound ? 'Mute' : 'Turn sound on');
  icon($('sound'), sound ? 'sound' : 'mute');
};

export function press(key, source) {
  if (down.has(key)) return;
  live();
  down.set(key, source);
  $(key).classList.add('pressed');
  send({ type: 'key', key, down: true });
}

export function release(key, source) {
  if (down.get(key) !== source) return;
  down.delete(key);
  $(key).classList.remove('pressed');
  send({ type: 'key', key, down: false });
}

for (const key of ['power', 'boot']) {
  const el = $(key);
  el.onpointerdown = event => {
    if (event.button !== 0) return;
    el.setPointerCapture(event.pointerId);
    press(key, event.pointerId);
  };
  el.onpointerup = el.onpointercancel = el.onlostpointercapture =
    event => release(key, event.pointerId);
  el.oncontextmenu = event => event.preventDefault();
  // Keyboard and assistive-technology activation without pointer events.
  el.onclick = event => {
    if (!event.detail) {
      press(key, 'click');
      release(key, 'click');
    }
  };
}

// A checkbox or slider has no use for P or B, so they keep driving the badge.
const typing = 'select,textarea,[contenteditable],input:not([type=checkbox],[type=range])';
const shortcuts = { p: 'power', b: 'boot', arrowup: 'boot', arrowdown: 'power' };
addEventListener('keydown', event => {
  if (event.key === 'Escape' && document.body.classList.contains('zoomed')) zoom(false);
  if (event.metaKey || event.ctrlKey || event.altKey || document.querySelector('dialog[open]') ||
      event.target.closest(typing) || (/^Arrow(Up|Down)$/.test(event.key) && event.target.closest('input'))) return;
  const key = shortcuts[event.key.toLowerCase()];
  if (key) {
    event.preventDefault();
    if (!event.repeat) press(key, event.code);
  }
});
addEventListener('keyup', event => {
  for (const key of down.keys()) release(key, event.code);
});
addEventListener('blur', () => {
  for (const [key, source] of down) release(key, source);
});

function zoom(value) {
  document.body.classList.toggle('zoomed', value);
  const label = t(value ? 'Exit enlarged view' : 'Enlarge display');
  $('zoom').title = label;
  $('zoom').setAttribute('aria-label', label);
  $('zoom').setAttribute('aria-pressed', value);
  document.querySelector('aside').inert = document.querySelector('header').inert = value;
  icon($('zoom'), value ? 'shrink' : 'enlarge');
}
$('zoom').onclick = () => zoom(!document.body.classList.contains('zoomed'));
