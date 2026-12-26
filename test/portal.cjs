// Taps through the Wi-Fi setup page like a phone, in a browser.
// Usage: node test/portal.cjs <folder written by test/simulate.sh>
const { chromium } = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');

const folder = process.argv[2];
// Chrome moves the badge's own address, 4.3.2.1, to HTTPS. It leaves this one alone.
const badge = 'http://localhost/';

// Serves one of the pages at that address and keeps what the form sends.
async function open(browser, file, options = {}) {
  const context = await browser.newContext({ viewport: { width: 390, height: 420 }, hasTouch: true, isMobile: true, ...options });
  const page = await context.newPage();
  page.setDefaultTimeout(5000);
  page.sent = [];
  page.errors = [];
  page.on('pageerror', error => page.errors.push(error.message));
  await page.route('**/*', route => {
    const request = route.request();
    if (request.url() === badge) return route.fulfill({ contentType: 'text/html', body: fs.readFileSync(path.join(folder, file)) });
    if (request.url() !== badge + 'save' || request.method() !== 'POST') page.errors.push(request.url());
    page.sent.push(Object.fromEntries(new URLSearchParams(request.postData() || '')));
    return route.fulfill({ contentType: 'text/html', body: 'ok' });
  });
  await page.goto(badge);
  return page;
}

const network = (page, name) => page.locator('#a label', { hasText: name });
const step = page => page.locator('#s').getAttribute('aria-label');
const focused = page => page.evaluate(() => document.activeElement.id);
const drawing = page => page.locator('img:visible').getAttribute('id');
const send = async (page, button) => { await page.locator(button).tap(); await page.waitForURL(badge + 'save'); };
async function close(page) {
  assert.deepEqual(page.errors, []);
  await page.context().close();
}

// The keyboard hides half of the phone. The password and its button must fit in the rest.
async function fits(page) {
  assert.equal(await page.evaluate(() => scrollY), 0);
  const { height, width } = page.viewportSize();
  for (const id of ['#y', '#p', '#g']) {
    const box = await page.locator(id).boundingBox();
    assert(box.y >= 0 && box.y + box.height + 4 <= height, `${id} ends at ${box.y + box.height}`);
  }
  assert.equal(await page.evaluate(() => document.documentElement.scrollWidth), width);
}

async function pick(browser) {
  const page = await open(browser, 'wifi-pick.html');
  assert.equal(await step(page), '1/2');
  assert(!await page.locator('#p').isVisible() && !await page.locator('#g').isVisible() && !await page.locator('#y').isVisible());
  // One tap leads to the password, ready for typing.
  await network(page, 'Neighbor <2>').tap();
  assert.equal(await step(page), '2/2');
  assert.equal(await focused(page), 'p');
  assert.equal(await drawing(page), 'i1');
  assert.equal(await page.locator('#m').innerText(), 'Neighbor <2>');
  await fits(page);
  await page.locator('#g').tap();  // empty, then too short
  await page.fill('#p', 'short');
  await page.locator('#g').tap();
  assert.equal(page.sent.length, 0);
  // Back keeps what was typed, unless it belongs to another network.
  await page.fill('#p', 'right & proper');
  await page.locator('#y').tap();
  assert.equal(await step(page), '1/2');
  assert.equal(await drawing(page), 'i0');
  await network(page, 'Neighbor <2>').tap();
  assert.equal(await page.inputValue('#p'), 'right & proper');
  await page.locator('.c').tap();
  assert.equal(await page.getAttribute('#p', 'type'), 'text');
  await page.locator('#y').tap();
  await network(page, 'Office-test').tap();
  assert.equal(await page.inputValue('#p'), '');
  assert(await page.getAttribute('#p', 'placeholder'));  // the saved password will do
  await page.locator('#y').tap();
  await network(page, 'Neighbor <2>').tap();
  await page.fill('#p', 'right & proper');
  await send(page, '#g');
  assert.deepEqual(page.sent, [{ s: 'Neighbor <2>', t: '', p: 'right & proper', c: '' }]);
  await close(page);
}

// A saved network with a new calendar link, which has to look like one.
async function link(browser) {
  const page = await open(browser, 'wifi-pick.html');
  await network(page, 'Office-test').tap();
  await page.locator('summary').tap();
  await page.fill('#l', 'https://example.com/');
  await page.locator('#g').tap();
  assert.equal(page.sent.length, 0);
  await page.fill('#l', 'https://script.google.com/x?t=1');
  await send(page, '#g');
  assert.deepEqual(page.sent, [{ s: 'Office-test', t: '', p: '', c: 'https://script.google.com/x?t=1' }]);
  await close(page);
}

async function openNetwork(browser) {
  const page = await open(browser, 'wifi-pick.html');
  await network(page, 'Neighbor <2>').tap();
  await page.fill('#p', 'short');  // must not follow to a network without one
  await page.locator('#y').tap();
  await network(page, 'Cafe').tap();
  assert(!await page.locator('#p').isVisible());
  await send(page, '#g');
  assert.deepEqual(page.sent, [{ s: 'Cafe', t: '', p: '', c: '' }]);
  await close(page);
}

async function hidden(browser) {
  const page = await open(browser, 'wifi-pick.html');
  await page.locator('label[for=o]').tap();
  assert.equal(await focused(page), 't');
  await page.locator('#g').tap();
  assert.equal(await step(page), '1/2');  // no name yet
  await page.fill('#t', 'Hidden');
  await page.press('#t', 'Enter');
  assert.equal(await page.locator('#m').innerText(), 'Hidden');
  assert(await page.getAttribute('#p', 'placeholder'));  // it may be open
  await page.fill('#p', 'password');
  await page.press('#p', 'Enter');
  await page.waitForURL(badge + 'save');
  assert.deepEqual(page.sent, [{ s: '', t: 'Hidden', p: 'password', c: '' }]);
  await close(page);
}

// A badge without a calendar link asks for it last. Skipping it sends the rest.
async function first(browser) {
  for (const skip of [false, true]) {
    const page = await open(browser, 'wifi-first.html');
    await network(page, 'Home').tap();
    assert.equal(await step(page), '2/3');
    await page.fill('#p', 'password');
    await page.locator('#g').tap();
    assert.equal(await step(page), '3/3');
    assert.equal(await focused(page), 'l');
    assert.equal(await drawing(page), 'i2');
    await page.locator('#g').tap();
    assert.equal(page.sent.length, 0);
    await page.fill('#l', skip ? 'https://scr' : 'https://script.google.com/x?t=1');
    await page.locator('#y').tap();
    assert.equal(await page.inputValue('#p'), 'password');
    await page.locator('#g').tap();
    await send(page, skip ? '#k' : '#g');
    assert.deepEqual(page.sent, [{ s: 'Home', t: '', p: 'password', c: skip ? '' : 'https://script.google.com/x?t=1' }]);
    await close(page);
  }
  // An open network goes straight to the link, and Back returns to the list.
  const page = await open(browser, 'wifi-first.html');
  await network(page, 'Cafe').tap();
  assert.equal(await step(page), '3/3');
  await page.locator('#y').tap();
  assert.equal(await step(page), '1/3');
  await close(page);
}

// After a wrong password the page opens on it, until another network is chosen.
async function wrong(browser) {
  const page = await open(browser, 'wifi-form.html');
  assert.equal(await step(page), '2/2');
  assert.equal(await page.locator('#m').innerText(), 'Neighbor <2>');
  assert.equal(await drawing(page), 'i4');
  assert(await page.locator('.e').isVisible());
  await fits(page);
  await page.locator('#y').tap();
  await network(page, 'Office').tap();
  assert.equal(await page.locator('.e').count(), 0);
  await page.locator('#y').tap();
  await network(page, 'Neighbor <2>').tap();
  assert(await page.locator('.e').isVisible());
  await close(page);
  for (let lang = 0; lang < 6; lang++)
    for (const width of [320, 390]) {
      const small = await open(browser, `wifi-wrong-${lang}.html`, { viewport: { width, height: 420 } });
      await fits(small);
      await close(small);
    }
}

async function withoutScripts(browser) {
  const page = await open(browser, 'wifi-first.html', { javaScriptEnabled: false });
  assert(await page.locator('#p').isVisible() && await page.locator('#l').isVisible() && await page.locator('#g').isVisible());
  assert(!await page.locator('.c').isVisible() && !await page.locator('#k').isVisible() && !await page.locator('#y').isVisible());
  assert.equal(await page.locator('img:visible').count(), 1);
  await network(page, 'Home').tap();
  await page.fill('#p', 'password');
  await send(page, '#g');
  assert.deepEqual(page.sent, [{ s: 'Home', t: '', p: 'password', c: '' }]);
  await close(page);
}

// Arrow keys only move along the list. Enter goes on.
async function keyboard(browser) {
  const page = await open(browser, 'wifi-pick.html', { hasTouch: false, isMobile: false });
  await page.focus('#r0');
  await page.keyboard.press('ArrowDown');
  assert.equal(await step(page), '1/2');
  assert(await page.locator('#g').isVisible());
  await page.keyboard.press('Enter');
  assert.equal(await page.locator('#m').innerText(), 'Neighbor <2>');
  await close(page);
}

(async () => {
  assert(folder, 'Usage: node test/portal.cjs <folder written by test/simulate.sh>');
  const browser = await chromium.launch({ executablePath: process.env.BROWSER });
  try {
    for (const check of [pick, link, openNetwork, hidden, first, wrong, withoutScripts, keyboard]) {
      await check(browser);
      console.log('PASS ', check.name);
    }
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
