// The desk where she lives, in the millimeters and axes of the case. Everything has
// its real size, so people can tell how small she is. The same desk goes through the
// whole day: the laptop opens, takes a call and closes, and at night the lamp is on.
import * as T from './three.js';
import { corners, points, scale } from './rabisco.js';

const FLOOR = -4.64;  // her feet
const SIZE = .72;     // Rabisco beside her, as in the drawings
const { clamp, degToRad, lerp } = T.MathUtils;
const paint = (color, rest = {}) => new T.MeshStandardMaterial({ color, roughness: .75, ...rest });
const colors = {
  orange: '#ee6a33', cream: '#f4ead6', leaf: '#4c9a74', moss: '#357a5a', navy: '#2b4566', silver: '#c9d1d9', ink: '#1c2733',
  white: '#fdfdfb', yellow: '#f5ab2e', pink: '#e99a92', coffee: '#4a2e1f', soil: '#5b4436', paper: '#fbf6ea', wood: '#d8b083',
};
const skins = {};
const skin = name => skins[name] ||= paint(colors[name]);

function mesh(geometry, material, [x, y, z] = [0, 0, 0], [a, b, c] = [0, 0, 0]) {
  const item = new T.Mesh(geometry, typeof material === 'string' ? skin(material) : material);
  item.position.set(x, y, z);
  item.rotation.set(degToRad(a), degToRad(b), degToRad(c));
  item.castShadow = item.receiveShadow = true;
  return item;
}
function group(at, turn = 0, ...items) {
  const thing = new T.Group();
  thing.position.set(...at);
  thing.rotation.y = degToRad(turn);
  thing.add(...items);
  return thing;
}
// A flat thing with round corners and soft edges, lying on y.
function slab(w, d, h, corner, soft, material, [x, y, z] = [0, 0, 0]) {
  const shape = new T.Shape(), a = w / 2 - soft, b = d / 2 - soft, r = Math.max(.1, corner - soft);
  shape.moveTo(-a + r, -b).lineTo(a - r, -b).absarc(a - r, -b + r, r, -Math.PI / 2, 0).lineTo(a, b - r).absarc(a - r, b - r, r, 0, Math.PI / 2)
    .lineTo(-a + r, b).absarc(-a + r, b - r, r, Math.PI / 2, Math.PI).lineTo(-a, -b + r).absarc(-a + r, -b + r, r, Math.PI, Math.PI * 1.5);
  const form = new T.ExtrudeGeometry(shape, { depth: h - 2 * soft, bevelEnabled: true, bevelSize: soft, bevelThickness: soft, bevelSegments: 4, curveSegments: 12 });
  form.rotateX(-Math.PI / 2);
  form.translate(0, soft, 0);
  return mesh(form, material, [x, y, z]);
}
const tube = (r1, r2, h, material, [x, y, z] = [0, 0, 0], sides = 48) => mesh(new T.CylinderGeometry(r2, r1, h, sides), material, [x, y + h / 2, z]);
const lathe = (profile, material, at) => mesh(new T.LatheGeometry(profile.map(([x, y]) => new T.Vector2(x, y)), 72), material, at);
const curve = list => new T.CatmullRomCurve3(list.map(p => new T.Vector3(...p)));
const cord = (list, r, material, sides = 14) => mesh(new T.TubeGeometry(curve(list), 64, r, sides), material);

// A picture on a flat thing, drawn once. 1 unit is `dots` pixels.
function picture(w, h, draw, dots = 4) {
  const canvas = document.createElement('canvas');
  canvas.width = w * dots;
  canvas.height = h * dots;
  const pen = canvas.getContext('2d');
  pen.scale(dots, dots);
  draw(pen);
  const map = new T.CanvasTexture(canvas);
  map.colorSpace = T.SRGBColorSpace;
  map.anisotropy = 8;
  return map;
}
const block = (pen, color, x, y, w, h, r = 3) => { pen.fillStyle = color; pen.beginPath(); pen.roundRect(x, y, w, h, r); pen.fill(); };
function flat(w, d, map, at) {
  const sheet = mesh(new T.PlaneGeometry(w, d), new T.MeshStandardMaterial({ map, roughness: .8 }), at, [-90, 0, 0]);
  sheet.castShadow = false;
  return sheet;
}

const grain = pen => {
  pen.fillStyle = '#d9ab78';
  pen.fillRect(0, 0, 256, 128);
  // Long, soft lines that meet again at the edges.
  for (let i = 0; i < 46; i++) {
    const y = (i * 53.7) % 128, sway = 1 + i % 4;
    pen.strokeStyle = i % 3 ? 'rgba(150, 98, 52, .13)' : 'rgba(255, 226, 184, .22)';
    pen.lineWidth = .5 + (i * 7 % 5) * .32;
    pen.beginPath();
    for (let x = 0; x <= 256; x += 8) pen.lineTo(x, y + Math.sin(x / 256 * Math.PI * 2 + i) * sway);
    pen.stroke();
  }
};
function top() {
  const map = picture(256, 128, grain);
  map.wrapS = map.wrapT = T.RepeatWrapping;
  map.repeat.set(1 / 430, 1 / 215);  // the extruded top is mapped in millimeters
  return group([20, FLOOR - 28, 60], 0, slab(1040, 840, 28, 34, 5, paint('#ffffff', { map, roughness: .62 })));
}

const week = pen => {
  block(pen, '#ffffff', 0, 0, 280, 176, 0);
  block(pen, '#1c2733', 14, 12, 60, 8, 4);
  for (let i = 0; i < 3; i++) block(pen, '#d8dfe5', 222 + i * 16, 12, 10, 8, 4);
  for (let i = 0; i < 5; i++) {
    block(pen, i === 0 ? '#e3effa' : '#f3f6f8', 14 + i * 51, 30, 47, 134, 5);
    block(pen, '#a5b4c1', 18 + i * 51, 35, 16, 4, 2);
    for (const [y, h, c] of [[[62, 20, '#ff783b'], [92, 14, '#5786d1'], [124, 26, '#48a086']], [[50, 26, '#48a086'], [96, 18, '#5786d1']], [[70, 34, '#5786d1']], [[50, 16, '#ff783b'], [104, 30, '#48a086']], [[60, 20, '#5786d1']]][i]) {
      block(pen, c, 18 + i * 51, y, 39, h, 4);
      block(pen, '#ffffffb0', 22 + i * 51, y + 5, 22, 3, 1.5);
    }
  }
};
const faces = pen => {
  block(pen, '#1c2733', 0, 0, 280, 176, 0);
  for (const [i, [back, shirt, hair, face, long]] of [['#8fb9e6', '#ff783b', '#3a2a22', '#e9b48c', 0], ['#f3cf9b', '#2b4566', '#8a4b2a', '#f3cdb0', 1], ['#a9d6bf', '#fbfbf8', '#1c1a1c', '#8d5a3b', 1], ['#e7b7c4', '#48a086', '#c9a26a', '#f0c7a4', 0]].entries()) {
    const x = 9 + i % 2 * 133, y = 8 + Math.floor(i / 2) * 74, m = x + 64.5;
    pen.save();
    pen.beginPath();
    pen.roundRect(x, y, 129, 70, 8);
    pen.clip();
    block(pen, back, x, y, 129, 70, 0);
    if (long) block(pen, hair, m - 21, y + 12, 42, 50, 18);
    block(pen, shirt, m - 31, y + 53, 62, 40, 20);
    block(pen, face, m - 6, y + 44, 12, 14, 5);
    block(pen, face, m - 15, y + 17, 30, 34, 15);
    pen.fillStyle = hair;
    pen.beginPath();
    pen.ellipse(m, y + 20, 18, 11, 0, Math.PI, 0);
    pen.fill();
    for (const side of [-6, 6]) block(pen, '#1c2733', m + side - 1.5, y + 32, 3, 4, 1.5);
    pen.strokeStyle = '#1c2733';
    pen.lineWidth = 1.6;
    pen.lineCap = 'round';
    pen.beginPath();
    pen.arc(m, y + 39, 5, .3, Math.PI - .3);
    pen.stroke();
    pen.restore();
  }
  for (const [x, c] of [[119, '#4a5b69'], [134, '#4a5b69'], [149, '#e5484d']]) block(pen, c, x, 160, 12, 12, 6);
};
const keyboard = pen => {
  block(pen, '#aeb7c0', 0, 0, 268, 104, 0);
  for (let row = 0; row < 5; row++) for (let x = 0, i = 0; x < 13.9; i++) {
    const wide = row === 4 ? [1, 1, 1, 1.25, 5, 1.25, 1, 1, 1.5][i] || 1 : row === 1 && !i ? 1.5 : row === 2 && !i ? 1.75 : row === 3 && !i ? 2.25 : 1;
    const size = Math.min(wide, 14 - x);
    if (size > .3) block(pen, '#27323d', 3.5 + x * 18.7, 3 + row * 19.8, size * 18.7 - 2.4, 17.4, 2.6);
    x += wide;
  }
};
function laptop(at, turn) {
  const lid = new T.Group(), maps = { week: picture(280, 176, week), faces: picture(280, 176, faces) };
  const glass = new T.MeshBasicMaterial({ map: maps.week, color: '#e9e9e9' });
  const view = mesh(new T.PlaneGeometry(280, 176), glass, [0, -.45, 103], [90, 0, 0]);
  view.castShadow = view.receiveShadow = false;
  // Lies closed on the base with the screen down. The hinge is at the back.
  const shell = slab(300, 206, 6, 13, 2, paint('#c3ccd4', { metalness: .25, roughness: .42 }), [0, .2, 103]);
  const rim = slab(293, 198, .8, 9, .2, 'ink', [0, -.35, 103]);
  const mark = lathe([[0, 0], [7, 0], [7, .5], [0, .5]], paint('#9aa7b3'), [0, 6.1, 103]);
  lid.add(shell, rim, view, mark);
  lid.position.set(0, 12.4, -100);
  const body = paint('#c9d1d9', { metalness: .25, roughness: .42 });
  const all = group(at, turn, slab(300, 212, 11.4, 13, 2.4, body), flat(268, 104, picture(268, 104, keyboard), [0, 11.6, -42]),
    slab(108, 62, .7, 5, .25, paint('#bcc5ce', { metalness: .2, roughness: .4 }), [0, 11.1, 58]), mesh(new T.CylinderGeometry(4, 4, 250, 20), 'ink', [0, 9.6, -102], [0, 0, 90]), lid);
  return { all, open(k) { lid.rotation.x = -degToRad(108) * k; }, show(name) { glass.map = maps[name]; } };
}

function mug(at, turn) {
  const glaze = paint(colors.orange, { roughness: .38 });
  const cup = lathe([[0, 0], [28, 0], [31, .8], [34, 3], [36.6, 7], [38.4, 12.5], [39.5, 20], [40, 30], [40, 84], [39.4, 88], [37.6, 89.4], [35.8, 88], [35.2, 84], [35, 12], [30, 7], [0, 6]], glaze);
  const handle = cord([[37, 72, 0], [52, 74, 0], [64, 64, 0], [66, 46, 0], [58, 29, 0], [38, 21, 0]], 5.6, glaze);
  handle.scale.z = 1.25;
  const drink = lathe([[35.1, .8], [33.6, 0], [0, 0]], paint(colors.coffee, { roughness: .6 }), [0, 77, 0]);
  const smoke = new T.MeshBasicMaterial({ color: '#a9c0d6', transparent: true, opacity: .75 });
  const steam = [-9, 9].map((x, i) => {
    const line = cord([[0, 0, 0], [7, 14, 0], [-6, 30, 0], [6, 46, 0], [0, 60, 0]], 1.9, smoke, 8);
    line.position.set(x, 96 + i * 9, 0);
    line.castShadow = line.receiveShadow = false;
    return line;
  });
  return { all: group(at, turn, cup, handle, drink, ...steam), steam, smoke };
}

// One leaf: pointed, folded along the middle and bending over its length.
function leaf(long, wide, bend, material) {
  const across = 6, along = 14, spots = [], faces3 = [];
  for (let j = 0; j <= along; j++) for (let i = 0; i <= across; i++) {
    const v = j / along, u = i / across * 2 - 1, half = wide * Math.sin(Math.PI * Math.min(1, v * .93 + .05)) ** .8 * (1 - v ** 6), a = bend * v;
    const lift = Math.abs(u) * half * .32;
    spots.push(u * half, long * (bend ? Math.sin(a) / bend : v) + lift * Math.sin(a) * .5, long * (bend ? (1 - Math.cos(a)) / bend : 0) - lift);
  }
  for (let j = 0; j < along; j++) for (let i = 0; i < across; i++) {
    const a = j * (across + 1) + i, b = a + across + 1;
    faces3.push(a, a + 1, b, b, a + 1, b + 1);
  }
  const form = new T.BufferGeometry();
  form.setAttribute('position', new T.BufferAttribute(new Float32Array(spots), 3));
  form.setIndex(faces3);
  form.computeVertexNormals();
  return mesh(form, material);
}
function plant(at) {
  const pot = lathe([[0, 0], [36, 0], [38, 2], [47, 70], [51, 72], [53, 76], [53, 88], [51, 91], [47, 91], [45, 88], [44, 78], [0, 78]], paint(colors.cream, { roughness: .55 }));
  const greens = [paint('#4c9a74', { side: T.DoubleSide, roughness: .5 }), paint('#3a8262', { side: T.DoubleSide, roughness: .5 }), paint('#69b088', { side: T.DoubleSide, roughness: .5 })];
  const leaves = [];
  for (let i = 0; i < 17; i++) {
    const ring = i < 5 ? 0 : i < 11 ? 1 : 2, stem = new T.Group();
    stem.add(leaf([128, 122, 104][ring] + i * 11 % 17, [15, 17, 18][ring], [.35, .8, 1.25][ring], greens[(i * 2 + ring) % 3]));
    stem.position.set(0, 80, 0);
    stem.rotation.set(degToRad([6, 20, 40][ring] + i * 5 % 9), degToRad(i * 137.5), 0, 'YXZ');
    leaves.push(stem);
  }
  return group(at, 0, lathe([[0, 0], [54, 0], [60, 5], [58, 7], [52, 4], [0, 4]], paint(colors.cream, { roughness: .55 }), [0, 0, 0]), pot, lathe([[44.4, 0], [26, 3], [0, 5]], 'soil', [0, 79, 0]), ...leaves);
}

function notebook(at, turn) {
  const cover = paint('#35557c', { roughness: .85 });
  const pencil = new T.Group(), long = 124;
  pencil.add(tube(3.7, 3.7, long, 'yellow', [0, 0, 0], 6), tube(3.7, 1.1, 13, 'wood', [0, long, 0], 6), tube(1.1, .15, 4, 'ink', [0, long + 13, 0], 12),
    tube(3.9, 3.9, 11, paint('#b9c2ca', { metalness: .6, roughness: .35 }), [0, -10, 0], 24), tube(3.5, 3.6, 9, 'pink', [0, -18, 0], 24));
  pencil.children[0].material = paint(colors.yellow, { flatShading: true, roughness: .5 });
  pencil.position.set(-26, 19.2, 66);
  pencil.rotation.set(degToRad(-90), 0, degToRad(-27));
  return group(at, turn, slab(120, 168, 2.2, 7, .7, cover), slab(115, 162, 11, 5, .4, 'paper', [1, 2, 0]), slab(120, 168, 2.2, 7, .7, cover, [0, 12.8, 0]),
    slab(5, 168.8, 15.6, 1.4, .5, 'orange', [44, -.2, 0]), cord([[-20, 13, 82], [-19, 12, 90], [-17, 3, 97], [-14, .8, 108]], 1.3, skin('orange'), 6), pencil);
}

function lamp(at, turn) {
  const coat = paint('#f4ead6', { roughness: .45 }), joint = paint('#c79a45', { metalness: .6, roughness: .35 });
  const inside = paint('#fff1cf', { emissive: '#ffb45a', emissiveIntensity: 0, side: T.DoubleSide });
  const bulb = new T.MeshBasicMaterial({ color: '#fff3d6' });
  const hood = group([-104, 288, 0], 0, lathe([[13, 34], [17, 33], [21, 24], [48, -18], [50, -19]], paint('#f4ead6', { roughness: .45, side: T.DoubleSide })), lathe([[12, 32], [19.6, 23.4], [47, -18]], inside),
    lathe([[13, 34], [9, 39], [0, 40]], joint), mesh(new T.SphereGeometry(13, 28, 20), bulb, [0, -2, 0]));
  hood.rotation.z = degToRad(-24);
  const light = new T.SpotLight('#ffdcae', 0, 900, degToRad(46), .8, 1.1);
  light.castShadow = true;
  light.shadow.mapSize.set(1024, 1024);
  light.shadow.radius = 4;
  light.shadow.normalBias = 1;
  light.shadow.camera.near = 20;
  light.position.set(-104, 286, 0);
  light.target.position.set(-300, 0, 54);
  const stick = (a, b, r) => mesh(new T.TubeGeometry(new T.LineCurve3(new T.Vector3(...a), new T.Vector3(...b)), 1, r, 20), coat);
  const all = group(at, turn, slab(104, 104, 13, 51.9, 4, coat), tube(6, 6, 14, joint, [0, 12, 0]), stick([0, 24, 0], [58, 178, 0], 4.2), stick([58, 178, 0], [-92, 306, 0], 4.2),
    ...[[0, 25, 0], [58, 178, 0], [-94, 307, 0]].map(p => mesh(new T.CylinderGeometry(8.5, 8.5, 15, 28), joint, p, [90, 0, 0])), hood, light, light.target);
  return { all, glow(k) { light.intensity = 2500 * k; light.shadow.autoUpdate = k > 0; inside.emissiveIntensity = .75 * k; bulb.color.setScalar(.62 + .38 * k); } };
}

function headphones(at, turn) {
  const dark = paint('#2a3642', { roughness: .5 }), pad = paint('#3f4d5a', { roughness: .95 });
  const cup = side => {
    const one = group([side * 74, 20, 0], 0, mesh(new T.CylinderGeometry(33, 36, 20, 44), dark, [0, 0, 0], [0, 0, 90]), mesh(new T.TorusGeometry(25, 9.5, 18, 44), pad, [side * -14, 0, 0], [0, 90, 0]),
      mesh(new T.CylinderGeometry(20, 20, 2, 40), 'orange', [side * 10.6, 0, 0], [0, 0, 90]));
    return one;
  };
  const both = group([0, 16, 0], 0, cup(-1), cup(1), cord([[-78, 26, 0], [-82, 70, 0], [-58, 118, 0], [0, 138, 0], [58, 118, 0], [82, 70, 0], [78, 26, 0]], 5.4, dark));
  both.rotation.x = degToRad(-104);
  both.position.y = 34;
  return group(at, turn, both);
}

/* Rabisco: a scribble that left the paper, so he keeps his ink outline. */
function rabisco() {
  const line = new T.MeshBasicMaterial({ color: '#15191d', side: T.BackSide }), ink = new T.MeshBasicMaterial({ color: '#15191d' });
  const skinOf = color => paint(color, { roughness: .95, emissive: color, emissiveIntensity: .16 });
  const chalk = skinOf('#ffffff'), beakSkin = skinOf('#ff8a4a');
  // The same shape a little larger, seen from the inside, draws the line around it.
  const drawn = (form, material, thick = 1.15) => {
    const outer = form.clone(), place = outer.attributes.position, normal = outer.attributes.normal;
    for (let i = 0; i < place.count; i++) place.setXYZ(i, place.getX(i) + normal.getX(i) * thick, place.getY(i) + normal.getY(i) * thick, place.getZ(i) + normal.getZ(i) * thick);
    const pair = new T.Group(), inner = mesh(form, material), edge = mesh(outer, line);
    edge.castShadow = false;
    edge.receiveShadow = inner.receiveShadow = false;
    pair.add(inner, edge);
    return pair;
  };
  const bytes = text => Uint8Array.from(atob(text), c => c.charCodeAt(0)).buffer;
  const form = new T.BufferGeometry();
  form.setAttribute('position', new T.BufferAttribute(Float32Array.from(new Int16Array(bytes(points)), v => v * scale), 3));
  form.setIndex([...new Uint16Array(bytes(corners))]);
  form.computeVertexNormals();
  const whole = new T.Group(), small = new T.Group(), body = new T.Group();
  small.scale.setScalar(SIZE);
  body.add(drawn(form, chalk));

  // Two halves of a pointed drop. The ink between them is the line of his mouth.
  const half = up => {
    const beak = new T.SphereGeometry(1, 32, 24).rotateX(Math.PI / 2), place = beak.attributes.position;
    for (let i = 0; i < place.count; i++) {
      const z = place.getZ(i), slim = z > 0 ? (1 - z) ** .8 / Math.max(.04, Math.sqrt(1 - z * z)) : 1;
      place.setXYZ(i, place.getX(i) * slim * 4.9, up * Math.max(0, up * place.getY(i) * slim) * 4 - .5 * z * (z > 0), z * 10.5);
    }
    beak.computeVertexNormals();
    const jaw = drawn(beak, beakSkin, .8), edge = jaw.children[1].geometry, tip = edge.attributes.position;
    // Inside his head there is nothing to outline.
    edge.setIndex([...edge.index.array].filter((_, i, all) => all.slice(i - i % 3, i - i % 3 + 3).every(corner => tip.getZ(corner) > 1.5)));
    jaw.position.set(0, 33.2 + up * .55, 23.6);
    return jaw;
  };
  const upper = half(1), lower = half(-1);
  const root = mesh(new T.TorusGeometry(5.1, .5, 10, 48).scale(1, .84, 1), ink, [0, 33.2, 24.1]);
  const throat = mesh(new T.SphereGeometry(1, 24, 16).scale(3.9, 3.1, 6), paint('#7c2a22'), [0, 33.2, 24.2]);
  const wings = [-1, 1].map(side => {
    const wing = new T.SphereGeometry(1, 24, 16);
    wing.scale(2.3, 7.4, 12.5);
    // Slimmer toward the back, like a feather.
    const place = wing.attributes.position;
    for (let i = 0; i < place.count; i++) place.setY(i, place.getY(i) * (1 - .55 * clamp((4 - place.getZ(i)) / 16.5, 0, 1)));
    wing.translate(0, -4, -7);
    wing.computeVertexNormals();
    const joint = drawn(wing, chalk, .95);
    joint.position.set(side * 16, 25, 1);
    joint.rotation.set(degToRad(24), side * degToRad(-9), 0);
    return joint;
  });
  const awake = [], asleep = [];
  for (const side of [-1, 1]) {
    const dot = mesh(new T.SphereGeometry(2.3, 20, 16).scale(1, 1.08, .4), ink, [side * 7.9, 38.3, 21.9], [-8, side * 29, 0]);
    const arc = mesh(new T.TorusGeometry(2.9, .8, 8, 18, Math.PI), ink, [side * 7.9, 38.6, 22], [0, side * 29, 180]);
    awake.push(dot);
    asleep.push(arc);
    body.add(dot, arc);
  }
  body.add(upper, lower, root, throat, ...wings);
  const legs = [-1, 1].map(side => mesh(new T.CapsuleGeometry(1.25, 6, 6, 10), ink, [side * 6.5, 2.6, 0]));
  const toes = [-1, 1].flatMap(side => [-26, 0, 26].map(turn => {
    const toe = mesh(new T.CapsuleGeometry(1.05, 5, 6, 10), ink, [side * 6.5 + Math.sin(degToRad(turn)) * 3.4, .9, 1 + Math.cos(degToRad(turn)) * 3.4], [90, 0, -turn]);
    return toe;
  }));
  const song = [-42, 0, 42].map(turn => {
    const dash = mesh(new T.CapsuleGeometry(.95, 5.5, 6, 10), ink, [Math.sin(degToRad(turn)) * 15, Math.cos(degToRad(turn)) * 15, 0], [0, 0, -turn]);
    dash.castShadow = false;
    return dash;
  });
  // Short strokes around his head. They always face the visitor, never her display.
  const rays = group([0, 45, 0], 0, ...song);
  small.add(body, ...legs, ...toes, rays);
  whole.add(small);
  return {
    whole,
    // sing 0..1 opens his beak, hop 0..1 is his height, breath swells him a little.
    pose({ sing, hop, sleep, breath, flap }) {
      rays.rotation.y = -whole.rotation.y;
      throat.visible = sing > .05;
      const squash = 1 - .07 * Math.sin(Math.PI * Math.min(1, hop * 1.4)) * (hop < .2 ? 1 : 0) + .012 * Math.sin(breath);
      body.scale.set(2 - squash - .012 * Math.sin(breath), squash, 1);
      body.rotation.x = -.16 * sing + (sleep ? .2 : 0);
      body.position.y = sleep ? -3.3 : 0;
      upper.rotation.x = -.42 * sing;
      lower.rotation.x = .5 * sing;
      wings.forEach((wing, i) => { wing.rotation.z = (i ? 1 : -1) * (.1 + .95 * flap); });
      awake.forEach(eye => { eye.visible = !sleep; });
      asleep.forEach(eye => { eye.visible = sleep; });
      song.forEach((dash, i) => { dash.visible = sing > .12; dash.scale.setScalar(.55 + .5 * sing * (i === 1 ? 1.15 : 1)); });
      for (const part of [...legs, ...toes]) part.visible = !sleep;
    },
  };
}

// What each part of the day looks like. bird: x, z and the angle he looks at. He stays
// close on her left, so that both fit a phone and the balloon has the right side.
const looks = {
  morning: { screen: 'week', lid: 1, lamp: 0, steam: 1, phones: 0, bird: [-41, 8, 56] },
  reminder: { screen: 'week', lid: 1, lamp: 0, steam: 1, phones: 0, bird: [-41, 8, 42] },
  call: { screen: 'faces', lid: 1, lamp: 0, steam: .5, phones: 0, bird: [-41, 8, 44] },
  done: { screen: 'faces', lid: 1, lamp: 0, steam: .3, phones: 0, bird: [-46, 2, 68] },
  free: { screen: 'week', lid: 0, lamp: 0, steam: 0, phones: 1, bird: [-41, 8, 52] },
  night: { screen: 'week', lid: 0, lamp: 1, steam: 0, phones: 1, bird: [-41, 8, 48], sleep: true },
};
const spring = k => 1 + 2.4 * (k - 1) ** 3 + 1.4 * (k - 1) ** 2;  // a little past its size, then back

// Puts the desk into `scene`. go() shows it at a time of day, sing() lets Rabisco
// perform, step() moves everything along and says whether to draw again.
export function furnish(scene, at) {
  const root = new T.Group();
  let things, parts, look, grown = 0, wanted = false, time = 0, notes = [], from, jump = 1;
  const now = { lid: 1, lamp: 0, steam: 1, phones: 0, sing: 0 }, spot = { x: 0, z: 0, turn: 0 };
  root.position.copy(at).negate();
  root.visible = false;
  scene.add(root);
  function build() {
    parts = { laptop: laptop([-214, FLOOR, -168], 30), mug: mug([160, FLOOR, -112], -32), lamp: lamp([262, FLOOR, -176], 24), bird: rabisco(), phones: headphones([-214, FLOOR + 19, -166], 48) };
    things = [top(), parts.laptop.all, parts.mug.all, parts.lamp.all, plant([-20, FLOOR, -262]), notebook([-150, FLOOR, 74], 14), parts.bird.whole];
    root.add(...things, parts.phones);
  }
  function apply() {
    things.forEach((thing, i) => { thing.scale.setScalar(Math.max(.001, spring(clamp(grown * (1 + .09 * things.length) - .09 * i, 0, 1)))); });
    parts.laptop.open(now.lid);
    parts.lamp.glow(now.lamp * grown);
    parts.mug.smoke.opacity = .7 * now.steam * grown;
    parts.mug.steam.forEach((line, i) => { line.visible = now.steam > .02; line.rotation.y = time * .7 + i * 2; line.scale.y = 1 + .07 * Math.sin(time * 1.6 + i); });
    parts.phones.visible = now.phones > .02;
    parts.phones.scale.setScalar(Math.max(.001, spring(clamp(now.phones * grown, 0, 1))));
    const hop = Math.sin(Math.PI * clamp(jump, 0, 1)), dance = now.sing * Math.abs(Math.sin(time * 9));
    const { whole } = parts.bird, k = clamp(jump, 0, 1);
    whole.position.set(from ? lerp(from.x, spot.x, k) : spot.x, FLOOR + hop * 26 + dance * 4, from ? lerp(from.z, spot.z, k) : spot.z);
    whole.rotation.y = degToRad(from ? lerp(from.turn, spot.turn, k) : spot.turn);
    parts.bird.pose({ sing: now.sing, hop: k < 1 ? k : 0, sleep: !!look.sleep && jump >= 1, breath: time * (look.sleep ? 1.6 : 2.6), flap: Math.max(hop, now.sing * .35 * Math.abs(Math.sin(time * 14))) });
  }
  return {
    go(name) {
      wanted = !!name;
      notes = [];
      if (!name) return;
      if (!things) build();
      const before = look && root.visible ? { ...spot } : undefined;
      look = looks[name];
      parts.laptop.show(look.lid ? look.screen : 'week');
      [spot.x, spot.z, spot.turn] = look.bird;
      from = before;
      jump = before && (before.x !== spot.x || before.z !== spot.z) ? 0 : 1;
      if (!root.visible) Object.assign(now, { lid: look.lid, lamp: look.lamp, steam: look.steam, phones: look.phones });
      root.visible = true;
    },
    // Rabisco hops where he stands.
    greet() {
      from = { ...spot };
      jump = 0;
    },
    // The top of his head, where his song shows up in writing.
    beak: () => [spot.x, 53, spot.z],
    // Pairs of start and end, in seconds from now.
    sing(list) { notes = list.map(([a, b]) => [time + a, time + b]); },
    step(dt, still) {
      if (!root.visible) return false;
      time += dt;
      const slide = (name, goal, rate) => { now[name] = still ? goal : now[name] + clamp(goal - now[name], -dt * rate, dt * rate); };
      grown = clamp(grown + (wanted ? dt / 1.1 : -dt / .3), still && wanted ? 1 : 0, 1);
      if (!wanted && grown <= 0) { root.visible = false; return true; }
      slide('lid', look.lid, 1.2);
      slide('lamp', look.lamp, 1.4);
      slide('steam', look.steam, 1);
      slide('phones', now.lid < .03 ? look.phones : 0, 2.2);
      now.sing = still ? 0 : lerp(now.sing, Number(notes.some(([a, b]) => time > a && time < b)), Math.min(1, dt * 24));
      jump = still ? 1 : Math.min(1, jump + dt * 2.2);
      apply();
      return !still;
    },
  };
}
