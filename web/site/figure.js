// The badge on the start page: camera, light, names around it, zoom and shadow.
import * as T from './three.js';
import { apart, assemble, middle, printed, studio } from './model.js';
import { furnish } from './rooms.js';

const { smoothstep: smooth, lerp, clamp, degToRad } = T.MathUtils;
const right = new T.Vector3(1, 0, 0);
const svg = name => document.createElementNS('http://www.w3.org/2000/svg', name);
const $ = id => document.getElementById(id);
const lens26 = 2 * Math.tan(degToRad(13));  // height seen at a distance of 1

// Ambient light, main lamp, low lamp, brightness of the paper, color of the lamp.
const moods = {
  dawn: [.8, 1.6, .4, 1, '#fff4e6'], noon: [.95, 1.8, .4, 1, '#fffaf2'], dusk: [.75, 1.9, .5, .97, '#ffd3a6'],
  night: [.42, .8, 2.6, .76, '#a9c0ff'], back: [1.7, 3.2, 3, 1, '#fff4e6'],
};

// Where the light of the room comes from: higher at noon, low from the right at dusk.
const sunlight = { dawn: [-260, 360, 300], noon: [-150, 480, 260], dusk: [380, 230, 260], night: [-200, 420, 200] };

export async function create({ stage, box, paper, reduce, stacked, press, release, wait, tick, waiting, mode }) {
  const renderer = new T.WebGLRenderer({ antialias: true, alpha: true });
  renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
  renderer.toneMapping = T.NeutralToneMapping;
  const canvas = renderer.domElement;
  const scene = new T.Scene();
  studio(renderer, scene);
  const camera = new T.PerspectiveCamera(26, 1, 10, 3000);
  const lamp = new T.DirectionalLight('#fff4e6', 1.6);
  lamp.position.set(-90, 130, 120);
  const graze = new T.DirectionalLight('#eaf1ff', .4);
  graze.position.set(140, 70, 30);
  camera.add(lamp, graze);
  // In a room the light stays where it is and throws shadows.
  renderer.shadowMap.enabled = true;
  renderer.shadowMap.type = T.PCFSoftShadowMap;
  const day = new T.DirectionalLight('#fff4e6', 0);
  day.position.set(-210, 420, 300);
  day.castShadow = true;
  day.shadow.mapSize.set(2048, 2048);
  day.shadow.radius = 5;
  day.shadow.bias = -.0006;
  day.shadow.normalBias = .6;
  Object.assign(day.shadow.camera, { left: -420, right: 420, top: 380, bottom: -380, near: 60, far: 1300 });
  scene.add(day, day.target);
  const root = new T.Group();
  scene.add(camera, root);
  const { groups, picture, display } = await assemble(root, paper);
  const room = furnish(scene, middle);
  root.traverse(part => { if (part.isMesh) part.castShadow = part.receiveShadow = true; });
  box.prepend(canvas);

  const now = { theta: 17.7, phi: 90, room: 76, y: 0, t: 1, boot: 0, power: 0, side: 0, ambient: .8, main: 1.6, low: .4, paper: 1, inside: 0 };
  const goal = { ...now };
  const lens = { z: 1, x: 0, y: 0 }, aim = { z: 1, x: 0, y: 0 };
  const color = new T.Color('#fff4e6');
  const point = new T.Vector3(), up = new T.Vector3();
  const pins = [];
  let speed = 4, swing = 0, idle = true, scrub = false, dirty = true, w = 1, h = 1, last = 0;

  function stir() {
    dirty = true;
    stage.dataset.settled = false;
  }

  // t runs from the white case (0) through the loose parts to the drop (1).
  function pose(t) {
    const drop = smooth(t, .58, .71), white = 1 - smooth(t, .4, .55);
    const spread = Math.min(smooth(t, 0, .34), 1 - smooth(t, .68, .9));
    for (const [name, { group, materials }] of Object.entries(groups)) {
      let opacity = 1;
      group.position.fromArray(apart[name]).multiplyScalar(spread);
      if (printed.includes(name)) { group.position.x += 95 * (1 - drop); opacity = drop; }
      if (name.startsWith('white')) { group.position.x -= 95 * (1 - white); opacity = white; }
      if (name === 'wires') opacity = 1 - smooth(spread, 0, .05);
      if (name in now) group.position.x -= .65 * now[name];
      group.visible = opacity > .01;
      for (const material of materials) {
        const fade = opacity < 1;
        if (material.transparent !== fade) { material.transparent = fade; material.needsUpdate = true; }
        material.opacity = opacity;
      }
    }
    const flat = Math.min(smooth(t, 0, .28), 1 - smooth(t, .84, 1));
    root.quaternion.setFromAxisAngle(right, -Math.PI / 2 * flat);
    root.position.copy(middle).negate().applyQuaternion(root.quaternion);
    return flat;
  }
  function project(x, y, z) {
    point.set(x, y, z).applyMatrix4(root.matrixWorld).project(camera);
    return { x: (point.x + 1) * w / 2, y: (1 - point.y) * h / 2 };
  }

  // Moves every value toward its goal. Returns whether anything still moves.
  function settle(dt) {
    const k = reduce.matches ? 1 : 1 - Math.exp(-dt * speed);
    const quick = reduce.matches ? 1 : 1 - Math.exp(-dt * 14);
    let moving = false;
    const follow = (values, goals, rate) => {
      for (const name of Object.keys(goals)) {
        const near = Math.abs(goals[name] - values[name]) < .0006;
        values[name] = near || (name === 't' && scrub) ? goals[name] : lerp(values[name], goals[name], rate);
        if (!near) moving = true;
      }
    };
    // Room for the title on the menu, or on a phone for the two labels or for Rabisco.
    goal.side = stacked() ? { live: .1, day: -.175 }[mode()] || 0 : { menu: -.05, day: -.02 }[mode()] || 0;
    follow(now, goal, k);
    follow(lens, aim, quick);
    if (Math.abs(lamp.color.r - color.r) + Math.abs(lamp.color.b - color.b) > .004) { lamp.color.lerp(color, k); moving = true; }
    return moving;
  }

  function frame(time) {
    requestAnimationFrame(frame);
    // The story follows the clock even where drawing is slow.
    const real = Math.min(.6, (time - last) / 1000), dt = Math.min(.05, real);
    last = time;
    if (box.clientWidth !== w || box.clientHeight !== h) {
      w = box.clientWidth;
      h = box.clientHeight;
      if (!w || !h) return;
      renderer.setSize(w, h, false);
      camera.aspect = w / h;
      for (const pin of pins) pin.still = 0;
      dirty = true;
    }
    tick(real);
    const sway = idle && !reduce.matches;
    const moving = room.step(real, reduce.matches) | settle(dt);
    if (!moving && !dirty && !sway) { stage.dataset.settled = !waiting(); return; }
    dirty = false;
    stage.dataset.settled = false;
    if (sway) swing += dt;
    draw(sway ? Math.sin(swing * .8) * 5 : 0);
  }

  function draw(sway) {
    const stack = stacked(), menu = mode() === 'menu', { z } = lens;
    lamp.intensity = now.main * (1 - .72 * now.inside);
    graze.intensity = now.low * (1 - .5 * now.inside);
    day.intensity = now.main * .95 * now.inside;
    day.color.copy(lamp.color);
    scene.environmentIntensity = now.ambient * (1 - .22 * now.inside);
    display.material.color.setScalar(now.paper);
    const flat = pose(now.t);
    // Stacked, the badge moves down below the clock and the balloon.
    const top = menu ? 120 : 196, base = $('foot').offsetHeight + 44, free = stack ? h - top - base : h;
    const need = lerp(stack ? Math.max(73, now.room) : now.room, 128, flat);
    const distance = Math.max(need * h / free / lens26, need * (menu && stack ? 1.04 : .8) / lens26 / camera.aspect) + 20;
    camera.setViewOffset(w * z, h * z, w * (now.side + lens.x) * z, ((stack ? (base - top) / 2 : 0) + h * lens.y) * z, w, h);
    camera.position.setFromSphericalCoords(distance, degToRad(clamp(now.phi, 10, 170)), degToRad(now.theta + sway));
    camera.lookAt(0, 0, 0);
    camera.position.add(up.set(0, stack ? 0 : now.y, 0));
    scene.updateMatrixWorld();
    renderer.render(scene, camera);
    ground(flat, h * z / (distance - 20) / lens26);
    for (const pin of pins) place(pin, stack, z);
    balloon(stack);
    rings(stack);
  }

  // A shadow on the ground while she stands.
  function ground(flat, scale) {
    const feet = [-15, 15].flatMap(x => [-9, 6].map(z => project(x, -4.6, z).y));
    $('shade').style.transform = `translate(${project(0, -5, -2).x - 50}px, ${Math.max(...feet) - 13}px) scaleX(${scale * .5})`;
    $('shade').style.opacity = (1 - flat) ** 3 * (1 - now.inside);
  }

  function place(pin, stack, z) {
    const { button, side, key } = pin;
    const at = project(...pin.at), wide = button.offsetWidth, tall = button.offsetHeight / 2;
    let x, y, tip;
    if (key) {
      x = clamp(at.x + (stack ? 16 : 44), 2, w - wide - 8);
      // Both labels stay on the stage without covering each other.
      y = clamp(at.y + pin.lift * h, tall + (key === 'power' ? 66 : 6), h - tall - (key === 'boot' ? 132 : 72));
      tip = x + 4;
    } else {
      // Placed as if there were no zoom, then carried along by it.
      const flatY = at.y / z + h * lens.y + pin.lift * h;
      const reach = stack ? Math.min(w * .31, 220) : 196 * h / 620;
      const left = clamp(w * (stack ? .5 : .55) + side * reach - (side < 0 ? wide : 0), 2, w - wide - 2);
      const edge = side < 0 ? left + wide - 4 : left + 4;
      // Names hold still. Only their lines follow the sway.
      if (!pin.still && Math.abs(now.theta - goal.theta) + Math.abs(now.room - goal.room) < .5) pin.still = flatY;
      tip = (edge - w * lens.x) * z;
      x = tip - (edge - left);
      y = ((idle && pin.still || flatY) - h * lens.y) * z;
      button.style.visibility = z > 1.12 && (at.x < 0 || at.x > w || at.y < 0 || at.y > h) ? 'hidden' : '';
    }
    button.style.transform = `translate(${x}px, ${y - tall}px)`;
    pin.path.setAttribute('d', `M${tip} ${y}L${at.x} ${at.y}`);
    pin.dot.setAttribute('cx', at.x);
    pin.dot.setAttribute('cy', at.y);
  }

  // Rabisco sings the chimes, so the words pop up over his head.
  function rings(stack) {
    const at = project(...room.beak()), edge = stack ? 90 : 170;
    $('rings').style.setProperty('--x', `${Math.round(clamp(at.x, edge, w - edge))}px`);
    $('rings').style.setProperty('--y', `${Math.round(clamp(at.y - 14, stack ? 190 : 150, h * .7))}px`);
  }

  // Beside her display, or above her when stacked.
  function balloon(stack) {
    const bubble = $('bubble');
    if (bubble.hidden) return;
    const { offsetWidth: wide, offsetHeight: tall } = bubble;
    const skin = [-21, 21.7].flatMap(x => [-13, 6].map(z => project(x, 40, z)));
    const x = stack ? Math.max(16, (w - wide) / 2) : clamp(Math.max(...skin.map(p => p.x)) + 24, w * .56, w - wide - 20);
    const y = stack ? (w < 530 ? 88 : 112) : clamp(skin.reduce((sum, p) => sum + p.y, 0) / 4 - tall / 2, 40, h * .5);
    // As a transform, the position would be scaled by the entrance too.
    bubble.style.translate = `${Math.round(x)}px ${Math.round(y)}px`;
  }

  /* Turning and zooming */
  // The lens is a crop of the picture. It keeps the point under the mouse in place.
  function zoom(z, x = w / 2, y = h / 2) {
    z = clamp(z, 1, 4);
    aim.x = clamp(aim.x + x / w * (1 / aim.z - 1 / z), 0, 1 - 1 / z);
    aim.y = clamp(aim.y + y / h * (1 / aim.z - 1 / z), 0, 1 - 1 / z);
    aim.z = z;
    stage.classList.toggle('near', z > 1.12);
  }
  const reset = () => zoom(1);
  const local = event => {
    const area = box.getBoundingClientRect();
    return [event.clientX - area.x, event.clientY - area.y];
  };
  const fingers = new Map();
  let drag, pinch;
  const gap = () => {
    const [a, b] = [...fingers.values()];
    return { size: Math.hypot(a.clientX - b.clientX, a.clientY - b.clientY) || 1, at: local({ clientX: (a.clientX + b.clientX) / 2, clientY: (a.clientY + b.clientY) / 2 }) };
  };
  const ray = new T.Raycaster();
  function button(event) {
    const [x, y] = local(event);
    ray.setFromCamera(new T.Vector2(x / w * 2 - 1, 1 - y / h * 2), camera);
    const name = ray.intersectObjects(Object.values(groups).filter(part => part.group.visible).map(part => part.group), true)[0]?.object.userData.part;
    return ['boot', 'power'].includes(name) && name;
  }
  canvas.addEventListener('wheel', event => {
    const pixels = event.deltaY * [1, 32, h][event.deltaMode];
    // All the way out, the page scrolls as usual.
    if (!pixels || (aim.z === 1 && pixels > 0)) return;
    event.preventDefault();
    wait();
    zoom(aim.z * Math.exp(-clamp(pixels, -240, 240) * (event.ctrlKey ? .01 : .0022)), ...local(event));
  }, { passive: false });
  canvas.addEventListener('dblclick', event => {
    if (mode() === 'live' && button(event)) return;
    wait();
    if (aim.z > 1) reset();
    else zoom(2.4, ...local(event));
  });
  canvas.addEventListener('pointerdown', event => {
    const name = mode() === 'live' && button(event);
    if (name) return press(name, event.pointerId);
    if (event.pointerType === 'touch') fingers.set(event.pointerId, event);
    if (fingers.size === 2) {
      wait();
      drag = undefined;
      pinch = { size: gap().size, z: aim.z };
    } else if (event.button === 0) {
      drag = event;
      idle = false;
    }
  });
  addEventListener('pointermove', event => {
    if (fingers.has(event.pointerId)) fingers.set(event.pointerId, event);
    if (pinch && fingers.size === 2) {
      const { size, at } = gap();
      return zoom(pinch.z * size / pinch.size, ...at);
    }
    if (!drag || event.pointerId !== drag.pointerId) return;
    wait();
    speed = Math.max(speed, 8);
    goal.theta -= (event.clientX - drag.clientX) * .45 / aim.z;
    if (event.pointerType === 'mouse') goal.phi = clamp(goal.phi - (event.clientY - drag.clientY) * .35 / aim.z, 10, 170);
    drag = event;
  });
  for (const type of ['pointerup', 'pointercancel']) addEventListener(type, event => {
    fingers.delete(event.pointerId);
    if (fingers.size < 2) pinch = undefined;
    if (event.pointerId === drag?.pointerId) drag = undefined;
  });

  $('shade').hidden = false;
  renderer.compile(scene, camera);
  requestAnimationFrame(frame);

  return {
    touch() { stir(); },
    sing(beats) { room.sing(beats); },
    greet() { room.greet(); stir(); },
    repaint() { picture.needsUpdate = true; stir(); },
    look([theta, phi, room, y], rate) { Object.assign(goal, { theta, phi, room, y }); speed = rate; stir(); },
    // Her desk at some time of the day, or nothing around her.
    place(name) { room.go(name); stage.classList.toggle('room', !!name); goal.inside = Number(!!name); stir(); },
    light(name) {
      const [ambient, main, low, white, tint] = moods[name];
      Object.assign(goal, { ambient, main, low, paper: white });
      day.position.set(...sunlight[name] || sunlight.dawn);
      color.set(tint);
      stir();
    },
    press(name, down) {
      goal[name] = Number(down);
      stir();
      pins.find(pin => pin.key === name)?.button.classList.toggle('down', down);
    },
    swap(t) { scrub = true; goal.t = t; stir(); },
    leave() {
      reset();
      scrub = false;
      idle = mode() === 'menu';
      Object.assign(goal, { t: 1, boot: 0, power: 0 });
      if (mode() !== 'day') this.place('');
      for (const pin of pins.splice(0)) { pin.button.remove(); pin.group.remove(); }
      stir();
    },
    // Names around her, or the labels of her two buttons.
    name(list) {
      for (const item of list) {
        const button = document.createElement('button'), group = svg('g'), path = svg('path'), dot = svg('circle');
        dot.setAttribute('r', 4);
        group.append(path, dot);
        box.querySelector('svg').append(group);
        button.className = item.key ? 'pin key' : 'pin';
        if (item.key) {
          button.innerHTML = `<small>${item.title}<svg aria-hidden="true"><use href="icons.svg#${item.sign}"/></svg></small><b>…</b>`;
          button.onpointerdown = event => { button.setPointerCapture(event.pointerId); press(item.key, event.pointerId); };
          // Keyboards and screen readers click without a pointer.
          button.onclick = event => {
            if (event.detail) return;
            press(item.key, 'click');
            setTimeout(() => release('click'), 70);
          };
          button.oncontextmenu = event => event.preventDefault();
        } else {
          button.textContent = item.label;
          button.onclick = item.open;
        }
        box.append(button);
        pins.push({ ...item, button, group, path, dot });
      }
      stir();
    },
    job(name, text) {
      const label = pins.find(pin => pin.key === name)?.button.querySelector('b');
      if (label) label.textContent = text;
      stir();
    },
    keyboard(event) {
      if ('+='.includes(event.key)) { wait(); zoom(aim.z * 1.3); }
      else if (event.key === '-') zoom(aim.z / 1.3);
      else if (event.key === '0') reset();
    },
  };
}
