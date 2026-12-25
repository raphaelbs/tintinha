// Shades of ink for the simulated panel in a browser. How the ink answers was
// measured on a video of one real panel, with InkTest from src/inktest.h.
//
// A frame is what sim::web::frame reports: `kind` (0 full refresh, 1 partial refresh,
// 2 short pulse, 3 hold), `bits` (5000 bytes, set = white, left pixel first),
// `pulses` during short pulses (40000 levels from 0 to 8, or nothing) and `faded`.

// What a pulse leaves of the way to black or to white, for a short one and for a
// partial refresh, and the brightness of each amount of white ink on a screen.
const REST = { black: [.2, .01], white: [.28, .02] };
const shade = Float32Array.from({ length: 256 }, (_, i) => (i / 255) ** (1 / 2.2));

const white = (frame, i) => !!(frame.bits[i >> 3] & (128 >> (i & 7)));

// Sets `frame.ink`, the white ink of every pixel from 0 to 65535, from the frame before
// it. Each frame keeps its own, so a viewer can go back to any of them.
export function settle(frame, prev) {
  frame.ink = new Uint16Array(40000);
  for (let i = 0; i < 40000; i++) {
    const target = white(frame, i);
    let ink = prev ? prev.ink[i] / 65535 : Number(target);
    if (!prev || !frame.kind) ink = Number(target);  // a full refresh forgets everything
    else {
      // The driver counts the low bit first, the drawing the high bit.
      const was = prev.pulses ? prev.pulses[i ^ 7] : white(prev, i) ? 8 : 0;
      const now = frame.pulses ? frame.pulses[i ^ 7] : target ? 8 : 0;
      const partial = Number(frame.kind === 1);
      if (now < was) ink *= REST.black[partial];
      else if (now > was) ink = 1 - (1 - ink) * REST.white[partial];
      // More ink is lost toward the right edge.
      else if (frame.faded && !target) ink = Math.max(ink, .13 + .0016 * (i % 200));
    }
    frame.ink[i] = 65535 * ink;
  }
}

// Brightness of a pixel from 0 to 1. `ghost` exaggerates the traces: 1 is what the
// video shows, 0 a panel without any.
export function brightness(frame, i, ghost = 1) {
  const ink = frame.ink[i] / 65535, end = Number(white(frame, i));
  const settled = !frame.faded && (!frame.pulses || frame.pulses[i ^ 7] === 8 * end);
  // Exaggerate only what is left once a pixel should have arrived.
  const v = settled ? end + ghost * (ink - end) : ink;
  return shade[Math.max(0, Math.min(255, Math.round(255 * v)))];
}
