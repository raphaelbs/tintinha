/**
 * Meeting Badge calendar relay (Google Apps Script web app).
 *
 * Returns a compact JSON summary of your calendars (see CALENDAR_ID below) so the ESP32 never
 * deals with OAuth or iCal parsing:
 *
 *   { "now": 1766246400, "tz": -180,
 *     "ev": [ { "s": 1766250000, "e": 1766251800, "k": 3141592653,
 *               "g": 4, "f": 0, "t": "Standup" }, ... ] }
 *
 *   now  server time (unix seconds, UTC)     tz  UTC offset in minutes (DST-aware)
 *   s/e  start/end (unix seconds)            t   title, UTF-8, at most 40 bytes ("" = no title)
 *   k    stable key: the same for every occurrence of a recurring meeting,
 *        so choosing "don't alert" on the badge applies to the whole series
 *   g    number of other guests (0 = just you)
 *   f    1 if the event is marked "Show as: Free"
 *
 * Skipped: all-day events, cancelled events, meetings you declined,
 * "Working location" and "Out of office" entries.
 *
 * Setup (see SETUP.md): enable the "Google Calendar API" advanced service,
 * run createToken(), deploy as Web app (Execute as: Me, Who has access: Anyone).
 */

const MAX_EVENTS = 48;
const MAX_TITLE_BYTES = 40;  // the badge stores 40 bytes + terminator
const DEFAULT_HOURS = 168;  // one week

function doGet(e) {
  const token = PropertiesService.getScriptProperties().getProperty('TOKEN');
  if (!token || !e || !e.parameter || e.parameter.t !== token) {
    return json_({ error: 'unauthorized' });
  }
  const hours = Math.min(Math.max(Number(e.parameter.h) || DEFAULT_HOURS, 1), 192);
  return json_(summary_(hours));
}

function summary_(hours) {
  const now = new Date();
  const until = new Date(now.getTime() + hours * 3600 * 1000);
  // Calendars to read: script property CALENDAR_ID, a comma-separated list.
  // "primary" is this account's own calendar; a shared calendar's ID is usually
  // its owner's email. Example: "primary,you@work.com". Default: "primary".
  const calIds = (PropertiesService.getScriptProperties().getProperty('CALENDAR_ID') || 'primary')
    .split(',').map(s => s.trim()).filter(Boolean);

  const all = [];
  const failed = [];
  for (const calId of calIds) {
    let res;
    try {
      res = Calendar.Events.list(calId, {
        timeMin: now.toISOString(),
        timeMax: until.toISOString(),
        singleEvents: true,
        orderBy: 'startTime',
        maxResults: 250,
        fields: 'items(id,iCalUID,summary,start,end,status,eventType,transparency,' +
                'attendees(self,email,responseStatus))',
      });
    } catch (err) {
      failed.push(calId);  // not shared with this account, or a typo
      console.warn('Calendar ' + calId + ': ' + err);
      continue;
    }
    // On a shared calendar, "me" is the calendar's owner, not this account.
    const isMe = a => a.self || (a.email && a.email.toLowerCase() === calId.toLowerCase());
    for (const ev of res.items || []) {
      if (!ev.start || !ev.start.dateTime) continue;  // all-day
      if (ev.status === 'cancelled') continue;
      if (ev.eventType === 'workingLocation' || ev.eventType === 'outOfOffice') continue;
      const attendees = ev.attendees || [];
      const me = attendees.find(isMe);
      if (me && me.responseStatus === 'declined') continue;
      all.push({
        s: Math.floor(new Date(ev.start.dateTime).getTime() / 1000),
        e: Math.floor(new Date(ev.end.dateTime).getTime() / 1000),
        // iCalUID is shared by every occurrence of a recurring meeting and by the
        // same meeting on both calendars, so one choice on the badge covers them.
        k: hash_(ev.iCalUID || ev.id),
        g: Math.min(attendees.filter(a => !isMe(a)).length, 255),
        f: ev.transparency === 'transparent' ? 1 : 0,
        t: title_(ev.summary),
      });
    }
  }
  if (failed.length === calIds.length) {
    return { error: 'cannot read calendar ' + failed.join(', ') };
  }

  // Merge: by start time, dropping a meeting that appears on two calendars.
  const seen = {};
  const events = all
    .sort((a, b) => a.s - b.s || a.e - b.e)
    .filter(ev => {
      const id = ev.k + ':' + ev.s;
      if (seen[id]) return false;
      seen[id] = true;
      return true;
    })
    .slice(0, MAX_EVENTS);

  // "Z" formats as e.g. "-0300" in this account's calendar time zone.
  const z = Utilities.formatDate(now, CalendarApp.getDefaultCalendar().getTimeZone(), 'Z');
  const tz = (z[0] === '-' ? -1 : 1) * (Number(z.slice(1, 3)) * 60 + Number(z.slice(3, 5)));

  // "cals" = how many calendars were read, so you can tell this version is deployed.
  const out = { now: Math.floor(now.getTime() / 1000), tz: tz, cals: calIds.length - failed.length, ev: events };
  if (failed.length) out.warn = 'skipped ' + failed.join(', ');
  return out;
}

// 32-bit FNV-1a, unsigned.
function hash_(s) {
  let h = 0x811c9dc5;
  for (let i = 0; i < s.length; i++) {
    h ^= s.charCodeAt(i);
    h = Math.imul(h, 0x01000193);
  }
  return h >>> 0;
}

// The badge keeps 40 bytes of UTF-8 per title: cut on a character boundary (accents
// take 2 bytes, Chinese 3). Emoji and other symbols the badge's fonts lack are dropped.
// An empty title shows as "(no title)" in the badge's language.
function title_(s) {
  const clean = (s || '').normalize('NFC')
    .replace(/[^\u0020-\u024f\u2e80-\u9fff\uff00-\uffef]/g, '')
    .replace(/\s+/g, ' ').trim();
  let out = '', bytes = 0;
  for (const ch of clean) {
    const n = Utilities.newBlob(ch).getBytes().length;
    if (bytes + n > MAX_TITLE_BYTES) break;
    out += ch;
    bytes += n;
  }
  return out;
}

function json_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}

/** Run once from the editor: creates a random token and logs it. */
function createToken() {
  const token = Utilities.getUuid().replace(/-/g, '');
  PropertiesService.getScriptProperties().setProperty('TOKEN', token);
  Logger.log('TOKEN = ' + token);
}

/** Run from the editor to preview what the badge will receive. */
function testRelay() {
  Logger.log(JSON.stringify(summary_(DEFAULT_HOURS), null, 1));
}
