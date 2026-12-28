# Stone 0.2.0 Flagship Website (`site/`)

Self-contained static website for Stone 0.2.0 (`site/index.html`) and a plain-text onboarding reference for coding agents (`site/llms.txt`). No build step, CDN, or tracking scripts are required.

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

- `site/index.html`: Full interactive site with Obsidian Slate and Raw Limestone themes, launch film player, 5 interactive compiler sandboxes (Demonstratio prover, algebraic effect handlers and `extern "C"` FFI, RC-1 ownership stepper, BFS `verify` explorer, and 5-target zero-LLVM binary inspector), 14-module KiCad 10 clean sweep benchmarks, Petra showcases, searchable 65-module catalog, 6-module self-hosted compiler breakdown, and media kit links.
- `site/llms.txt`: Single-fetch plain-text reference for AI coding agents covering zero-Rust LLVM 23 bootstrap commands, 5 zero-LLVM targets, syntax, effects, `extern "C"`, KiCad 10 benchmarks, `65/65` modules, and security disclosures.
