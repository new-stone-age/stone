// Film adapter for the three zero-import Stone modules. It runs the same
// pixel kernels as the web demos and plots Solstice's live terrain in relief.
// Usage: node wasm.cjs <temporary output directory> <first frame> <last frame>
"use strict";

const fs = require("node:fs");
const path = require("node:path");
const [output, first, last] = process.argv.slice(2);
const root = path.resolve(__dirname, "../../../opus");
const width = 552, height = 226;
const area = width * height;
const frame = Buffer.alloc(3 * area);

function load(name, size) {
  const bytes = fs.readFileSync(path.join(root, name));
  const module = new WebAssembly.Module(bytes);
  if (WebAssembly.Module.imports(module).length || bytes.length !== size) {
    throw Error(name + " changed. Check the film's size and import labels.");
  }
  return new WebAssembly.Instance(module, {}).exports;
}

const landscape = load("astra-opus/web/first_light.wasm", 28711);
const sculpture = load("lithophone/web/lithophone_kernel.wasm", 26008);
const valley = load("stone-age-3d/web/solstice_sim.wasm", 16726);

function luma(word) {
  const rgb = Number(word);
  return (54 * (rgb >> 16) + 183 * ((rgb >> 8) & 255) + 19 * (rgb & 255)) >> 8;
}

function expose(t) {
  const preset = Array.from({ length: 7 }, (_, i) => landscape.view_setting(2n, BigInt(i)));
  const [, wind, clouds, snow, scale, cx, cy] = preset;
  const dx = scale * 2 / height;
  const sun = .39 + t * .049;
  let at = 0;
  for (let y = 0; y < height; ++y) {
    const v = (height / 2 - y - .5) * dx + cy;
    for (let x = 0; x < width; ++x) {
      const u = (x + .5 - width / 2) * dx + cx;
      frame[at++] = luma(landscape.radiance(u, v, dx, sun, wind, clouds, snow));
    }
  }
}

function orbit(t) {
  let at = area;
  for (let y = 0; y < height; ++y) {
    const v = 1 - 2 * (y + .5) / height;
    for (let x = 0; x < width; ++x) {
      const u = (2 * (x + .5) - width) / height;
      frame[at++] = luma(sculpture.raymarch_pixel(
        u, v, .4 + .36 * t, .32, 3.34, 2.0, .09, t, 1n, t + .04, .1, 1n
      ));
    }
  }
}

// Draw depth slices far to near. The height, river channel, ridges and
// moving sun all come from the module, including on the shadowed side.
function contour(t) {
  const angle = Math.PI * .25 + .038 * (t - 4);
  const a = Math.cos(angle), b = Math.sin(angle);
  const day = valley.sun_y(.32 + t * .03);
  frame.fill(10, area * 2);
  for (let depth = 105; depth >= -35; depth -= 1) {
    const scale = 4.5 / (1 + depth * .0042);
    const j = 208 - depth * 1.11;
    let previous = 0;
    for (let x = 0; x < width; ++x) {
      const u = (x - width / 2) / scale;
      const h = valley.terrain_height(a * u - b * depth, -a * depth - b * u);
      const py = j - h * scale * .63;
      const y = Math.floor(py);
      const light = Math.min(255, Math.max(38, 92 + day * 26 + 2 * h + (h - previous) * 106));
      previous = h;
      const p = area * 2 + y * width + x;
      const bottom = Math.min(height - y, 20);
      for (let n = Math.max(0, -y); n < bottom; ++n) {
        const edge = Math.max(0, 1 - Math.abs(n - py + y));
        frame[p + n * width] = Math.round(light * (.21 + .78 * edge));
      }
    }
  }
}

for (let i = Number(first); i <= Number(last); ++i) {
  expose(i / 30);
  orbit(i / 30);
  contour(i / 30);
  fs.writeFileSync(path.join(output, "wasm-" + i + ".raw"), frame);
}
