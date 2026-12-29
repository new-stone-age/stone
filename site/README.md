# Stone 0.2.0 Flagship Website (`site/`)

Self-contained static website for Stone 0.2.0 (`site/index.html`), full interactive Getting Started guide (`site/getting-started.html`), and a plain-text onboarding reference for coding agents (`site/llms.txt`). No build step, CDN, or tracking scripts are required.

## Local Preview

Open directly in a browser:

```sh
xdg-open site/index.html   # Linux
open site/index.html       # macOS
```

Or serve from the repository root so relative links to `../assets/`, `../promo/`, `../opus/`, `../docs/`, and `../SECURITY.md` resolve:

```sh
python3 -m http.server 8000
# Visit: http://127.0.0.1:8000/site/
```

## Static Hosting (GitHub Pages / Cloudflare Pages)

- Publish the repository root so `/site/`, `/assets/`, `/promo/`, `/opus/`, and `/docs/` stay at their relative paths, or map your domain root to serve `site/index.html` alongside those directories.
- No Node, npm, bundler, or external font/CSS/JS host is required.

## Contents

- `site/index.html`: Editorial obsidian/paper flagship launch site (*Welcome to the New Stone Age. Carved in Stone.*) with interactive hero contour field, hairline command bar, 1BRC/KiCad/OpenGL/AES-NI/size benchmarks, on-page Getting Started walkthrough, Demonstratio divisor slider & x86-64 diff, BFS `verify` graph explorer, offices & multi-shot algebraic effects, Stone vs Rust lifetime comparison + CFG ownership stepper, 5-target zero-LLVM byte-map inspector, double LLVM 23 fixed-point breakdown, native OpenGL/Petra/WASM/film showcase, and searchable 65-module index.
- `site/getting-started.html`: Dedicated web version of the 10-minute Getting Started guide covering running `.stone` files vs building double-clickable native apps, `bootstrap/install.sh [--desktop]`, all 7 live-verified code examples with copy buttons, CLI cheat sheet, and browser WASM showcases.
- `site/llms.txt`: Single-fetch plain-text reference for AI coding agents covering zero-Rust/zero-C LLVM 23 bootstrap commands, 5 zero-LLVM targets, syntax, effects, `extern "C"`, KiCad 10 benchmarks, `65/65` modules, and security disclosures.
