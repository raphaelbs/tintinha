// Usage: node web/test.cjs [site directory or Pages URL] [English host captures]
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const http = require('node:http');

const site = process.argv[2] || '.pio/pages';
const reference = process.argv[3];
const server = http.createServer((req, res) => {
  const file = req.url === '/tintinha/' ? 'index.html' : req.url.slice('/tintinha/'.length);
  const mime = { js: 'text/javascript', mjs: 'text/javascript', css: 'text/css',
    html: 'text/html', wasm: 'application/wasm', webp: 'image/webp',
    svg: 'image/svg+xml', woff2: 'font/woff2', glb: 'model/gltf-binary' };
  const type = mime[path.extname(file).slice(1)];
  if (!req.url.startsWith('/tintinha/') || !/^(fonts\/)?[\w.-]+$/.test(file) || !type) {
    return res.writeHead(404).end();
  }
  fs.readFile(path.join(site, file), (error, buf) => {
    if (error) return res.writeHead(404).end();
    res.writeHead(200, { 'Content-Type': type }).end(buf);
  });
});

async function observe(page, url) {
  const errors = [];
  page.on('pageerror', err => errors.push(err.message));
  page.on('console', msg => { if (msg.type() === 'error') errors.push(msg.text()); });
  page.on('request', req => {
    if (!req.url().startsWith(url.split('#')[0]) && !req.url().startsWith('blob:')) errors.push(req.url());
  });
  page.on('response', response => {
    if (response.status() >= 400) errors.push(response.url());
    if (response.url().endsWith('.wasm') && !response.headers()['content-type'].includes('application/wasm')) {
      errors.push('Wrong WebAssembly MIME type');
    }
  });
  page.setDefaultTimeout(12500);
  // Observe the public worker protocol without adding a testing API to the site.
  await page.addInitScript(() => {
    window.log = { frames: [], audio: [], sleeps: [], failures: [], starts: 0 };
    const start = AudioBufferSourceNode.prototype.start;
    AudioBufferSourceNode.prototype.start = function (...args) {
      log.starts++;
      return start.apply(this, args);
    };
    window.Worker = class extends Worker {
      constructor(...args) {
        super(...args);
        window.badge = this;
        this.addEventListener('message', ({ data }) => {
          if (data.type === 'sleep') log.sleeps.push(data);
          if (data.type === 'audio') log.audio.push(data.mono);
          if (data.type === 'frame') {
            // The black pass between two menu screens is not a drawing of its own.
            if (data.bits.some(b => b))
              log.frames.push({ kind: data.kind, bits: data.bits, bip: document.querySelector('#boot b').textContent });
            if (data.mismatch) log.failures.push(data.mismatch);
          }
          if (data.type === 'error') log.failures.push(data.detail);
        });
      }
    };
  });
  await page.goto(url);
  await page.locator('.case').evaluate(img => img.decode());
  // A direct link to the 3D case hides the flat badge.
  await page.waitForSelector('[data-state="sleep"]', { state: 'attached' });
  return async () => {
    assert.deepEqual(await page.evaluate(() => log.failures), []);
    assert.deepEqual(errors, []);
  };
}

// The switch centers and display opening are measured on the CAD projection.
async function checkCase(page) {
  const shell = await page.locator('.case').boundingBox();
  const screen = await page.locator('canvas').boundingBox();
  assert(Math.abs(screen.width - shell.width / 2) < 1);
  assert(Math.abs(screen.height - screen.width) < 1);
  assert(Math.abs(screen.x - shell.x - shell.width * 11.25 / 54) < 1);
  assert(Math.abs(screen.y - shell.y - shell.height * 26 / 72) < 1);
  const caps = {};
  for (const [id, y] of [['boot', 45.7], ['power', 56.2]]) {
    const button = await page.locator('#' + id).boundingBox();
    const label = await page.locator('#' + id + ' span').boundingBox();
    const cap = { x: shell.x + shell.width * 47.6 / 54, y: shell.y + shell.height * y / 72 };
    assert(button.height >= 44 && button.width >= 44 && label.x > cap.x);
    assert(label.x + label.width <= page.viewportSize().width);
    for (const point of [cap, { x: label.x + label.width / 2, y: label.y + label.height / 2 }]) {
      const hit = await page.evaluate(({x, y}) => document.elementFromPoint(x, y)?.closest('button')?.id, point);
      assert.equal(hit, id, id + ' cap and label should both work');
    }
    caps[id] = cap;
  }
  return caps;
}

async function pixels(page) {
  return Buffer.from(await page.evaluate(() => {
    const c = document.querySelector('canvas');
    const raw = c.getContext('2d').getImageData(0, 0, 200, 200).data;
    const bytes = new Uint8Array(5000);
    for (let i = 0; i < 40000; i++) {
      const value = raw[i * 4];
      if (value !== 0 && value !== 255) throw Error('Non-binary pixel in Ideal mode');
      if (!value) bytes[i >> 3] |= 128 >> (i & 7);
    }
    return Array.from(bytes);
  }));
}

// Black pixels inside a rectangle.
function ink(bits, x0, y0, x1, y1) {
  const result = [];
  for (let y = y0; y < y1; y++) {
    for (let x = x0; x < x1; x++) if (bits[y * 25 + (x >> 3)] & 128 >> (x & 7)) result.push(y * 200 + x);
  }
  return result;
}

// The drawings of recorded frames, with ink set as in pixels().
async function drawings(page, from) {
  const frames = await page.evaluate(from => log.frames.slice(from).map(f =>
    ({ kind: f.kind, bip: f.bip, bits: Array.from(f.bits, byte => byte ^ 255) })), from);
  return frames.map(f => ({ ...f, bits: Buffer.from(f.bits) }));
}

async function compare(page, name) {
  if (!reference) return;
  const expected = fs.readFileSync(path.join(reference, name + '.pbm')).subarray(-5000);
  assert((await pixels(page)).equals(expected), name + ' differs from the native simulator');
}

async function run(browser, url) {
  const p = await browser.newPage({ viewport: { width: 1366, height: 768 } });
  const check = await observe(p, url);
  await checkCase(p);
  const click = selector => p.locator(selector).click();
  const afterSleep = async action => {
    const n = await p.evaluate(() => log.sleeps.length);
    await action();
    await p.waitForFunction(n => log.sleeps.length > n, n);
    // An install can already have reported a second sleep after reboot.
    // Read the first response to this action even if both arrived in one frame.
    return p.evaluate(n => log.sleeps[n], n);
  };
  const preset = value => afterSleep(() => p.selectOption('#preset', value));
  const hold = key => p.keyboard.press(key, { delay: 780 });
  const frame = () => p.evaluate(() => log.frames.length);
  const waitForDraw = async action => {
    const before = await frame();
    await action();
    await p.waitForFunction(n => log.frames.length > n, before);
  };

  const version = await p.textContent('#version');
  if (process.env.FW_VERSION) assert.equal(version, 'v' + process.env.FW_VERSION);
  assert.match(version, /^v\d+\.\d+\.\d+/);
  assert.equal(await p.textContent('#time'), '09:45');
  await click('#ideal');
  const initial = await pixels(p);
  await compare(p, 'browser-morning');
  assert.deepEqual(await p.evaluate(() => [log.sleeps[0].events, log.sleeps[0].next]), [2, 1797846600]);
  console.log('PASS', version, 'morning, two short meetings, 09:50 alarm');

  await waitForDraw(() => click('#power'));
  for (let i = 0; i < 5; i++) await click('#power');
  await p.waitForFunction(() => log.frames.filter(f => f.kind === 3).length === 5);
  await compare(p, 'drop3d-main-5');
  await click('#frames-tab');
  await click('#previous');
  assert.equal(await p.textContent('#phase'), 'Short drive');
  const frozen = await p.getAttribute('canvas', 'data-frame');
  await click('#paper');
  const picture = () => p.evaluate(() => document.querySelector('canvas').toDataURL());
  const paper = await picture();
  await p.locator('#ghost').press('End');
  assert.notEqual(await picture(), paper);
  assert.equal(await p.getAttribute('canvas', 'data-frame'), frozen);
  await click('#next');
  await click('#ideal');
  await compare(p, 'drop3d-main-5');
  await click('#live');
  // The button icons may have slid away while the frames were being inspected.
  const holds = await p.evaluate(() => log.frames.filter(f => f.kind === 3).length);
  await hold('p');
  await p.waitForFunction(n => log.frames.filter(f => f.kind === 3).length > n, holds);
  await compare(p, 'drop3d-main-4');
  await afterSleep(() => hold('b'));
  assert((await pixels(p)).equals(initial));
  console.log('PASS mouse burst, long keys, HOLD, frame stepping, ink slider, return to status');

  // Tintinha peeks at her calendar during a sync. Apart from the drops in her
  // balloon and beside the buttons, every scan aims at that one drawing until the status returns.
  const peek = async name => {
    const resting = await pixels(p);
    const from = await frame();
    assert(!(await afterSleep(() => click('#boot'))).error);
    const seen = await drawings(p, from);
    assert(seen.at(-1).bits.equals(resting), name + ' should return after the sync');
    assert((await pixels(p)).equals(resting));
    // The button drops slide in at the lower right. Once the status is back,
    // the badge inks and redraws only that corner.
    const besides = (bits, left) => ink(bits, left, 0, 180, 200).join() + ink(bits, 180, 0, 200, 129).join();
    const end = seen.findIndex(f => f.bits.equals(resting));
    assert(end > 1);
    for (const f of seen.slice(end)) assert.equal(besides(f.bits, 0), besides(resting, 0));
    const art = seen.slice(0, end).map(f => ink(f.bits, 76, 13, 200, 129).join());
    assert.notEqual(art[0], ink(resting, 76, 13, 200, 129).join(), name + ' should look at the calendar');
    assert.equal(new Set(art).size, 1, name + ' should settle on one drawing');
    const still = seen.slice(0, end).map(f => besides(f.bits, 28));
    assert.equal(new Set(still).size, 1, 'Only the drops move during a sync');
    return art[0];
  };
  const morning = await peek('Morning');
  await preset('free');
  assert.notEqual(await peek('Afternoon'), morning);
  await preset('morning');
  assert((await pixels(p)).equals(initial));
  console.log('PASS calendar peek during a sync, only the drops move, back to the same status');

  await click('#sound');
  await p.selectOption('#speed', '300');
  await click('#play');
  await p.waitForFunction(() => log.audio.length > 0);
  await click('#play');
  await p.waitForSelector('[data-state="sleep"]');
  await compare(p, 'browser-reminder');
  const audio = Buffer.from(await p.evaluate(() => log.audio.flatMap(chunk => [...new Uint8Array(chunk.buffer)])));
  assert.equal(audio.length, 75520 * 2);
  assert(await p.evaluate(() => log.starts > 0));
  if (reference) assert(audio.equals(fs.readFileSync(path.join(reference, 'browser-reminder.wav')).subarray(44)));
  assert.equal(await p.evaluate(() => log.sleeps.at(-1).connections), 0);
  await click('#sound');
  console.log('PASS accelerated RTC, offline reminder, 75,520 audio samples and Web Audio');

  await click('#agenda-tab');
  await preset('free');
  await click('#add');
  await p.fill('#title', 'A <fictional> call');
  await click('[data-min="30"]');
  await click('#event-form .primary');
  await p.waitForSelector('[data-state="sleep"]');
  assert.equal(await p.textContent('.meeting strong'), 'A <fictional> call');
  await click('.meeting');
  await click('[data-min="15"]');
  await afterSleep(() => click('#event-form .primary'));
  assert.match(await p.textContent('.meeting small'), /15 min/);
  await click('.meeting');
  assert.equal((await afterSleep(() => click('#delete'))).events, 0);
  await click('#clock');
  await p.fill('#new-date', '2027-01-01');
  await p.fill('#new-time', '12:14');
  await afterSleep(() => click('#clock-form .primary'));
  await afterSleep(() => click('[data-jump="1"]'));
  assert.equal(await p.textContent('#time'), '12:15');
  await check();
  console.log('PASS add, edit, delete, holiday date and time controls');
await preset('night');
  const asleep = await pixels(p);
  await waitForDraw(() => click('#boot'));
  const sleepy = await pixels(p);
  assert(!asleep.equals(sleepy));
  await p.waitForSelector('[data-state="sleep"]');
  assert((await pixels(p)).equals(asleep));
  assert.deepEqual(await p.evaluate(() => log.frames.slice(-2).map(f => f.kind)), [1, 1]);
  await preset('late');
  await click('#device-tab');
  await click('#wifi');
  for (let i = 0; i < 4; i++) await afterSleep(() => click('[data-jump="1"]'));
  const before = await p.evaluate(() => log.audio.length);
  const alarm = await afterSleep(() => click('[data-jump="1"]'));
  assert.equal(alarm.connections, 0);
  assert((await p.evaluate(() => log.audio.length)) > before);
  assert((await afterSleep(() => click('#boot'))).error);
  await click('#wifi');
  await click('#fail');
  assert.equal((await afterSleep(() => click('#boot'))).error, 'HTTP 503');
  await check();
  console.log('PASS sleepy BOOT round trip, offline night alert, Wi-Fi and relay failures');

  await preset('free');
  await afterSleep(() => p.selectOption('#sky', '61'));
  const afternoon = await pixels(p);
  await afterSleep(() => click('[data-hour="20"]'));
  assert(!(await pixels(p)).equals(afternoon));
  assert.equal((await afterSleep(() => p.locator('#battery').press('Home'))).battery, 0);
  assert.equal((await afterSleep(() => p.locator('#battery').press('End'))).battery, 100);
  await afterSleep(() => click('#charging'));
  assert.equal((await preset('consecutive')).events, 3);
  await preset('holiday');
  await preset('overlap');
  await waitForDraw(() => click('#boot'));
  const finished = await afterSleep(() => click('#boot'));
  assert.equal(finished.events, 1);
  await check();
  console.log('PASS weather, time of day, power, Christmas and ending one overlapping meeting');

  await preset('upgrade');
  const offer = async () => {
    await click('#boot');
    await p.waitForFunction(() => document.querySelector('#sync').textContent === 'Connecting…');
    // The prompt is the first new drawing after the radio starts.
    await p.waitForFunction(n => log.frames.length > n, await frame());
  };
  await offer();
  const prompt = await pixels(p);
  await waitForDraw(() => click('#power'));
  assert(!prompt.equals(await pixels(p)));
  assert.equal((await afterSleep(() => click('#boot'))).installed, false);
  await offer();
  assert(prompt.equals(await pixels(p)));
  assert.equal((await afterSleep(() => click('#boot'))).installed, true);
  await p.waitForFunction(() => !log.sleeps.at(-1).installed);
  assert.equal(await p.isChecked('#update'), false);
  assert.equal(await p.textContent('#version'), version);
  await check();
  console.log('PASS offer, not now, offer again, install and restart without an OTA download');
  // Drive the actual badge menus, then let a fresh worker restore NVS.
  await preset('morning');
  await waitForDraw(() => click('#power'));
  const down = async count => {
    const target = await p.evaluate(() => log.frames.filter(f => f.kind === 3).length) + count;
    while (count--) await p.keyboard.press('p');
    await p.waitForFunction(n => log.frames.filter(f => f.kind === 3).length >= n, target);
  };
  await down(2);
  await waitForDraw(() => p.keyboard.press('b'));  // Settings
  await down(4);
  await waitForDraw(() => p.keyboard.press('b'));  // Screen & sound
  for (let i = 0; i < 3; i++) await waitForDraw(() => p.keyboard.press('p'));
  await waitForDraw(() => p.keyboard.press('b'));  // English -> Portuguese
  await waitForDraw(() => hold('b'));
  await waitForDraw(() => hold('b'));
  assert.equal((await afterSleep(() => hold('b'))).language, 1);
  await check();
  await p.reload();
  await p.waitForSelector('[data-state="sleep"]');
  assert.equal(await p.evaluate(() => log.sleeps.at(-1).language), 1);
  assert.equal(await p.textContent('#agenda-tab'), 'Agenda');
  await click('#reset');
  assert.equal((await afterSleep(() => click('#confirm-reset'))).language, 0);
  await check();
  console.log('PASS keyboard settings, persisted badge language and reset to English');
  await p.close();
}

// Every screen needs something to show, and both labels must follow it.
async function visit(browser, url) {
  const p = await browser.newPage({ viewport: { width: 1366, height: 768 } });
  const check = await observe(p, url);
  await p.click('#ideal');
  const jobs = async (bip, pop) => {
    await p.waitForFunction(want => ['boot', 'power'].map(id =>
      document.querySelector(`#${id} b`).textContent).join() === want, bip + ',' + pop);
  };
  const press = async (keys, bip, pop) => {
    for (const key of keys) {
      const n = await p.evaluate(() => log.frames.length);
      await p.keyboard.press(key.toLowerCase(), { delay: key < 'a' ? 780 : 60 });
      await p.waitForFunction(n => log.frames.length > n, n);
    }
    if (bip) await jobs(bip, pop);
  };
  const preset = async value => {
    const n = await p.evaluate(() => log.sleeps.length);
    await p.selectOption('#preset', value);
    await p.waitForFunction(n => log.sleeps.length > n && !document.querySelector('.awake'), n);
  };
  // The left axis exists only in the chart, never beside "Collecting data".
  const chart = async () => {
    const bits = await pixels(p);
    for (let y = 30; y <= 138; y++) if (!(bits[y * 25 + 3] & 2)) return false;
    return true;
  };
  await jobs('Sync', 'Menu');
  assert.equal(await p.getAttribute('#boot', 'aria-label'), 'Bip: Sync. Hold: USB mode');
  await press('p', 'Open', 'Down');
  await press('b', 'Select', 'Down');      // Meetings
  await press('P', 'Back', 'Down');        // hold wraps to the last row
  await press('b', 'Open', 'Down');
  await press('P', 'Exit', 'Down');
  await press('P', 'Open', 'Down');        // Battery
  await press('b', 'Back', 'Back');
  await p.waitForTimeout(500);
  assert(await chart(), 'Battery should open on a chart');
  await press('p', 'Open', 'Down');
  await press('B', 'Sync', 'Menu');
  // A checksum mismatch would have reset the log to a single point.
  assert(await p.evaluate(() => log.sleeps.at(-1).history) > 40);
  for (const name of ['charging', 'battery', 'holiday']) {
    await preset(name);
    await press('pPPb', 'Back', 'Back');
    await p.waitForTimeout(500);
    assert(await chart(), name + ' battery chart');
  }
  await preset('meeting');
  await jobs('End call', 'Menu');
  await press('b', 'OK', 'Down');
  await press('p', 'Cancel', 'Down');
  await press('b', 'End call', 'Menu');
  await preset('upgrade');
  await p.keyboard.press('b', { delay: 60 });
  await jobs('Wait', 'Menu');
  await jobs('Install', 'Down');
  assert.equal(await p.getAttribute('#boot', 'aria-label'), 'Bip: Install. Hold: Not now');
  await press('p', 'Not now', 'Down');
  await press('b', 'Sync', 'Menu');
  await check();
  console.log('PASS live button names, battery history in several scenarios and confirmations');

  // Both the sync and Updates > Check now lead to the same download.
  const install = async () => {
    // The label comes before the drawing. Let the question finish first.
    await jobs('Install', 'Down');
    await p.waitForFunction(() => log.frames.at(-1).bip === 'Install');
    const from = await p.evaluate(() => log.frames.length);
    await p.keyboard.press('b', { delay: 60 });
    await jobs('Wait', 'Wait');
    await p.waitForFunction(n => log.frames.length >= n + 5, from);
    const steps = (await drawings(p, from)).slice(0, 5);
    assert.deepEqual(steps.map(f => f.bip), Array(5).fill('Wait'), 'No button works while the drop fills');
    const levels = steps.map(f => ink(f.bits, 14, 62, 64, 124).length);
    assert(levels.every((n, i) => !i || n > levels[i - 1]), 'The drop should fill up: ' + levels);
    const still = steps.map(f => ink(f.bits, 76, 0, 200, 200).join());
    assert.equal(new Set(still).size, 1, 'Only the drop changes during a download');
  };
  await p.waitForSelector('[data-state="sleep"]');
  await p.evaluate(() => badge.postMessage({ type: 'environment', patch: { cutDownload: true } }));
  await p.keyboard.press('b', { delay: 60 });
  await install();
  await jobs('Back', 'Back');              // the download was cut short
  await press('b', 'Sync', 'Menu');
  await p.waitForSelector('[data-state="sleep"]');
  assert(await p.evaluate(() => !log.sleeps.at(-1).installed && !log.sleeps.at(-1).error));
  await p.evaluate(() => badge.postMessage({ type: 'environment', patch: { cutDownload: false } }));
  await press('ppppbpb');                  // Updates > Check now
  await install();
  await jobs('Sync', 'Menu');
  await p.waitForSelector('[data-state="sleep"]');
  assert(await p.evaluate(() => log.sleeps.some(s => s.installed)));
  await check();
  console.log('PASS the drop fills while both buttons wait, a cut download goes back, a full one restarts');

  await preset('morning');
  await press('ppbb', 'Cancel', 'Down');   // Forget network? defaults to Cancel
  await press('p', 'Forget', 'Down');
  await press('pb', 'Select', 'Down');
  await press('ppb', 'Cancel', 'Cancel');  // Add network, QR code
  assert.match(await p.textContent('#notice'), /No need to scan/);
  await press('b', 'Select', 'Down');
  await press('b', 'Cancel', 'Cancel');
  await jobs('Wait', 'Wait');              // the fictional phone answered
  await jobs('Back', 'Back');
  await check();
  console.log('PASS network prompts, QR explanation, going back and the fictional phone');

  await preset('morning');
  await press('pbb');                      // ignore the first meeting
  await press('B');
  await press('B', 'Sync', 'Menu');
  await p.waitForSelector('[data-state="sleep"]');  // the label comes before the drawing
  const ignored = await pixels(p);
  await preset('morning');
  assert(!ignored.equals(await pixels(p)), 'A preset restores its meetings');
  await p.click('#device-tab');
  await p.locator('#battery').press('Home');
  await jobs('Check', 'Check');
  await p.click('#charging');
  await jobs('Sync', 'Menu');              // the cable revives an empty badge
  await p.waitForSelector('[data-state="sleep"]');
  await p.keyboard.press('p', { delay: 60 });  // P works from a focused switch
  await jobs('Open', 'Down');
  await preset('free');
  await p.keyboard.press('b', { delay: 1300 });
  await jobs('Exit', 'Exit');
  await p.waitForTimeout(150);             // the badge ignores 50 ms of contact bounce
  await p.keyboard.press('p', { delay: 60 });
  await jobs('Sync', 'Menu');
  await p.waitForSelector('[data-state="sleep"]');
  await press('pb', 'Back', 'Back');       // an empty Meetings screen
  await press('p');
  await preset('meeting');
  await jobs('End call', 'Menu');
  await press('ppppbpb');                  // Updates > Check now
  await p.waitForFunction(() => document.querySelector('#sync').textContent === 'Connection closed');
  await check();
  await p.close();
  console.log('PASS ignored meeting reset, empty battery on the cable, USB mode and connection status');
}

async function mobile(browser, url) {
  const p = await browser.newPage({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true });
  const check = await observe(p, url);
  const width = () => p.evaluate(() => document.querySelector('canvas').getBoundingClientRect().width);
  const original = await width();
  await checkCase(p);
  await p.tap('#zoom');
  assert(await width() > original);
  for (const key of ['boot', 'power']) assert(await p.isVisible('#' + key));
  await p.tap('#zoom');
  const { power } = await checkCase(p);
  await p.touchscreen.tap(power.x, power.y);
  await p.waitForFunction(() => log.frames.length === 2);
  await p.tap('#power span');
  await p.waitForFunction(() => log.frames.at(-1).kind === 3);
  await p.tap('#frames-tab');
  await p.tap('#previous');
  await p.waitForFunction(() => document.querySelector('canvas').dataset.refresh === 'Short drive');
  const box = await p.locator('canvas').boundingBox();
  assert(box.y >= 0 && box.y + box.height < 844);
  await p.tap('#live');
  await p.tap('#agenda-tab');
  await p.tap('#add');
  await p.fill('#title', 'W'.repeat(40));
  await p.tap('#event-form .primary');
  await p.waitForSelector('[data-state="sleep"]');
  for (const [width, height] of [[320, 670], [568, 320], [768, 1024], [844, 390], [1024, 768], [1440, 900]]) {
    await p.setViewportSize({ width, height });
    await p.evaluate(() => scrollTo(0, 0));
    assert.equal(await p.evaluate(() => document.documentElement.scrollWidth), width);
    await checkCase(p);
  }
  await check();
  await p.close();
  console.log('PASS case alignment, side buttons, touch, mobile frame inspection, zoom and responsive layout');
}

// The page and a new badge follow the language and the colors of the system.
async function system(browser, url) {
  const tags = ['pt-BR', 'es-MX', 'fr-FR', 'de-DE', 'zh-CN'];
  for (const [i, locale] of tags.entries()) {
    const p = await browser.newPage({ viewport: { width: i % 2 ? 390 : 900, height: 844 }, locale, colorScheme: 'dark' });
    const check = await observe(p, url);
    assert.equal(await p.evaluate(() => log.sleeps[0].language), i + 1, locale + ' badge');
    assert.equal(await p.evaluate(() => document.documentElement.lang.slice(0, 2)), locale.slice(0, 2));
    assert(await p.isVisible('body'));
    assert.equal(await p.evaluate(() => getComputedStyle(document.body.parentElement).backgroundColor), 'rgb(19, 26, 33)');
    const wide = () => p.evaluate(() => [...document.querySelectorAll('.tabs button, .keypad span, .tools button')]
      .filter(el => el.offsetParent && el.scrollWidth > el.clientWidth + 1).map(el => el.textContent.trim()));
    assert.deepEqual(await wide(), [], locale + ' labels should fit');
    for (const name of await p.locator('#preset option:not([disabled])').evaluateAll(all => all.map(o => o.value))) {
      const n = await p.evaluate(() => log.sleeps.length);
      await p.selectOption('#preset', name);
      await p.waitForFunction(n => log.sleeps.length > n, n);
      assert.deepEqual(await wide(), [], locale + ' ' + name);
    }
    // Any text without a translation is recorded when it is shown. Compare the
    // dictionaries too, for messages that did not come up here.
    assert.deepEqual(await p.evaluate(async () => {
      const { missing } = await import('./i18n.js');
      const all = await Promise.all(['pt', 'es', 'fr', 'de', 'zh'].map(async code => (await import(`./lang-${code}.js`)).default));
      const keys = new Set(all.flatMap(words => Object.keys(words)).filter(key => !key.startsWith('https:')));
      return [...missing, ...all.flatMap(words => [...keys].filter(key => !words[key]))];
    }), [], locale);
    await check();
    await p.close();
  }
  console.log('PASS five more languages on the page and the badge, dark colors');
}

// The badge opens as a 3D model that runs the live display.
async function solid(browser, url) {
  const p = await browser.newPage({ viewport: { width: 1366, height: 768 }, reducedMotion: 'reduce' });
  const check = await observe(p, url);
  p.setDefaultTimeout(60000);
  const caption = () => p.textContent('#caption');
  const settled = view => p.waitForSelector(`.solid #viewer[data-pose=${view}][data-settled=true]`);
  const show = async view => { await p.click(`#views [data-view=${view}]`); await settled(view); };
  const tags = () => p.locator('.tag:visible').allTextContents();
  const drawn = async () => (await p.locator('#viewer canvas').screenshot()).toString('base64');
  const boxes = selector => p.locator(selector).evaluateAll(all => all.map(el => el.getBoundingClientRect().toJSON()));
  // Names belong beside the model. None may cover another or leave the stage.
  const tidy = async selector => {
    const stage = (await boxes('#viewer'))[0];
    const all = await boxes(selector);
    all.forEach((a, i) => {
      assert(a.left >= stage.left - 1 && a.right <= stage.right + 1 && a.top >= stage.top - 1 && a.bottom <= stage.bottom + 1);
      for (const b of all.slice(i + 1)) {
        assert(a.right <= b.left + 1 || b.right <= a.left + 1 || a.bottom <= b.top + 1 || b.bottom <= a.top + 1, 'Two names overlap');
      }
    });
    const length = await p.locator('#viewer path').evaluateAll(all => all.filter(el => el.getBoundingClientRect().width).map(el => el.getTotalLength()));
    assert(length.length && Math.max(...length) < stage.width * .25, 'A name is far from its part');
  };

  await settled('closed');
  assert(!await p.isVisible('.case') && !await p.isVisible('.bezel'));
  const closed = await drawn();
  for (const key of ['boot', 'power']) assert(await p.isVisible('#' + key));
  await tidy('.keypad span');
  const frames = () => p.evaluate(() => log.frames.length);
  let n = await frames();
  await p.focus('#viewer canvas');
  await p.keyboard.press('ArrowDown');
  await p.keyboard.press('ArrowLeft');
  await settled('closed');
  assert.equal(await frames(), n, 'Arrows turn the model instead of pressing Pop');
  assert(await drawn() !== closed);
  // The labels follow the keys around to the back.
  for (let i = 0; i < 16; i++) await p.keyboard.press('ArrowRight');
  await settled('closed');
  await tidy('.keypad span');
  await show('closed');
  assert(await drawn() === closed, 'Closed goes back to its first angle');

  // Press Pop on its label, then on the key of the model itself.
  await p.click('#power span');
  await p.waitForFunction(n => log.frames.length > n, n);
  await settled('closed');
  assert(await drawn() !== closed, 'The model shows the menu of the badge');
  await p.waitForFunction(() => document.querySelector('#power b').textContent === 'Down');
  n = await frames();
  const dots = await p.locator('#viewer circle').evaluateAll(all => all.map(el => el.getBoundingClientRect()).filter(box => box.width).map(box => [box.x + 1, box.y + 3]));
  assert.equal(dots.length, 2);
  await p.mouse.click(dots[1][0], dots[1][1]);
  await p.waitForFunction(n => log.frames.length > n, n);

  await show('open');
  assert.match(await caption(), /short screws/);
  assert.deepEqual(await tags(), []);
  assert(!await p.isVisible('#boot'));
  await show('exploded');
  assert.equal((await tags()).length, await p.locator('[data-part]').count());
  await tidy('.tag:visible');
  await p.click('#case-tab');
  await p.click('[data-part=battery]');
  assert.match(await caption(), /^Battery\./);
  assert.equal(await p.textContent('.tag.picked'), 'Battery');
  await p.click('.tag >> text=Speaker');
  assert.equal(await p.getAttribute('[data-part=speaker]', 'aria-pressed'), 'true');
  await p.locator('#amount').press('Home');
  await settled('exploded');
  assert.deepEqual(await tags(), []);

  // Reduced motion opens on the reused parts. The slider covers the whole swap.
  await show('reuse');
  assert.match(await caption(), /You reuse all/);
  assert.equal((await tags()).length, await p.locator('#parts h3.reused + ul [data-part]').count());
  await tidy('.tag:visible');
  await p.locator('#amount').press('Home');
  await settled('reuse');
  assert.match(await caption(), /white case/);
  await p.locator('#amount').press('End');
  await settled('reuse');
  assert.match(await caption(), /new case/);

  // Enlarging still shows the exact pixels.
  await p.click('#zoom');
  assert(await p.isVisible('.screen canvas') && !await p.isVisible('#viewer') && await p.isVisible('#boot'));
  await p.click('#zoom');
  await show('closed');
  for (const href of await p.locator('#parts a').evaluateAll(links => links.map(a => a.href))) {
    const file = href.split('/docs/case')[1];
    assert(fs.existsSync(path.join(__dirname, '../docs/case', file)), href);
  }
  await check();
  await p.close();

  // Longer names on a phone, from a direct link to the case.
  const m = await browser.newPage({ viewport: { width: 390, height: 844 }, isMobile: true, hasTouch: true, reducedMotion: 'reduce', locale: 'pt-BR' });
  const fine = await observe(m, url + '#3d');
  m.setDefaultTimeout(60000);
  assert.equal(await m.getAttribute('#case-tab', 'aria-selected'), 'true');
  for (const view of ['closed', 'exploded', 'reuse']) {
    await m.waitForSelector('.solid');
    await m.tap(`#views [data-view=${view}]`);
    await m.waitForSelector(`#viewer[data-pose=${view}][data-settled=true]`);
    for (const box of await m.locator('.tag:visible, .keypad span:visible, #views button, .tools button').evaluateAll(all => all.map(el => el.getBoundingClientRect().toJSON()))) {
      assert(box.left >= 0 && box.right <= 390);
    }
    assert.equal(await m.evaluate(() => document.documentElement.scrollWidth), 390);
  }
  await fine();
  await m.close();
  console.log('PASS 3D badge by default, keys on the model and their labels, names beside parts, reused parts, enlarged pixels, phone');
}

(async () => {
  let url = site;
  if (!/^https?:/.test(url)) {
    await new Promise(resolve => server.listen(0, '127.0.0.1', resolve));
    url = 'http://127.0.0.1:' + server.address().port + '/tintinha/';
  }
  // Most checks measure the flat badge, which is what a browser without WebGL shows.
  const browser = await chromium.launch({ executablePath: process.env.BROWSER, args: ['--disable-3d-apis'] });
  // CI has no graphics card. Draw the 3D badge in software.
  const drawing = await chromium.launch({
    executablePath: process.env.BROWSER,
    args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader'],
  });
  try {
    await Promise.all([run(browser, url), visit(browser, url), mobile(browser, url)]);
    await Promise.all([solid(drawing, url), system(browser, url)]);
  } finally {
    await Promise.all([browser.close(), drawing.close()]);
  }
})().catch(error => { console.error(error); process.exitCode = 1; }).finally(() => server.close());
