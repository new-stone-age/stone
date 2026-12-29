# Stone Brand Guidelines

Visual identity, color tokens, typography, emblem standards, and editorial voice for **Stone** (`github.com/ModularDevLabs/stone`, ModularDevLabs).

## Brand Identity

- **Name:** Stone (capitalized as a proper noun in prose; CLI binaries and subcommands use lowercase `stone` and `stonec`).
- **Taglines:**
  - Hero motto: `Welcome to the New Stone Age.`
  - Primary: `Stone — Systems software built to last.`
  - Short mark: `Carved in Stone.`
- **Emblem:** Faceted architectural keystone (`assets/icon.svg`, `viewBox="0 0 128 128"`).
- **Visual Direction:** Clean architectural stonework paired with drafting-table precision. High-contrast dark slate surfaces anchor engineering pages, warm limestone surfaces handle light documentation and print, gold accents mark primary controls and key metrics, and emerald appears only on verified pass states.
- **Promotional Imagery Policy:** Promotional materials, social cards, landing pages, and launch videos use clean architectural stonework, drafting geometry, and real compiled outputs (terrain rendering, raycasting, orbital simulation, terminal and WebAssembly demos, benchmark charts) rather than overt religious iconography. Stone keeps its classical architectural and Scholastic vocabulary (`covenant`, `office`, `steward`, `entrust`, `@sanctuary`, `canon`, `Demonstratio`) inside the language itself, where those terms map directly to concrete compiler constructs.

## Color Palette

| Token | Name | Hex | RGB | Primary Use |
|---|---|---|---|---|
| `--bg-obsidian` | Obsidian Slate | `#0B0E1D` | `11, 14, 29` | Primary dark canvas, hero backgrounds, video frames |
| `--bg-slate` | Masonry Slate | `#131830` | `19, 24, 48` | Elevated dark cards, code panels, navigation bars, table surfaces |
| `--bg-limestone` | Raw Limestone | `#F6F1E6` | `246, 241, 230` | Light-mode documentation canvas, primary light text on dark backgrounds |
| `--fg-stone` | Carved Stone | `#DFD7C5` | `223, 215, 197` | Display headlines on dark backgrounds, secondary warm neutral |
| `--accent-gold` | Chiseled Gold | `#E2B64C` | `226, 182, 76` | Primary CTAs, links, metrics, syntax highlights, hairline borders (`rgba(226,182,76,0.24)`) |
| `--status-emerald` | Verified Emerald | `#5FD394` | `95, 211, 148` | Verified test badges, passing proof counts, `0 B diff` and `0 GC sweeps` indicators |

### Contrast and Usage Rules

- Set body copy on Obsidian Slate (`#0B0E1D`) and Masonry Slate (`#131830`) in **Raw Limestone (`#F6F1E6`)** or **Carved Stone (`#DFD7C5`)**. Both exceed WCAG AAA contrast (over 12:1 on `#0B0E1D`).
- Set button text on **Chiseled Gold (`#E2B64C`)** fills in **Obsidian Slate (`#0B0E1D`)** (contrast ratio ~10.3:1). Never set white text on Chiseled Gold.
- Reserve **Verified Emerald (`#5FD394`)** for factual pass states (`230/230 passed`, `valid on disk`, `0 B diff`, `0 leaks`). Keep it out of decorative artwork.
- Avoid neon gradients, cyan or magenta glow filters, and saturated crimson palettes. Keep surfaces flat, matte, and restrained.

## Typography

Stone pairs a classical display serif for editorial headlines with a neutral UI sans-serif and a tabular monospace face for code, byte counts, and hashes.

| Role | Preferred Stack | Fallback Stack | Weight / Tracking |
|---|---|---|---|
| Display & Headings | `Cormorant Garamond`, `Newsreader`, `EB Garamond` | `Georgia`, `"Palatino Linotype"`, `Palatino`, serif | 600–700, `-0.01em` on H1/H2; `0.08em` uppercase for wordmark `STONE` |
| Body & UI | `Inter`, `Instrument Sans` | `ui-sans-serif`, `system-ui`, `-apple-system`, `"Segoe UI"`, sans-serif | 400 body (`1.6` line-height), 600 buttons and labels |
| Code, Metrics & Hashes | `JetBrains Mono`, `IBM Plex Mono` | `ui-monospace`, `SFMono-Regular`, `Menlo`, `Consolas`, monospace | 400–600, `font-variant-numeric: tabular-nums` for tables and benchmarks |

### Typographic Conventions

- Render SHA-256 hashes, byte counts (`1,050 B`, `1,334,169 B`), CLI flags (`--emit macho`), and language keywords (`@sanctuary`, `entrust`, `covenant`) in monospace.
- Use sentence case for section headings and UI labels. Reserve ALL CAPS for small eyebrow metadata (`ZERO-TOOL CODEGEN`, `VERIFIED 3-OS`) with `0.12em–0.16em` letter spacing.

## Logo and Emblem Rules (`assets/icon.svg`)

The canonical vector mark lives at `assets/icon.svg` (`viewBox="0 0 128 128"`). It shows a faceted architectural keystone centered inside a rounded dark slate tile (`rx="26"`):

- A deep slate gradient backdrop (`#0f1426` to `#1b2340`) framed by a subtle hairline gold blueprint rectangle (`rx="16"`).
- A symmetrical trapezoid limestone keystone (`#f7f3e9` to `#dfd7c5`) outlined in Chiseled Gold, with a shaded right bevel facet (`#c7beab` to `#9e9584`) suggesting dressed masonry depth.
- Two recessed geometric chevrons cut into the face of the keystone: a dark slate upper chevron and a Chiseled Gold lower chevron. The mark is purely architectural and geometric, containing no religious emblems or decorative flourishes.

### Clear Space and Sizing

- **Minimum clear space:** Leave at least `0.25 × W` (one quarter of the icon width) of open space on all four sides. A 64 px emblem requires 16 px of clear margin around its perimeter.
- **Minimum digital size:** `24 × 24 px` for UI icons and favicons; `48 × 48 px` when paired with the `STONE` wordmark.
- **Wordmark lockup:** Place the `STONE` serif wordmark (`letter-spacing: 0.08em`, weight 600) to the right of the emblem with a gap of `0.33 × W`, optically centered on the emblem's vertical midpoint.

### Do and Do Not

- **Do** render `assets/icon.svg` directly from SVG at any scale, or export crisp 2× PNGs for social platforms.
- **Do** place the icon on Obsidian Slate (`#0B0E1D`), Masonry Slate (`#131830`), or Raw Limestone (`#F6F1E6`).
- **Do not** stretch, rotate, skew, remove the bevel facet or blueprint frame, or recolor the chevrons outside the palette.
- **Do not** add heavy drop shadows or glowing halos behind the emblem on light surfaces.

## Editorial Voice and Tone

Write like a senior systems engineer walking a colleague through a working build on a bench.

### Principles

1. **Evidence first.** Lead with the exact command, byte size, SHA-256 hash, or benchmark timing. Let readers draw their own conclusions from the numbers.
2. **State limits plainly.** Note openly that Stone's zero-dependency Post-Quantum cryptography and TLS 1.3 pass NIST Known Answer Tests, live public internet checks, and ASan+LSan+UBSan, while awaiting an independent external third-party audit. Explain benchmark compiler flags and baseline conditions transparently.
3. **Plain, concrete English.** Prefer specific nouns (`ELF64`, `LC_CODE_SIGNATURE`, `KERNEL32.dll`, `X25519MLKEM768`, `SPIR-V`) over abstract praise.
4. **Stand on Stone's own merits.** Compare Stone neutrally against mainstream systems languages (C/C++, Rust, Go, Zig) when helpful, without attacking or disparaging other projects.
5. **Keep language vocabulary matter-of-fact.** When documenting `covenant`, `office`, `steward`, `entrust`, `@sanctuary`, `canon`, or `Demonstratio`, explain what each construct enforces in the compiler and move on.

### Language to Avoid

- Marketing inflation: *groundbreaking, revolutionary, breathtaking, seamless, game-changer, unleash, elevate, next-generation, robust, pivotal*.
- Formulaic framing: *"not just X, but Y"*, *"Here's the thing"*, *"Let's dive in"*, *"We're thrilled to announce"*, *"Let that sink in"*, *"That is the real win"*.
- Borrowed authority: *"experts agree"*, *"industry-leading"*, *"battle-tested"* (cite the exact test count, sanitizer run, or OS build instead).

### Sample Rewrites

- **Avoid:** "Stone isn't just another systems language — it's a groundbreaking, seamless shift that elevates zero-dependency compilation."
- **Write:** "Under `env -i` with no Clang, GCC, or Xcode installed, Stone writes runnable 1,050 B Linux ELF64, 2,048 B Windows 11 PE32+, and 4,244 B Apple `codesign`-valid macOS Mach-O binaries directly to disk."
- **Avoid:** "We're thrilled to unveil our robust, military-grade Post-Quantum TLS stack."
- **Write:** "Stone's zero-OpenSSL TLS 1.3 client negotiates `X25519MLKEM768` live against `cloudflare.com` and `example.com`. It passes NIST FIPS 202/203/SP 800-38D KATs and ASan+LSan+UBSan, and has not yet undergone an independent external audit."
