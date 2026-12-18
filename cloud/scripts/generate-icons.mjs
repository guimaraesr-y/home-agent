// Gera icon-192.png e icon-512.png a partir da mesma geometria de
// public/icon.svg, sem dependências: rasterização por distância a
// segmentos com supersampling e codificação PNG via zlib do Node.
// Os PNGs são artefatos de build (ignorados pelo Git); a fonte da
// verdade visual é o SVG. Executado por prebuild/predev/predeploy.
import { deflateSync } from "node:zlib";
import { writeFileSync } from "node:fs";

const BG = [0x0c, 0x10, 0x0e];
const BRASS = [0xd3, 0xaf, 0x6e];
const SAGE = [0x93, 0xc9, 0xa6];
const HOUSE = [
  [42, 88],
  [96, 40],
  [150, 88],
  [150, 149],
  [42, 149],
  [42, 88],
];
const PULSE = [
  [65, 109],
  [82, 109],
  [91, 90],
  [105, 127],
  [113, 109],
  [128, 109],
];

function distToSegment(px, py, [ax, ay], [bx, by]) {
  const dx = bx - ax;
  const dy = by - ay;
  const t = Math.max(
    0,
    Math.min(1, ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy)),
  );
  return Math.hypot(px - (ax + t * dx), py - (ay + t * dy));
}

function distToPolyline(px, py, points) {
  let best = Infinity;
  for (let i = 0; i < points.length - 1; i++)
    best = Math.min(best, distToSegment(px, py, points[i], points[i + 1]));
  return best;
}

// Coordenadas no espaço 192x192 do SVG; retorna [r,g,b,a].
function sample(x, y) {
  // Retângulo arredondado rx=40 cobrindo todo o canvas.
  const cx = Math.max(40, Math.min(152, x));
  const cy = Math.max(40, Math.min(152, y));
  if (Math.hypot(x - cx, y - cy) > 40) return [0, 0, 0, 0];
  if (distToPolyline(x, y, PULSE) <= 3.5) return [...SAGE, 255];
  if (distToPolyline(x, y, HOUSE) <= 6) return [...BRASS, 255];
  return [...BG, 255];
}

function render(size) {
  const SS = 4;
  const raw = Buffer.alloc(size * (size * 4 + 1));
  for (let row = 0; row < size; row++) {
    raw[row * (size * 4 + 1)] = 0; // filtro None
    for (let col = 0; col < size; col++) {
      let r = 0,
        g = 0,
        b = 0,
        a = 0;
      for (let sy = 0; sy < SS; sy++)
        for (let sx = 0; sx < SS; sx++) {
          const [pr, pg, pb, pa] = sample(
            ((col + (sx + 0.5) / SS) / size) * 192,
            ((row + (sy + 0.5) / SS) / size) * 192,
          );
          r += pr * pa;
          g += pg * pa;
          b += pb * pa;
          a += pa;
        }
      const n = SS * SS;
      const off = row * (size * 4 + 1) + 1 + col * 4;
      raw[off] = a ? Math.round(r / a) : 0;
      raw[off + 1] = a ? Math.round(g / a) : 0;
      raw[off + 2] = a ? Math.round(b / a) : 0;
      raw[off + 3] = Math.round(a / n);
    }
  }
  return raw;
}

const CRC_TABLE = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});

function crc32(buf) {
  let c = 0xffffffff;
  for (const byte of buf) c = CRC_TABLE[(c ^ byte) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
}

function chunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  const body = Buffer.concat([Buffer.from(type, "ascii"), data]);
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(body));
  return Buffer.concat([len, body, crc]);
}

function png(size) {
  const ihdr = Buffer.alloc(13);
  ihdr.writeUInt32BE(size, 0);
  ihdr.writeUInt32BE(size, 4);
  ihdr[8] = 8; // bit depth
  ihdr[9] = 6; // RGBA
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", ihdr),
    chunk("IDAT", deflateSync(render(size), { level: 9 })),
    chunk("IEND", Buffer.alloc(0)),
  ]);
}

for (const size of [192, 512]) {
  const path = new URL(`../public/icon-${size}.png`, import.meta.url);
  writeFileSync(path, png(size));
  console.log(`icon-${size}.png gerado`);
}
