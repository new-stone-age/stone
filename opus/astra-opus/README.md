# First Light

[Open the studio](web/index.html) · [Watch the 15-second film](out/first-light.mp4) · [Read the measurements](out/exposure.csv) · [Inspect the signed edition](out/morning.stpack)

![Sunlight through a mountain pass, with a forest and its reflection on the lake](out/daybreak.png)

A morning lasts 144 minutes in this imaginary valley. Watch the last northern lights disappear, find the six seconds when the sun first shows above the ridge, then skip a stone through its reflection.

Open [web/index.html](web/index.html) directly from disk in a browser with WebAssembly and BigInt. You can take the HTML file alone. It carries a byte-for-byte copy of [the compiled Stone module](web/first_light.wasm). On a web origin the page also accepts the matching sibling module. There are no external fonts, photographs, textures or libraries.

## At the lake

- Choose **Aurora** and press **Play** to follow the changing light. Drag the time ruler to step through the morning in six-second intervals.
- Open **Field notes** or press the sun meter. Select **First ray**, **Half disc** or **Full sun** to visit that reading. **Save light log** exports the entire morning as CSV.
- Drag the view to pan. Pinch or use the wheel to zoom about the pointer. **Conditions** controls the breeze, cloud cover, snow and magnification.
- Try **Daybreak**, turn the breeze down and tap open water. The optional speaker control enables four splashes. **Save frame** develops a PNG with the current framing and any visible wake, at 2,560 pixels on the long edge.

| Shortcut | Result |
| --- | --- |
| `1` through `4` | Aurora, The Pass, Daybreak, Summit |
| `Space` | Play or pause when the view has focus |
| `←` or `→` | Move one minute. Hold `Shift` to move six seconds |
| `K` | Skip a stone |
| `R` | Restore the current composition |
| `F` or `Esc` | Enter the unobstructed view or leave it |
| `S` | Save a PNG |

## The four prints

| Print | Valley time | Native pixels | Render time |
| --- | --- | ---: | ---: |
| [Aurora](out/aurora.png) | 04:33:00 | 3,840 × 2,160 | 254.024 s |
| [The Pass](out/the-pass.png) | 05:33:00 | 2,160 × 3,840 | 126.310 s |
| [Daybreak](out/daybreak.png) | 05:47:12 | 3,840 × 2,160 | 93.903 s |
| [Summit](out/summit.png) | 06:23:36 | 3,200 × 1,800 | 68.192 s |

Every print averages four samples per pixel. Stone writes RGB bytes through `Fs.write_ppm`. Pillow handles lossless PNG storage. Decoding and comparing all four files against their source rasters found zero changed pixels.

![Northern lights over the same lake before sunrise](out/aurora.png)

## How the view works

[wasm_kernel.stone](wasm_kernel.stone) is the shared `@sanctuary` core. The same scalar code runs under native `-O3` and in WebAssembly.

Seven ridgelines define a layered landscape. Relief derivatives pick out sunlit facets and snow shelves. Two staggered stands of firs fringe each wooded slope. The camera reflects about the lake plane, which gives each range its own shoreline. A folded curtain of nine luminous sheets fades with the morning. The browser host schedules pixel strips, presents them on canvas and handles the controls.

A tap maps a point on the image back to the lake plane under a camera 1.42 m above water. Three parabolic flights span 5.596 m. At 0, 580, 990 and 1,280 ms, each contact launches spray and a spreading wave packet. The reflected ray changes direction with the combined slope of the rings. The studio plays this at three-quarter speed. The film uses the original contact times.

The meter integrates the visible length of 48 vertical chords through a moving solar disc at each of 1,441 instants. One basis point is 0.01 percentage point. The meter measures the fraction clear of terrain. Clouds change the image independently. The solar track, landscape and weather are artistic models for this valley. The times have no geographical or forecasting significance.

| First reading | Tick | Local time | Visible |
| --- | ---: | --- | ---: |
| Any light | 545 | 05:24:30 | 0.05% |
| At least half | 630 | 05:33:00 | 50.86% |
| Entire disc | 714 | 05:41:24 | 100% |

[main.stone](main.stone) hosts the print room, camera moves, command line and state models. The `Darkroom` office can be entrusted to `PlateWriter`, which writes and checks a PPM, or to `ContactSheet`, which checks the dimensions in memory. [soundscape.stone](soundscape.stone) generates 720,000 mono samples of filtered wind, lake wash, bird calls and impacts at 48 kHz. The impacts begin at samples 480,000, 507,840, 527,520 and 541,440. Comparing 6,144 decoded AAC samples at each impact against the original WAV gave the highest correlation at zero offset in all four cases. [archive.stone](archive.stone) generates the detector log and packages the edition.

## Build and check

Run all commands from the Stone repository root. The commands use the repository's release compiler. The native runtime uses libc and libm. Node checks the web module. The studio packaging step uses Python 3. Reproducing the media also uses Pillow and FFmpeg with libx264 and AAC.

```sh
set -e
mkdir -p /tmp/astra_opus_work
export TMPDIR=/tmp/astra_opus_work
./target/release/stone check --prove opus/astra-opus/main.stone
./target/release/stone verify opus/astra-opus/main.stone
./target/release/stone test opus/astra-opus/main.stone
./target/release/stone build --release opus/astra-opus/main.stone -o /tmp/astra_opus
ldd /tmp/astra_opus
STONE_MEM_STATS=1 /tmp/astra_opus
```

The default run makes a 1,344 × 756 proof at `/tmp/astra_opus_sample.ppm`, then compresses, encrypts, opens, signs and checks a fresh detector log in memory. To check the supplied edition, run this before regenerating any of its files.

```sh
/tmp/astra_opus audit 23bb08a058c42ce173e390d94e2b367c196b33deccbb39c4c7fe872b1daf5965
```

### Rebuild the studio

The next block recompiles the kernel and refreshes the inline copy. Run the build block above first to set up the temporary directory. It also checks HTML nesting, validates the module interface and checks all detector readings against the native CSV.

```sh
./target/release/stone check --prove opus/astra-opus/wasm_kernel.stone
./target/release/stone test opus/astra-opus/wasm_kernel.stone
./target/release/stone build --emit wasm opus/astra-opus/wasm_kernel.stone -o opus/astra-opus/web/first_light.wasm
mv -f opus/astra-opus/web/first_light.ll /tmp/astra_opus_work/first_light.ll
python3 - <<'PY'
from base64 import b64encode
from html.parser import HTMLParser
from pathlib import Path
import re

web = Path("opus/astra-opus/web")
page = web / "index.html"
binary = (web / "first_light.wasm").read_bytes()
js = "const INLINE_WASM = '" + b64encode(binary).decode("ascii") + "';"
html, count = re.subn("const INLINE_WASM = '[^']*';", js, page.read_text())
assert count == 1

class Balance(HTMLParser):
    stack = []
    ids = set()
    def handle_starttag(self, tag, attrs):
        if tag not in "meta link br hr img input area base col embed param source track wbr".split():
            self.stack.append(tag)
        key = dict(attrs).get("id")
        if key:
            assert key not in self.ids
            self.ids.add(key)
    def handle_endtag(self, tag):
        assert self.stack.pop() == tag

p = Balance()
p.feed(html)
p.close()
assert not p.stack
assert set(re.findall(r"\$\('([^']+)'\)", html)) <= p.ids
script, = re.findall(r"<script>([\s\S]*?)</script>", html)
Path("/tmp/astra_opus_work/index.js").write_text(script)
page.write_text(html)
PY
node --check /tmp/astra_opus_work/index.js
node --input-type=module <<'JS'
import {readFileSync as read} from 'node:fs'
import assert from 'node:assert/strict'
const base = 'opus/astra-opus/'
const wasm = read(base + 'web/first_light.wasm')
const inline = read(base + 'web/index.html', 'utf8').match(/const INLINE_WASM = '([^']*)';/)
assert.deepEqual(wasm, Buffer.from(inline[1], 'base64'))
const {module, instance} = await WebAssembly.instantiate(wasm, {})
assert.deepEqual(WebAssembly.Module.imports(module), [])
const k = instance.exports
assert.deepEqual([1n, 5000n, 10000n].map(n => k.first_light(n)), [545n, 630n, 714n])
const readings = read(base + 'out/exposure.csv', 'utf8').trimEnd().split('\n').slice(1)
assert.equal(readings.length, 1441)
readings.forEach((row, i) => {
    const [tick, , exposed, hidden] = row.split(',')
    const value = k.meter(BigInt(i))
    assert.equal(+tick, i)
    assert.equal(BigInt(exposed), value)
    assert.equal(BigInt(hidden), k.blocked(value))
})
console.log(wasm.length, 'bytes, zero imports, 1441 readings verified')
JS
```

### Reproduce the gallery and film

These commands overwrite the corresponding media. Allow about 4.2 GB of temporary space for the 360 uncompressed frames, stills and audio. To print just one view, use `/tmp/astra_opus stills 0` for Daybreak, `1` for Aurora, `2` for The Pass or `3` for Summit.

```sh
mkdir -p opus/astra-opus/out /tmp/astra_opus_frames
export STONE_MEM_STATS=1
/tmp/astra_opus stills
python3 - <<'PY'
from PIL import Image, ImageChops
from pathlib import Path
for name in ("daybreak", "aurora", "the-pass", "summit"):
    path = Path("opus/astra-opus/out") / (name + ".png")
    with Image.open("/tmp/astra_opus_" + name + ".ppm") as p:
        p.save(path, compress_level=8 if name == "daybreak" else 7)
        with Image.open(path) as check:
            assert check.size == p.size and check.mode == "RGB"
            assert ImageChops.difference(p, check).getbbox() is None
PY
/tmp/astra_opus sound
/tmp/astra_opus log

# Disjoint half-open ranges. A single /tmp/astra_opus film also writes all frames.
/tmp/astra_opus film   0  59 & a=$!
/tmp/astra_opus film  59 138 & b=$!
/tmp/astra_opus film 138 250 & c=$!
/tmp/astra_opus film 250 360 & d=$!
wait "$a"
wait "$b"
wait "$c"
wait "$d"

ffmpeg -hide_banner -loglevel warning -nostats -y -filter_threads 2 \
  -framerate 24 -start_number 0 -i /tmp/astra_opus_frames/frame-%03d.ppm \
  -i /tmp/astra_opus_lake.wav -map 0:v:0 -map 1:a:0 \
  -vf 'scale=1920:1080:flags=lanczos:out_color_matrix=bt709,format=yuv420p' \
  -c:v libx264 -preset slow -crf 15 -threads 4 -pix_fmt yuv420p \
  -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
  -c:a aac -b:a 160k -ar 48000 -movflags +faststart \
  -metadata title='First Light' -metadata comment='A morning in Stone' \
  opus/astra-opus/out/first-light.mp4
ffprobe -v error -count_frames -show_entries \
  stream=codec_name,width,height,r_frame_rate,nb_read_frames,sample_rate,channels,duration \
  -of json opus/astra-opus/out/first-light.mp4
ffmpeg -v error -i opus/astra-opus/out/first-light.mp4 -f null -
```

### The edition

[The 82,050-byte packet](out/morning.stpack) covers the four Stone modules, the studio HTML and WASM, all four prints, the film and the CSV. Its catalogue contains a SHA3-256 digest of each file's raw bytes and a copy of all 1,441 readings. Rebuilds of the media can differ with codec or compiler versions.

The native program uses Stone's `StoneZstd` steward for level-five compression. It encapsulates a fresh ML-KEM-768 key, authenticates the header with AES-256-GCM, opens the transport copy in memory and checks that changing the associated data is rejected. A fresh one-time WOTS+ key signs both the encrypted transport and a public compressed copy. Secret keys are never written to the packet. Only the public copy can be reopened after the process exits.

The nine newline-separated fields are the edition, one-time public key, catalogue digest, KEM public key, encapsulation, nonce, GCM ciphertext with tag, public Zstd frame and signature. The signature covers the first eight fields joined by LF. The key ID is SHA3-256 over the ASCII hex of the one-time public key.

`audit` verifies the signature, checks every file digest, decompresses the public catalogue and recomputes the detector log. This is a self-signed edition. A key ID retained separately is necessary to identify a specific edition if someone replaces the entire folder. The catalogue is public by design.

After verification, you can list the catalogue without a Stone runtime using Python and the Zstd command line.

```sh
python3 - <<'PY' | zstd -dq -c | sed -n '1,14p'
from pathlib import Path
import sys
fields = Path("opus/astra-opus/out/morning.stpack").read_text().splitlines()
sys.stdout.buffer.write(bytes.fromhex(fields[7]))
PY
```

To issue a new edition after a rebuild, run the following commands. This replaces the packet and prints a new key ID.

```sh
/tmp/astra_opus seal
/tmp/astra_opus audit
```

## Verification record

Measured on Linux x86-64 with an AMD Ryzen 7 2700X, Stone 0.1.0, Node 26.15.1, Pillow 12.3.0 and FFmpeg 9.0.2. The host was handling other jobs throughout. Times are single observed runs. The native check includes the imported kernel, so the two proof counts overlap.

| Gate | Native program | WebAssembly kernel |
| --- | --- | --- |
| Demonstratio | 126 proven, 108 guarded, 0 disproven | 66 proven, 80 guarded, 0 disproven |
| Tests | 6 passed, 0 failed | 11 passed, 0 failed |
| Compiler build time | 31.555 s | 4.179 s |
| Output | 392,272 bytes, `-O3` | 28,711 bytes, 58 functions, 0 imports |
| Elided checks in generated code | 32 of 47 | 6 of 6 |

Contracts cover RGB packing and extraction, the bounds of the detector, the pixel budget of an exposure and exact sample offsets. The elapsed-time and strip models are bounded abstractions of the two protocols. They do not verify the browser or the optical approximation as a whole.

- **Four contacts.** Breadth-first search explored 978 states, including suspension, cancellation and a replacement throw between 10 ms ticks. The contacts spend 8, 4, 2 and 1 units from a budget of 15. The remaining budget stays nonnegative and each hit falls in its time interval.
- **Four strips.** Breadth-first search explored 735 states with arbitrary delivery order and up to four edits. A completed frame can replace the visible one only for the requested revision. Both models passed with zero violations.

| Workload | Wall time | Detail |
| --- | ---: | --- |
| Default native run | 3.34 s | Proof image and in-memory authenticated round trip |
| All four prints | 542.55 s | 122,572,800 source samples, 124.76 s of user CPU time |
| Film render | 2,347 s | Four processes, 1,327,104,000 pixels, 1,687.26 s combined user CPU time |
| Sound | 0.27 s | 720,000 samples, −4.3 dBFS peak in the source WAV |
| Encode | 279.04 s | 360 frames at 24 fps, H.264 at 1,920 × 1,080, mono AAC at 48 kHz |
| Seal | 1.24 s | 31,910 catalogue bytes compressed to 12,158 bytes |
| Pinned audit | 0.57 s | All 12 file digests and all 1,441 readings |

`ldd` reported only libc and libm besides the platform loader and vDSO. `STONE_MEM_STATS=1` reported zero collector sweeps for the sample, gallery, each film process, audio, log, seal and audit. Peak live bytes were 58,438,346 for the print run and at most 27,837,337 per film process.

**Agreement between targets.** A 96 × 54 sample grid on each print and the proof image gave 25,920 identical native and WASM pixels. A further 59,040 comparisons over all 360 source frames matched exactly, including 4,353 samples affected by the wake. The offline browser CSV matched the native file byte for byte.

**Rounding.** Comparing the entire 1,344 × 756 proof image found 4 pixels out of 1,016,064 that differed by up to two channel levels out of 255. Stone's native release build permits fused multiply-add operations. For a diagnostic run, compiling the same generated C with Clang's `-ffp-contract=off` produced a complete match with WebAssembly. The distributed media use the ordinary Stone release build.

**Studio.** The self-contained HTML file is 85,850 bytes, including the module. The markup check balanced 156 tags, found 54 unique IDs and checked the embedded module against the standalone binary. `node --check` passed. Offline Chromium rendered the HTML on its own with no network requests. The checks included a 320 × 568 touch viewport, pinch zoom, rotation, playback, a second run with workers disabled, four splash cues, and a 2,560 × 1,392 PNG download from the desktop view.

**Edition.** The catalogue digest is `e7b3d15c810b83d34cc6257c88a73a2f68d17812f60484771958dd5d50cb5212`. A separate Python SHA3-256 calculation and the command-line Zstd decoder reproduced the full catalogue. Tests on a disposable copy rejected an unrelated key ID, changes to the encapsulation, nonce, ciphertext, public frame or signature, and changes to the PNG, CSV or MP4. [Git attributes](.gitattributes) preserve LF line endings in signed text. [The local ignore exception](web/.gitignore) keeps the compiled module available to version control.
