# SOLSTICE · The New Stone Age

Build a riverside camp, follow the mammoth herd and watch the winter sun pass through the stone gate. Eight villagers start beside two hearths. Add a fourth lodge to reach the Sacred Hearth era, then reach three hearths, five lodges and six monuments to raise a Megalithic Henge. Standing stones and gates both count as monuments.

[Play the offline browser edition](web/index.html) · [Native entry point](src/main.stone) · [Blender authoring script](assets_src/build_blender_assets.py)

| Ember dusk | Solstice day | Aurora night |
| --- | --- | --- |
| [![Ember dusk](out/solstice3d_dusk.png)](out/solstice3d_dusk.png) | [![Solstice day](out/solstice3d_day.png)](out/solstice3d_day.png) | [![Aurora night](out/solstice3d_night.png)](out/solstice3d_night.png) |
| [![Woolly mammoth](out/solstice3d_mammoth.png)](out/solstice3d_mammoth.png) | [![Solar gate](out/solstice3d_sanctuary.png)](out/solstice3d_sanctuary.png) | [![Firelit camp](out/solstice3d_camp.png)](out/solstice3d_camp.png) |

These are live 1600×900 frames captured by the native executable with the HUD hidden. The game draws the sky, landscape, animals, structures and effects in 3D. No screenshot is used as a game background.

## Native Linux build

Run commands in this guide from the repository root. The Stone compiler must be bootstrapped. The example library paths are for a Linux system with GLFW 3, OpenGL 3.3 Core and a working desktop display. Adjust the two library paths for your distribution.

```sh
./bootstrap/bin/stone build --release \
  --link /usr/lib64/libglfw.so.3 --link /usr/lib64/libGL.so.1 \
  opus/stone-age-3d/src/main.stone -o opus/stone-age-3d/out/solstice3d
./opus/stone-age-3d/out/solstice3d
```

The executable is ignored by Git. Keep `out/` next to `assets/`, or pass `--assets DIR`. Missing or rejected models use individual procedural replacements. Use `--procedural` to try the entire fallback scene.

On a machine without a working discrete GPU, use an X11 or Xwayland display and Mesa software GL. A hidden screenshot window still needs a display. The example below limits the internal resolution, terrain density, shadow cost and repeated mesh detail. Software rendering is slow, especially at full quality.

```sh
unset WAYLAND_DISPLAY
__GLX_VENDOR_LIBRARY_NAME=mesa LIBGL_ALWAYS_SOFTWARE=1 \
  ./opus/stone-age-3d/out/solstice3d --fast
```

## Controls

| Input | Action |
| --- | --- |
| Left drag / right drag | Orbit or look around / pan the orbit target |
| WASD or arrows | Move across the valley |
| Q / E or − / = | Zoom out / in. The browser also supports wheel and pinch |
| Comma / period | Lower / raise the native orbit target |
| F / C / R | Walk at eye level / cycle viewpoints / reset camera |
| T / Space | Cycle sky presets / pause or resume the simulation |
| 1 / 2 / 3 / 4 | Preview a hearth, hide lodge, monolith or gate |
| [ / ] | Rotate the plan |
| Click terrain, Enter or repeat the number | Confirm a valid placement |
| 5 / 6 | Spend four wood to stoke the hearths / call a mammoth and gain twelve food |
| B / H / P | Field guide / toggle HUD / save a HUD-free PNG |
| Escape | Close the guide or cancel the plan. Another Escape exits the native window |

Use the bottom dock with a mouse, or tap the browser controls. A green preview means the site is available. Red marks an obstruction, steep ground, water or missing materials. The game checks the site again before spending anything. A lodge adds up to two villagers, with a limit of twenty. The field guide shows the current era. Native photos are named `solstice3d_shot_N.png` in the working directory. Browser photos download as PNGs.

## Camera and gallery

```sh
mkdir -p opus/stone-age-3d/out/work
unset WAYLAND_DISPLAY
__GLX_VENDOR_LIBRARY_NAME=mesa LIBGL_ALWAYS_SOFTWARE=1 \
  ./opus/stone-age-3d/out/solstice3d --shot river --time 0.94 --no-hud \
  --width 1600 --height 900 --screenshot opus/stone-age-3d/out/work/aurora.png
```

Use an existing output directory. `--screenshot` writes a PNG, or a binary PPM for a `.ppm` suffix. With no screenshot argument the window stays interactive. `--time` is a fraction of the day, `--yaw`, `--pitch` and `--fov` are radians, and `--cx`, `--cy`, `--cz` and `--dist` use world units in metres. `--paused` freezes simulation time. `--guide` and `--preview 1` through `--preview 4` can also be captured.

| Shot | Time | View |
| --- | --- | --- |
| `valley` | 0.736 | Ember dusk, the sun in the arch |
| `river` | 0.35 | Daylight across the meltwater |
| `river` | 0.94 | The river preset uses a wider lens at night |
| `mammoth` | 0.355 | The lead bull and the hunter |
| `sanctuary` | 0.727 | The raised gate and braziers |
| `camp` | 0.91 | A firelit view between the lodges |

Run `bash opus/stone-age-3d/assets_src/capture.sh` after building to regenerate the six files in `out/` and their identical copies in `assets/showcase/` at the repository root. The script uses Mesa, checks that all eight models loaded and, when ImageMagick is available, recompresses PNGs after verifying the decoded RGB data matches.

## Browser edition

Open [web/index.html](web/index.html) directly in a current browser with WebGL 2, WebAssembly, `createImageBitmap` and `DecompressionStream`. The `web/` directory works by itself offline. No install, local server or CDN is required. On HTTP(S) the renderer also tries the full maps from `../assets/` and falls back to an embedded compact GLB for each missing model.

- `?quality=full&shot=river&time=.94&paused&no-hud` selects the aurora view. `quality=fast` reduces rendering work. Software renderers and touch devices normally select fast mode automatically.
- `width=1120` limits the longer drawing-buffer dimension. `offline` forces the compact models even on HTTP(S).
- The compact meshes use the same full-detail triangle indices and smaller texture mips. Fast mode selects additional low-detail index sets for spruce and boulder instances. WebGL uses 4× MSAA and floating-point colour where supported.
- [The Stone WASM kernel](src/wasm_sim.stone) has zero imports. It shares terrain, sun, build rules, clearance checks, warmth, fuel and era calculations with the desktop version through [valley.stone](src/valley.stone). The browser host handles input, WebGL, resource updates and pursuit of the kernel's continuous paths. Desktop villagers gather on arrival at their destinations. The browser credits crews at eight-second intervals, so the two editions do not produce identical replay histories.

## Blender assets

The eight GLBs contain **72,606 full-detail triangles** and 24 embedded PNG maps. Each file can be imported into Blender independently. The authoring script uses Blender's bundled Python, mathutils and NumPy to construct subdivided surface patches, swept curves and UV islands. It bakes pigment, tangent-space relief normals and horizon occlusion with roughness and metallic channels. Blender triangulates the meshes and computes MikkTSpace tangents during glTF export.

| GLB | Triangles | Full map size | Main detail |
| --- | ---: | ---: | --- |
| [Mammoth](assets/mammoth.glb) | 24,246 | 768×512 | Layered guard hair, curled trunk, ivory tusks and articulated feet |
| [Lodge](assets/lodge.glb) | 15,506 | 512×384 | Stitched hides, recessed doorway, lashings and antler crest |
| [Trilithon](assets/trilithon.glb) | 14,876 | 512×512 | Fractured uprights, capstone, spiral relief and braziers |
| [Hunter](assets/hunter.glb) | 5,796 | 256×256 | Fur mantle, tunic, spear and bone ornaments |
| [Stag](assets/stag.glb) | 4,590 | 256×256 | Tapered limbs and branching antlers |
| [Monolith](assets/monolith.glb) | 3,460 | 320×320 | Weathered stone and carved solar marks |
| [Spruce](assets/spruce.glb) | 3,142 | 256×384 | Timber trunk and wind-driven sprays, 482 triangles in fast mode |
| [Boulder](assets/boulder.glb) | 990 | 192×192 | Split granite and flakes, 96 triangles in fast mode |

Regenerate the collection and `web/models.js` using Blender 5.2 LTS. This offline authoring step is separate from running the game. Passing `-- mammoth` after the script rebuilds one model and replaces its entry in the existing offline bundle. A complete build also works from an empty asset directory.

```sh
blender --background --factory-startup --python-exit-code 1 \
  --python opus/stone-age-3d/assets_src/build_blender_assets.py
```

To verify the distributed assets without rebuilding them, use Blender's importer to check the meshes, UVs, animation attributes, materials and texture dimensions.

```sh
blender --background --factory-startup --python-exit-code 1 \
  --python opus/stone-age-3d/assets_src/build_blender_assets.py -- check
```

### Exchange profile

[The native reader](src/gltf.stone) and [GPU uploader](src/gltf_gpu.stone) implement a deliberately narrow glTF 2.0 profile. Join objects, apply transforms, triangulate, provide UV0 and enable normal and tangent export. Export one unskinned mesh node with one indexed triangle primitive in a self-contained GLB. Use metres, Y up, +Z forward and place the origin at the feet or foundation. Replace the corresponding named file in a custom asset directory.

- Required attributes are float32 `POSITION`, `NORMAL` and `TANGENT` plus `TEXCOORD_0` in float32 or normalized unsigned 8/16-bit form. Attribute views can be interleaved. Indices are packed unsigned 8/16/32-bit triangles.
- `COLOR_0` modulates pigment. Optional float `_PART` selects the local animation region. The vertex shader drives gait, foot contact, wind and trunk movement. The game does not import skeletal clips. `extras.solsticeLowIndices` may identify a second standard index accessor.
- Use opaque or alpha-masked metallic/roughness materials with embedded maps on UV0. The native [PNG reader](src/png.stone) supports non-interlaced 8-bit RGB and RGBA. The [JPEG reader](src/jpeg.stone) supports 8-bit baseline grayscale or one interleaved YCbCr scan with 4:4:4, 4:2:2 or 4:2:0 sampling. Textures are limited to 4096 pixels on either axis. Pigment uses sRGB sampling. Normals and packed occlusion/roughness/metallic maps stay linear. Each receives a mip chain and trilinear filtering.
- The native reader caps a GLB at 64 MiB and its JSON chunk at 256 KiB. Sparse accessors, required glTF extensions, external buffers, secondary UV sets and alpha blending are outside this profile.

## Rendering and verification

The native game uses Stone for simulation, mesh generation, GLB and image decoding, matrix math, rendering and HUD construction. It calls the system GLFW and OpenGL libraries directly. Both editions compile the GLSL strings in [shaders.stone](src/shaders.stone). The full frame uses a 2048² filtered directional shadow map, two six-face hearth shadow maps, a reflected camera, a pre-water colour/depth resolve, HDR lighting, screen-space ambient occlusion, shadow-tested light shafts, bloom and filmic tone mapping. Fast mode uses one sample, a 1024² directional map and unshadowed local lights. Native fast mode caps the longer internal dimension at 768 pixels while keeping the HUD at window resolution.

After edits to the kernel, shaders or shared scenery, rebuild the WASM file and regenerate `web/kernel.js`. The Python packer runs [web_scene.stone](src/web_scene.stone) to export the desktop scenery and embeds the compiled kernel and shader text. Run the following from the repository root.

```sh
./bootstrap/bin/stone check --no-cache opus/stone-age-3d/src/main.stone
for module in world wasm_sim gltf png jpeg culling hud_layout; do
  ./bootstrap/bin/stone test "opus/stone-age-3d/src/$module.stone" || exit 1
done
./bootstrap/bin/stone verify opus/stone-age-3d/src/world.stone
./bootstrap/bin/stone build --release --emit wasm opus/stone-age-3d/src/wasm_sim.stone \
  -o opus/stone-age-3d/web/solstice_sim.wasm
python3 -B opus/stone-age-3d/assets_src/pack_web.py
for script in opus/stone-age-3d/web/*.js opus/stone-age-3d/assets_src/*.cjs; do
  node --check "$script" || exit 1
done
node opus/stone-age-3d/assets_src/check_web.cjs
```

The bounded `solstice_tribe_safety` model covers abstract fuel, wood, shelter and era invariants. The unit suites separately exercise real movement, placement, decoding, culling and HUD coordinates. The dependency-free Node check compares shader strings, model topology, WASM bytes and imports, and terrain and economic rules.

For an optional browser smoke test, make `playwright-core` available to Node and set `SOLSTICE_CHROME` to your Chromium executable if needed. Run `node opus/stone-age-3d/assets_src/browser_smoke.cjs --screenshots`. It tests a disconnected local page and intercepts HTTPS requests against local files. It checks actual WebGL texture uploads, both levels of detail, blocked and valid placements, resource changes, pausing and PNG export. Test captures go to the ignored `out/work/` directory.
