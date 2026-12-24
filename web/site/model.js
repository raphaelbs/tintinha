// The badge and its case, shared by the start page and the simulator.
import * as T from './three.js';

// Millimeters, in the axes of the case CAD: X right, Y toward the tip of the
// drop, Z toward the viewer. The back of the circuit board is the origin.
export const middle = new T.Vector3(.4, 30, -1.4);
// Where each part goes when the case comes apart.
export const apart = {
  scarf: [0, 0, 64], front: [0, 0, 47], boot: [13, 0, 47], power: [13, 0, 47],
  'usb-plug': [0, -17, 47], 'sd-plug': [22, 0, 47], board: [0, 0, 19], screen: [0, 0, 19],
  'standoff-left': [0, 0, 1], 'standoff-right': [0, 0, 1], speaker: [0, 0, 1],
  'pointed-left': [0, 0, 1], 'pointed-right': [0, 0, 1],
  insulator: [0, 0, -13], battery: [0, 0, -19], cover: [0, 0, -31], clip: [0, 0, -44],
  'machine-left': [0, 0, -57], 'machine-right': [0, 0, -57], wires: [0, 0, 0],
  'white-front': [0, 0, 47], 'white-back': [0, 0, -34],
};
export const printed = ['front', 'scarf', 'boot', 'power', 'cover', 'clip', 'usb-plug', 'sd-plug'];

export function studio(renderer, scene) {
  scene.environment = new T.PMREMGenerator(renderer).fromScene(new T.RoomEnvironment(), .04).texture;
}

// One group per part. The canvas becomes the display of the badge.
export async function assemble(root, paper) {
  const picture = new T.CanvasTexture(paper);
  picture.colorSpace = T.SRGBColorSpace;
  picture.magFilter = T.NearestFilter;
  picture.anisotropy = 8;
  const { scene } = await new T.GLTFLoader().loadAsync(new URL('case.glb', import.meta.url).href);
  const groups = {};
  for (const node of [...scene.children]) {
    const group = new T.Group();
    const materials = [];
    node.traverse(mesh => {
      if (!mesh.isMesh) return;
      mesh.material = mesh.material.clone();
      mesh.userData.part = node.name;
      materials.push(mesh.material);
    });
    group.add(node);
    root.add(group);
    groups[node.name] = { group, node, materials };
  }
  const display = new T.Mesh(new T.PlaneGeometry(27, 27), new T.MeshBasicMaterial({ map: picture, toneMapped: false }));
  display.position.set(0, 26.2, 4.5);
  display.userData.part = 'screen';
  groups.screen.group.add(display);
  groups.screen.materials.push(display.material);
  return { groups, picture, display };
}
