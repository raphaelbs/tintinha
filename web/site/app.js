import { t, locale, language } from './i18n.js';
import { load, send, icon, resetOccurrences, resetSettings } from './badge.js';
import { scenario, seconds, end, iso, hhmm, midnight } from './scenes.js';
import { live } from './panel.js';

const $ = id => document.getElementById(id);
const all = selector => document.querySelectorAll(selector);
const titles = new Intl.DateTimeFormat(locale, { timeZone: 'UTC', weekday: 'long' });
const dates = new Intl.DateTimeFormat(locale, { timeZone: 'UTC', month: 'short', day: 'numeric', year: 'numeric' });
let scene, epoch, edit, tick, lastTick, key = 100;
let elapsed = 0, nextAlarm = 0;

function showClock() {
  const date = epoch * 1000;
  $('time').textContent = hhmm(epoch);
  $('time').dateTime = new Date(date).toISOString();
  $('date').textContent = titles.format(date) + '\n' + dates.format(date);
  const h = new Date(date).getUTCHours();
  const period = h >= 18 || h < 6 ? 20 : h < 12 ? 9 : 14;
  for (const button of all('[data-hour]')) {
    button.setAttribute('aria-pressed', Number(button.dataset.hour) === period);
  }
  icon(document.querySelector('.preset'), period === 20 ? 'moon' : scene.sky ? 'cloud' : 'sun');
}

function play(on) {
  clearInterval(tick);
  tick = undefined;
  if (on) {
    lastTick = performance.now();
    tick = setInterval(() => {
      const now = performance.now();
      // Fast-forward between RTC alarms. While the firmware draws, asks a
      // question or plays a chime, let it run in real time. A 2.36 s chime
      // at 300× would otherwise skip the start of a meeting 10 minutes away.
      const running = document.querySelector('.device').dataset.state !== 'sleep';
      const speed = running || (nextAlarm && epoch >= nextAlarm) ? 1 : Number($('speed').value);
      elapsed += Math.min(1000, now - lastTick) * speed;
      lastTick = now;
      if (elapsed < 1000) return;
      const step = Math.floor(elapsed / 1000);
      advance(nextAlarm > epoch ? Math.min(step, nextAlarm - epoch) : step, false);
      elapsed %= 1000;
    }, 100);
  }
  const label = t(on ? 'Pause' : 'Play');
  $('play').setAttribute('aria-label', label);
  $('play').title = label;
  icon($('play'), on ? 'pause' : 'play');
}

function advance(delta, force) {
  const previous = epoch;
  epoch = Math.min(epoch + delta, end);
  if (epoch === end) play(false);
  if (force) live();
  if (force || Math.floor(previous / 60) !== Math.floor(epoch / 60)) showClock();
  if (midnight(previous) !== midnight(epoch)) showMeetings();
  send({ type: 'time', epoch, force });
}

function showMeetings() {
  const list = $('meetings');
  list.replaceChildren();
  $('add').disabled = scene.events.length >= 48;
  for (const event of scene.events) {
    const li = document.createElement('li');
    const button = document.createElement('button');
    button.className = 'meeting';
    button.innerHTML = '<i class="dot"></i><span><strong></strong><small></small></span>' +
      '<svg aria-hidden="true"><use href="icons.svg#edit"/></svg>';
    button.querySelector('strong').textContent = event.t;
    const day = when => dates.format(when * 1000) + ' · ';
    const start = (iso(event.s) === iso(epoch) ? '' : day(event.s)) + hhmm(event.s);
    const finish = (iso(event.s) === iso(event.e) ? '' : day(event.e)) + hhmm(event.e);
    button.querySelector('small').textContent = `${start} – ${finish} · ${t('{n} min', { n: (event.e - event.s) / 60 })}`;
    button.setAttribute('aria-label', t('Edit {name}', { name: event.t }) + ', ' + button.querySelector('small').textContent);
    button.onclick = () => openEditor(event);
    li.append(button);
    list.append(li);
  }
  if (!list.children.length) {
    const item = document.createElement('li');
    item.textContent = t('No meetings scheduled.');
    list.append(item);
  }
}

function dialog(id) {
  play(false);
  $(id).showModal();
}

function openEditor(event) {
  edit = event;
  const start = event?.s || Math.min(Math.floor(epoch / 900 + 1) * 900, end - 59);
  $('editor-heading').textContent = t(event ? 'Edit meeting' : 'Add meeting');
  $('delete').hidden = !event;
  $('title').value = event?.t || '';
  $('event-date').value = iso(start);
  $('start').value = hhmm(start);
  $('duration').value = event ? (event.e - event.s) / 60 : 15;
  dialog('editor');
  $('title').focus();
}

function custom() {
  $('preset').value = 'custom';
  $('tip').textContent = t('Tap the time to change the date. Choose a scenario above to load a different calendar.');
}

function restart() {
  play(false);
  elapsed = 0;
  showClock();
  showMeetings();
  $('battery').value = scene.battery;
  $('percent').textContent = scene.battery + '%';
  for (const field of all('.switch input')) field.checked = scene[field.id];
  $('sky').value = scene.weather === false ? 'off' : scene.sky;
  $('temperature').value = scene.temperature;
  load({ ...scene, language }, epoch, result => {
    nextAlarm = result.next;
    scene.weather = result.weather;
    $('sky').value = scene.weather ? scene.sky : 'off';
    if (result.installed) scene.update = $('update').checked = false;
  });
}

function choose(name) {
  resetOccurrences();
  const preset = scenario(name);
  scene = preset.scene;
  epoch = preset.epoch;
  $('preset').value = name;
  $('tip').textContent = preset.tip;
  restart();
}

function saveEvents() {
  $('editor').close();
  scene.events.sort((a, b) => a.s - b.s);
  custom();
  restart();
}

$('add').onclick = () => openEditor();
$('event-form').onsubmit = event => {
  event.preventDefault();
  const s = seconds($('event-date').value, $('start').value);
  const meeting = edit || { k: key++, g: 2 };
  Object.assign(meeting, { s, e: s + Number($('duration').value) * 60, t: $('title').value.trim() });
  if (!edit) scene.events.push(meeting);
  saveEvents();
};
$('delete').onclick = () => {
  scene.events = scene.events.filter(item => item !== edit);
  saveEvents();
};
for (const button of all('[data-min]')) button.onclick = () => { $('duration').value = button.dataset.min; };

$('play').onclick = () => play(!tick);
for (const button of all('[data-jump]')) {
  button.onclick = () => advance(Number(button.dataset.jump) * 60, true);
}
$('clock').onclick = () => {
  $('new-date').value = iso(epoch);
  $('new-time').value = hhmm(epoch);
  dialog('clock-dialog');
};
$('clock-form').onsubmit = event => {
  event.preventDefault();
  epoch = seconds($('new-date').value, $('new-time').value);
  $('clock-dialog').close();
  custom();
  restart();
};

$('preset').onchange = event => choose(event.target.value);
for (const button of all('[data-hour]')) button.onclick = () => {
  epoch = midnight(epoch) + Number(button.dataset.hour) * 3600;
  custom();
  restart();
};
$('temperature').onchange = $('sky').onchange = () => {
  const field = $('temperature');
  if (!field.value || !field.checkValidity()) field.value = scene.temperature;
  scene.temperature = Number(field.value);
  scene.weather = $('sky').value !== 'off';
  if (scene.weather) scene.sky = Number($('sky').value);
  custom();
  restart();
};
$('battery').oninput = event => { $('percent').textContent = event.target.value + '%'; };
$('battery').onchange = event => {
  scene.battery = Number(event.target.value);
  custom();
  restart();
};
for (const field of all('.switch input')) field.onchange = () => {
  scene[field.id] = field.checked;
  if (field.id === 'charging') {
    custom();
    restart();
  } else {
    $('sync').textContent = t('Ready for the next sync.');
    send({ type: 'environment', patch: { [field.id]: field.checked } });
  }
};

// After a mouse or touch choice, hand P and B back to the badge. Someone
// browsing the options with the keyboard keeps their place.
for (const field of all('.scene select, #sky')) field.addEventListener('change', () => {
  if (!field.matches(':focus-visible')) field.blur();
});

const tabs = [...all('[role=tab]')];
function selectTab(active) {
  if (active.id === 'case-tab') solid(true);
  if (active.id !== 'frames-tab') live();
  for (const tab of tabs) {
    tab.tabIndex = tab === active ? 0 : -1;
    tab.setAttribute('aria-selected', tab === active);
    $(tab.getAttribute('aria-controls')).hidden = tab !== active;
  }
  if (active.id === 'frames-tab' && matchMedia('(max-width: 840px) and (orientation: portrait)').matches) {
    $('frames').scrollIntoView({ block: 'nearest' });
  }
}
tabs.forEach((tab, i) => {
  tab.onclick = () => selectTab(tab);
  tab.onkeydown = event => {
    const index = { ArrowRight: (i + 1) % tabs.length, ArrowLeft: (i + tabs.length - 1) % tabs.length,
      Home: 0, End: tabs.length - 1 }[event.key];
    if (index !== undefined) {
      event.preventDefault();
      selectTab(tabs[index]);
      tabs[index].focus();
    }
  };
});

// The 3D case and its library load on first use. Leaving the Case tab keeps the
// model on the stage, so a scenario can be edited while the badge is turned.
let model;
async function solid(on) {
  $('model').setAttribute('aria-pressed', on);
  document.body.classList.toggle('solid', on);
  $('viewer').hidden = $('views').hidden = !on;
  if (!on || model) return;
  try {
    model = import('./case.js');
    await model;
  } catch (error) {
    console.error(error);
    model = undefined;
    $('caption').textContent = t('The 3D case needs WebGL and could not start in this browser.');
  }
}
$('model').onclick = () => {
  const on = $('model').getAttribute('aria-pressed') !== 'true';
  if (on) selectTab($('case-tab'));
  else {
    solid(false);
    if ($('case-tab').getAttribute('aria-selected') === 'true') selectTab(tabs[0]);
  }
};
if (location.hash === '#3d') selectTab($('case-tab'));

$('help').onclick = () => dialog('help-dialog');
$('reset').onclick = () => dialog('reset-dialog');
$('confirm-reset').onclick = () => {
  resetSettings();
  $('reset-dialog').close();
  $('speed').value = '1';
  selectTab(tabs[0]);
  choose('morning');
};
for (const button of all('[data-close]')) button.onclick = () => button.closest('dialog').close();

choose('morning');
