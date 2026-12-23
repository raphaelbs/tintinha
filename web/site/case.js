// The 3D case. app.js loads this module, three.js and the model on first use.
import * as T from './three.js';
import { press, release } from './badge.js';
import { t as say } from './i18n.js';

const $ = id => document.getElementById(id);
const viewer = $('viewer');
const amount = $('amount');
const reduce = matchMedia('(prefers-reduced-motion: reduce)');
const { smoothstep: smooth, lerp } = T.MathUtils;

// Millimeters, in the axes of the case CAD: X right, Y toward the tip of the
// drop, Z toward the viewer. The back of the circuit board is the origin.
const middle = new T.Vector3(.4, 30, -1.4);
const hinge = new T.Vector3(0, -3.4, -8.4);
const right = new T.Vector3(1, 0, 0);

// Where each part goes when the case comes apart.
const apart = {
  scarf: [0, 0, 64], front: [0, 0, 47], boot: [13, 0, 47], power: [13, 0, 47],
  'usb-plug': [0, -17, 47], 'sd-plug': [22, 0, 47], board: [0, 0, 19], screen: [0, 0, 19],
  'standoff-left': [0, 0, 1], 'standoff-right': [0, 0, 1], speaker: [0, 0, 1],
  'pointed-left': [0, 0, 1], 'pointed-right': [0, 0, 1],
  insulator: [0, 0, -13], battery: [0, 0, -19], cover: [0, 0, -31], clip: [0, 0, -44],
  'machine-left': [0, 0, -57], 'machine-right': [0, 0, -57], wires: [0, 0, 0],
  'white-front': [0, 0, 47], 'white-back': [0, 0, -34],
};
const printed = ['front', 'scarf', 'boot', 'power', 'cover', 'clip', 'usb-plug', 'sd-plug'];
const lid = ['cover', 'clip', 'machine-left', 'machine-right'];
const members = {
  standoffs: ['standoff-right', 'standoff-left'], pointed: ['pointed-left', 'pointed-right'],
  machine: ['machine-right', 'machine-left'], buttons: ['power', 'boot'], board: ['board', 'screen'],
};
const reused = ['board', 'speaker', 'battery', 'insulator', 'standoffs', 'pointed', 'machine'];

// Camera angles in degrees, then the room the model needs around its center.
const views = {
  closed: { angle: [28, 76], size: [50, 66], center: [0, 0, 0] },
  open: { angle: [214, 64], size: [76, 100], center: [0, -15, -22] },
  exploded: { angle: [32, 64], size: [104, 134], center: [0, 0, 3], flat: 1 },
  reuse: { angle: [32, 66], size: [92, 128], center: [0, 0, 1], flat: 1 },
};
const captions = {
  closed: 'Drag to turn it. Tap Bip or Pop to use the badge.',
  open: 'Two short screws hold the clip and the cover. Two teeth hold the bottom edge.',
  exploded: 'Tap a part to find out what it is.',
};
const steps = [
  [.16, 'This is the Waveshare badge in its white case.'],
  [.43, 'Take off the white shell and keep everything inside.'],
  [.6, 'You reuse all of these parts. Buy nothing else.'],
  [.93, 'Print the drop and move the same parts in.'],
  [2, 'Same badge, new case.'],
];

const renderer = new T.WebGLRenderer({ antialias: true, alpha: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.toneMapping = T.NeutralToneMapping;
const canvas = renderer.domElement;
canvas.tabIndex = 0;
canvas.setAttribute('role', 'application');
canvas.setAttribute('aria-label', say('3D model of the case. Drag or use the arrow keys to turn it. Press plus or minus to zoom.'));
viewer.prepend(canvas);

const scene = new T.Scene();
scene.environment = new T.PMREMGenerator(renderer).fromScene(new T.RoomEnvironment(), .04).texture;
scene.environmentIntensity = .75;
const camera = new T.PerspectiveCamera(26, 1, 10, 3000);
const lamp = new T.DirectionalLight('#fff4e6', 1.9);
lamp.position.set(-90, 130, 120);
camera.add(lamp);
scene.add(camera);
const root = new T.Group();
scene.add(root);

const controls = new T.OrbitControls(camera, canvas);
controls.enablePan = false;
controls.enableDamping = !reduce.matches;
controls.dampingFactor = .09;

const parts = {};
let view, picked, flight, playing, dirty = true, last = 0, sizes = [1, 1];

function invalidate() {
  dirty = true;
  viewer.dataset.settled = false;
}

// The firmware's own canvas becomes the display of the model.
const paper = document.querySelector('.screen canvas');
const picture = new T.CanvasTexture(paper);
picture.colorSpace = T.SRGBColorSpace;
picture.magFilter = T.NearestFilter;
picture.anisotropy = 8;
paper.addEventListener('paint', () => { picture.needsUpdate = true; invalidate(); });

const { scene: model } = await new T.GLTFLoader().loadAsync(new URL('case.glb', import.meta.url).href);
for (const node of [...model.children]) {
  const group = new T.Group();
  const center = node.position.clone();
  const materials = [];
  node.traverse(mesh => {
    if (!mesh.isMesh) return;
    mesh.material = mesh.material.clone();
    mesh.userData.part = node.name;
    materials.push(mesh.material);
  });
  group.add(node);
  root.add(group);
  parts[node.name] = { group, center, materials, offset: new T.Vector3(), swing: 0, opacity: 1, goal: { offset: new T.Vector3() } };
}
const display = new T.Mesh(new T.PlaneGeometry(27, 27), new T.MeshBasicMaterial({ map: picture, toneMapped: false }));
display.position.set(0, 26.2, 4.5);
display.userData.part = 'screen';
parts.screen.group.add(display);
parts.screen.materials.push(display.material);

function owner(name) {
  return Object.keys(members).find(id => members[id].includes(name)) || name;
}

// The goal for every part at this point of the view's slider.
function pose() {
  const t = Number(amount.value) / 100;
  const swap = view === 'reuse';
  const drop = swap ? smooth(t, .5, .67) : 1;
  const white = swap ? 1 - smooth(t, .4, .55) : 0;
  const gather = 1 - smooth(t, .68, .9);
  const spread = swap ? Math.min(smooth(t, 0, .34), gather) : view === 'exploded' ? t : 0;
  for (const [name, part] of Object.entries(parts)) {
    const own = printed.includes(name);
    const { offset } = part.goal;
    offset.fromArray(apart[name]).multiplyScalar(spread);
    part.goal.opacity = 1;
    if (own && swap) {
      offset.x += 95 * (1 - drop);
      part.goal.opacity = drop;
    }
    if (name.startsWith('white')) {
      offset.x -= 95 * (1 - white);
      part.goal.opacity = white;
    }
    if (name === 'wires') part.goal.opacity = 1 - smooth(spread, 0, .05);
    // Bip and Pop sink on the model as they do on the flat render.
    if (name in names && $(name).classList.contains('pressed')) offset.x -= .65;
    part.goal.swing = view === 'open' && lid.includes(name) ? -1.95 : 0;
  }
  const flat = swap ? Math.min(smooth(t, 0, .28), 1 - smooth(t, .84, 1)) : views[view].flat || 0;
  // Closed, either case is a third of the height it has when taken apart.
  const scale = swap ? lerp(1.5, 1, flat) : 1;
  return { flat, scale, center: views[view].center, labels: view === 'exploded' ? t > .55 : swap && spread > .8 };
}
const names = { boot: 1, power: 1 };

const swing = new T.Quaternion();
const point = new T.Vector3();
const rest = { flat: 0, scale: 1, center: new T.Vector3() };

function settle(dt) {
  const target = pose();
  // The slider is followed closely. A change of view takes its time.
  const k = reduce.matches ? 1 : 1 - Math.exp(-dt * (playing || dragging ? 22 : 6.5));
  let moving = false;
  const follow = (from, to, epsilon) => {
    const next = Math.abs(to - from) < epsilon ? to : lerp(from, to, k);
    if (next !== to) moving = true;
    return next;
  };
  for (const part of Object.values(parts)) {
    for (const axis of ['x', 'y', 'z']) part.offset[axis] = follow(part.offset[axis], part.goal.offset[axis], .02);
    part.swing = follow(part.swing, part.goal.swing, .002);
    part.opacity = follow(part.opacity, part.goal.opacity, .01);
    swing.setFromAxisAngle(right, part.swing);
    part.group.quaternion.copy(swing);
    part.group.position.copy(hinge).negate().applyQuaternion(swing).add(hinge).add(part.offset);
    part.group.visible = part.opacity > .01;
    for (const material of part.materials) {
      const fade = part.opacity < 1;
      if (material.transparent !== fade) { material.transparent = fade; material.needsUpdate = true; }
      material.opacity = part.opacity;
    }
  }
  rest.flat = follow(rest.flat, target.flat, .001);
  rest.scale = follow(rest.scale, target.scale, .001);
  ['x', 'y', 'z'].forEach((axis, i) => { rest.center[axis] = follow(rest.center[axis], target.center[i], .02); });
  root.quaternion.setFromAxisAngle(right, -Math.PI / 2 * rest.flat);
  root.scale.setScalar(rest.scale);
  root.position.copy(middle).add(rest.center).multiplyScalar(-rest.scale).applyQuaternion(root.quaternion);
  return { moving, labels: target.labels };
}

// The distance at which this view fits the stage, leaving a side for labels.
function distance() {
  const [w, h] = views[view].size;
  const aspect = sizes[0] / sizes[1];
  const half = Math.tan(camera.fov * Math.PI / 360);
  return Math.max(h / 2 / half, w / 2 / half / aspect) * 1.04 + 25;
}

const orbit = new T.Spherical();
function fly(dt) {
  if (!flight) return;
  orbit.setFromVector3(camera.position);
  const k = reduce.matches ? 1 : 1 - Math.exp(-dt * 6);
  const turn = Math.atan2(Math.sin(flight.theta - orbit.theta), Math.cos(flight.theta - orbit.theta));
  orbit.theta += turn * k;
  orbit.phi = lerp(orbit.phi, flight.phi, k);
  orbit.radius = lerp(orbit.radius, flight.radius, k);
  if (k === 1 || (Math.abs(turn) < .001 && Math.abs(orbit.radius - flight.radius) < .2)) flight = undefined;
  camera.position.setFromSpherical(orbit);
}

// Labels sit in two columns. A line joins each one to its part.
const lines = viewer.querySelector('svg');
const tags = new Map();
for (const row of document.querySelectorAll('[data-part]')) {
  const id = row.dataset.part;
  const tag = document.createElement('span');
  tag.className = 'tag' + (reused.includes(id) ? ' reused' : '');
  tag.textContent = row.dataset.tag || row.querySelector('strong').textContent;
  tag.onclick = () => pick(id);
  const line = document.createElementNS('http://www.w3.org/2000/svg', 'path');
  lines.append(line);
  $('tags').append(tag);
  tags.set(id, { tag, line, row, side: 0 });
}

function label(show) {
  const [w, h] = sizes;
  const columns = { '-1': [], 1: [] };
  // A short stage has no room for every name. The caption still has them.
  const roomy = h > (view === 'exploded' ? 200 : 115);
  for (const [id, item] of tags) {
    const on = show && (view === 'exploded' || reused.includes(id)) && (roomy || id === picked);
    item.tag.hidden = !on;
    item.line.style.display = on ? '' : 'none';
    if (!on) { item.side = 0; continue; }
    const list = (members[id] || [id]).map(name => {
      const part = parts[name];
      point.copy(part.center).applyMatrix4(part.group.matrixWorld).project(camera);
      return { x: (point.x + 1) * w / 2, y: (1 - point.y) * h / 2 };
    });
    // Keep a label on its side until the part is clearly on the other one.
    const x = list.reduce((sum, p) => sum + p.x, 0) / list.length - w / 2;
    if (!item.side) item.side = Number(item.row.dataset.side);
    else if (x * item.side < -.13 * w) item.side *= -1;
    item.at = list.sort((a, b) => (b.x - a.x) * item.side)[0];
    columns[item.side].push(item);
  }
  for (const side of [-1, 1]) {
    const column = columns[side].sort((a, b) => a.at.y - b.at.y);
    const gap = Math.min(w < 480 ? 27 : 36, (h - 24) / Math.max(1, column.length));
    let y = 0;
    for (const item of column) { item.y = y = Math.max(item.at.y, y + gap, gap / 2 + 4); }
    let limit = h - gap / 2 - 4;
    for (const item of column.reverse()) { item.y = Math.min(item.y, limit); limit = item.y - gap; }
    for (const item of column) {
      const width = item.tag.offsetWidth;
      const x = side < 0 ? 0 : w - width;
      item.tag.style.transform = `translate(${x}px, ${item.y}px) translateY(-50%)`;
      const from = side < 0 ? width + 2 : x - 2;
      item.line.setAttribute('d', `M${from} ${item.y}h${side * -8}L${item.at.x} ${item.at.y}`);
    }
  }
}

function frame(now) {
  requestAnimationFrame(frame);
  const dt = Math.min(.05, (now - last) / 1000);
  last = now;
  if (viewer.hidden) return;
  if (playing) advance(dt);
  fly(dt);
  if (controls.update()) dirty = true;
  if (!dirty && !flight) return;
  const { moving, labels } = settle(dt);
  dirty = moving || !!flight || !!playing;
  scene.updateMatrixWorld();
  renderer.render(scene, camera);
  label(labels);
  viewer.dataset.settled = !dirty;
}

// The swap plays once, with a pause while every reused part is in sight.
function advance(dt) {
  playing.time += dt;
  const t = playing.time;
  const value = t < 3 ? .5 * t / 3 : t < 5.2 ? .5 : .5 + .5 * (t - 5.2) / 3.4;
  amount.value = 100 * Math.min(1, value);
  if (value >= 1) playing = undefined;
  tell();
}

function tell() {
  const row = picked && tags.get(picked).row;
  const t = Number(amount.value) / 100;
  const text = row ? `${row.querySelector('strong').textContent}. ${row.querySelector('small').textContent}`
    : say(captions[view] || steps.find(([until]) => t < until)[1]);
  if ($('caption').textContent !== text) $('caption').textContent = text;
  invalidate();
}

export function pick(id) {
  picked = id === picked ? undefined : id;
  if (picked && ['closed', 'open'].includes(view)) show('exploded', true);
  for (const [key, { tag, line, row }] of tags) {
    const on = key === picked;
    row.setAttribute('aria-pressed', on);
    tag.classList.toggle('picked', on);
    line.classList.toggle('picked', on);
    for (const name of members[key] || [key]) {
      for (const material of parts[name].materials) material.emissive?.set(on ? '#1d5fc4' : '#000');
    }
  }
  tell();
}

export function show(name, keep) {
  view = name;
  playing = undefined;
  if (!keep && picked) pick(picked);
  for (const button of document.querySelectorAll('[data-view]')) {
    button.setAttribute('aria-pressed', button.dataset.view === name);
  }
  $('slide').hidden = !['exploded', 'reuse'].includes(name);
  amount.setAttribute('aria-label', say(name === 'reuse' ? 'Move from the white case to the drop' : 'Distance between the parts'));
  [$('near').textContent, $('far').textContent] = (name === 'reuse' ? ['White case', 'Drop'] : ['Together', 'Apart']).map(text => say(text));
  amount.value = 100;
  if (name === 'reuse') {
    // Without motion, open on the parts instead of playing the swap.
    amount.value = reduce.matches ? 50 : 0;
    if (!reduce.matches) playing = { time: -.7 };
  }
  measure();
  const [theta, phi] = views[name].angle.map(T.MathUtils.degToRad);
  flight = { theta, phi, radius: distance() };
  viewer.dataset.pose = name;
  tell();
}

function measure() {
  const { clientWidth: w, clientHeight: h } = viewer;
  if (!w || !h || (sizes[0] === w && sizes[1] === h)) return;
  const before = view && distance();
  sizes = [w, h];
  renderer.setSize(w, h);
  lines.setAttribute('viewBox', `0 0 ${w} ${h}`);
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  if (view) {
    const ratio = distance() / before;
    camera.position.multiplyScalar(ratio);
    if (flight) flight.radius = distance();
    controls.minDistance = distance() * .35;
    controls.maxDistance = distance() * 1.7;
  }
  invalidate();
}
new ResizeObserver(measure).observe(viewer);

let dragging = false;
amount.onpointerdown = () => { dragging = true; };
addEventListener('pointerup', () => { dragging = false; });
amount.oninput = () => {
  playing = undefined;
  tell();
};
controls.addEventListener('start', () => { flight = undefined; });
controls.addEventListener('change', invalidate);

const ray = new T.Raycaster();
function hit(event) {
  const box = canvas.getBoundingClientRect();
  ray.setFromCamera(new T.Vector2((event.clientX - box.x) / box.width * 2 - 1, 1 - (event.clientY - box.y) / box.height * 2), camera);
  const found = ray.intersectObjects(Object.values(parts).filter(p => p.group.visible).map(p => p.group), true)[0];
  return found?.object.userData.part;
}

let start;
canvas.addEventListener('pointerdown', event => {
  if (!event.isPrimary || event.button !== 0) { start = undefined; return; }
  start = { x: event.clientX, y: event.clientY };
  const name = hit(event);
  if (view === 'closed' && name in names) {
    controls.enabled = false;
    start.key = name;
    press(name, 'model');
  }
}, { capture: true });
for (const type of ['pointerup', 'pointercancel']) addEventListener(type, event => {
  if (!start || !event.isPrimary) return;
  if (start.key) {
    release(start.key, 'model');
    controls.enabled = true;
  } else if (type === 'pointerup' && view !== 'closed' && Math.hypot(event.clientX - start.x, event.clientY - start.y) < 6) {
    const name = hit(event);
    const id = name && owner(name);
    if (id && tags.has(id)) pick(id);
    else if (picked) pick(picked);
  }
  start = undefined;
});
canvas.addEventListener('pointermove', event => {
  if (event.buttons || event.pointerType !== 'mouse') return;
  const name = hit(event);
  canvas.style.cursor = name && (view !== 'closed' || name in names) ? 'pointer' : '';
});
canvas.addEventListener('keydown', event => {
  const turn = { ArrowLeft: [-.14, 0], ArrowRight: [.14, 0], ArrowUp: [0, -.12], ArrowDown: [0, .12] }[event.key];
  const zoom = { '+': .88, '=': .88, '-': 1.14 }[event.key];
  if (!turn && !zoom || event.metaKey || event.ctrlKey || event.altKey) return;
  // Down belongs to Pop everywhere else on the page.
  event.preventDefault();
  event.stopPropagation();
  flight = undefined;
  orbit.setFromVector3(camera.position);
  if (turn) { orbit.theta += turn[0]; orbit.phi = T.MathUtils.clamp(orbit.phi + turn[1], .05, 3.09); }
  else orbit.radius = T.MathUtils.clamp(orbit.radius * zoom, controls.minDistance, controls.maxDistance);
  camera.position.setFromSpherical(orbit);
  invalidate();
});
new MutationObserver(invalidate).observe($('boot'), { attributeFilter: ['class'] });
new MutationObserver(invalidate).observe($('power'), { attributeFilter: ['class'] });

for (const button of document.querySelectorAll('[data-view]')) button.onclick = () => show(button.dataset.view);
for (const { row } of tags.values()) row.onclick = () => pick(row.dataset.part);

view = 'closed';
measure();
camera.position.setFromSphericalCoords(distance() * 1.15, T.MathUtils.degToRad(80), T.MathUtils.degToRad(-12));
controls.minDistance = distance() * .35;
controls.maxDistance = distance() * 1.7;
show('closed');
requestAnimationFrame(frame);
