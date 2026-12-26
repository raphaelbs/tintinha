// The real firmware draws every screen of the start page, in the visitor's
// language. One badge stays awake to be played with. Short-lived ones pose
// for the other scenes, one at a time.
import { language } from './i18n.js';
import { scenario } from './scenes.js';

function badge(name, on, early = 0) {
  const { epoch, scene } = scenario(name);
  const worker = new Worker(new URL('./worker.js' + (new URLSearchParams(location.search).has('fast') ? '?fast' : ''), import.meta.url), { type: 'module' });
  worker.onerror = event => on.error?.(event);
  worker.onmessage = ({ data }) => on[data.type]?.(data);
  worker.postMessage({ type: 'load', epoch: epoch - early, scene: { ...scene, language, birdsong: true } });
  return worker;
}

const press = (worker, key, down) => worker.postMessage({ type: 'key', key, down });
const shots = {}, chimes = {};
let queue = Promise.resolve();

// The badge that answers to Plic and Ploc.
let mine, watch = {};
export function awake(handlers = {}) {
  watch = handlers;
  mine ||= badge('morning', {
    frame: ({ bits }) => { mine.bits = bits; watch.frame?.(bits); },
    keys: data => { mine.jobs = data; watch.keys?.(data); },
    audio: ({ mono }) => watch.audio?.(mono),
    sleep: () => { mine.first?.(mine.bits); },
    error: () => { mine.fail?.(); watch.error?.(); },
  });
  if (mine.jobs) watch.keys?.(mine.jobs);
  return mine;
}
export const key = (name, down) => press(awake(watch), name, down);

// These start a minute early. The alarm of the badge then wakes it on time, so
// it chimes like it would on a desk.
const alarms = ['reminder', 'start'];

function take(name) {
  // The question about a finished meeting comes from pressing Ploc during one.
  const asked = name === 'over';
  const due = alarms.includes(name);
  const played = [];
  return new Promise((resolve, reject) => {
    let bits, timer, asking = false, rung = false;
    const done = (finish, value) => { clearTimeout(timer); worker.terminate(); finish(value); };
    const worker = badge(asked ? 'meeting' : name, {
      audio: ({ mono }) => played.push(mono),
      frame: data => {
        bits = data.bits;
        if (!asking) return;
        clearTimeout(timer);
        timer = setTimeout(() => done(resolve, bits), 700);
      },
      sleep: () => {
        if (due && !rung) {
          rung = true;
          played.length = 0;  // waking up a minute early can ring for something else
          return worker.postMessage({ type: 'time', epoch: scenario(name).epoch });
        }
        if (!asked) {
          chimes[name] = Int16Array.from(played.flatMap(chunk => [...chunk]));
          return done(resolve, bits);
        }
        if (asking) return;
        asking = true;
        press(worker, 'power', true);
        setTimeout(() => press(worker, 'power', false), 80);
      },
      error: () => done(reject, Error('The badge did not wake up')),
    }, due ? 60 : 0);
    timer = setTimeout(() => done(reject, Error('The badge took too long')), 20000);
  });
}

// What the badge played while it posed, once shot() has resolved.
export const chime = name => chimes[name];

export function shot(name) {
  return shots[name] ||= name === 'morning'
    ? new Promise((resolve, reject) => {
      const worker = awake(watch);
      worker.first = resolve;
      worker.fail = () => reject(Error('The badge did not wake up'));
    })
    : queue = queue.catch(() => {}).then(() => take(name));
}
