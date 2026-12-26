import { t, code } from './i18n.js';

// Keep civil time fixed across browsers and DST changes. The simulated relay
// supplies timezone 0. All dates and event keys are fictional.
export const iso = epoch => new Date(epoch * 1000).toISOString().slice(0, 10);
export const hhmm = epoch => new Date(epoch * 1000).toISOString().slice(11, 16);
export const seconds = (date, time) => Date.parse(`${date}T${time}:00Z`) / 1000;
export const midnight = epoch => epoch - epoch % 86400;
export const end = seconds('2035-12-31', '23:59') + 59;
const base = seconds('2026-12-21', '00:00');
const event = (k, t, hour, minute, duration) => {
  const s = base + hour * 3600 + minute * 60;
  return { k, t, s, e: s + duration * 60, g: 2 };
};

export function scenario(name) {
  let time = '09:45';
  let events = [event(11, t('Product review'), 10, 0, 15), event(12, t('Design sync'), 10, 30, 15)];
  let tip = 'Tap Plic to open the menu. Tap Ploc to sync, or press Play to let the clock run.';
  const device = { wifi: true, fail: false, update: false, battery: 65, charging: false, sky: 0, temperature: 25 };
  switch (name) {
    case 'free':
      time = '14:30';
      events = [];
      tip = 'Add a meeting within the next four hours to bring up the timeline.';
      break;
    case 'meeting':
      time = '10:05';
      tip = 'Tap Ploc to finish early. Plic moves the selection and Ploc confirms.';
      break;
    case 'reminder':
      time = '09:50';
      tip = 'Advance to 09:59 to hear the one-minute reminder.';
      break;
    case 'start':
      time = '10:00';
      break;
    case 'consecutive':
      time = '10:32';
      events = [event(21, t('Stand-up'), 10, 0, 15), event(22, t('Planning'), 10, 15, 15), event(23, t('Retrospective'), 10, 30, 45)];
      tip = 'Three meetings in a row. Look closely at the flower on the desk.';
      break;
    case 'overlap':
      time = '10:20';
      events = [event(31, t('Planning'), 10, 0, 30), event(32, t('Team review'), 10, 15, 45)];
      tip = 'End the first meeting with Ploc. The second one is still in progress.';
      break;
    case 'night':
      time = '23:15';
      events = [];
      device.sky = 3;
      device.temperature = 19;
      tip = 'Tap Ploc to sync. Tintinha naps on under the calendar.';
      break;
    case 'late':
      time = '23:15';
      events = [event(41, t('Night shift'), 23, 30, 15)];
      device.sky = 61;
      tip = 'Turn off Wi-Fi under Device. Advance five minutes to test a cached reminder during inactive hours.';
      break;
    case 'friday':
      time = '16:00';
      events = [];
      tip = 'A quiet Friday afternoon. Tintinha is ready for the weekend.';
      break;
    case 'holiday':
      time = '09:30';
      events = [];
      device.sky = 71;
      device.temperature = -2;
      tip = 'It’s Christmas morning. The language in the badge settings also sets the holiday calendar.';
      break;
    case 'battery':
      device.battery = 10;
      tip = 'Drag the battery slider down to zero under Device to see the charging prompt.';
      break;
    case 'charging':
      device.charging = true;
      tip = 'Open Battery on the badge to see the charge history.';
      break;
    case 'offline':
      device.wifi = false;
      tip = 'Tap Ploc: the connection fails and the button becomes a shortcut. Tap it again to set up Wi-Fi with a fictional phone.';
      break;
    case 'upgrade':
      device.update = true;
      tip = 'Tap Ploc to check for a fictional update. Plic switches between Install and Not now, and Ploc confirms.';
      break;
  }
  // The Chinese calendar of the badge has no Christmas.
  const holiday = code === 'zh' ? '2027-01-01' : '2026-12-25';
  const date = name === 'holiday' ? holiday : name === 'friday' ? '2026-12-18' : '2026-12-21';
  return { epoch: seconds(date, time), scene: { ...device, events }, tip: t(tip) };
}
