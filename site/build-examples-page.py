#!/usr/bin/env python3
"""Generate `site/examples.html` directly from the verified `examples/[0-9][0-9]_*.stone` files."""

from __future__ import annotations

import html
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXAMPLES_DIR = ROOT / "examples"
OUT_HTML = ROOT / "site" / "examples.html"

KEYWORDS = {
    "pub", "fn", "let", "mut", "const", "struct", "enum", "impl", "match", "if",
    "else", "while", "for", "in", "return", "break", "continue", "use", "test",
    "assert", "requires", "ensures", "needs", "fails", "fail", "try", "catch",
    "entrust", "office", "steward", "effect", "perform", "handle", "with",
    "verify", "state", "action", "when", "invariant", "extern", "view", "move",
    "true", "false", "covenant", "defer", "loop",
}

TYPES = {
    "i8", "i16", "i32", "i64", "isize", "u8", "u16", "u32", "u64", "usize",
    "f32", "f64", "bool", "char", "str", "ptr", "Vec", "Map", "Set", "Bytes",
    "Option", "Result", "Host", "Unsafe", "Fs", "MemFs", "Clock", "FixedClock",
    "Env", "Stdio", "Json", "Parallel", "Crypto", "Tls", "Ptr", "IoError",
    "JsonError", "Add", "Sub", "Copy", "Clone", "Eq", "Show",
}

TOKEN_RE = re.compile(
    r'(?P<cm>//[^\n]*)'
    r'|(?P<str>"(?:\\.|[^"\\])*")'
    r'|(?P<attr>@[A-Za-z_][A-Za-z0-9_]*)'
    r'|(?P<num>\b(?:0x[0-9a-fA-F_]+|[0-9][0-9_]*(?:\.[0-9_]+)?(?:u8|u16|u32|u64|i8|i16|i32|i64|usize|isize|f32|f64)?)\b)'
    r'|(?P<id>\b[A-Za-z_][A-Za-z0-9_]*\b)'
)


def highlight_stone(src: str) -> str:
    out: list[str] = []
    pos = 0
    for m in TOKEN_RE.finditer(src):
        if m.start() > pos:
            out.append(html.escape(src[pos:m.start()]))
        kind = m.lastgroup
        tok = m.group(0)
        esc = html.escape(tok)
        if kind == "cm":
            out.append(f'<span class="cm">{esc}</span>')
        elif kind == "str":
            out.append(f'<span class="str">{esc}</span>')
        elif kind == "attr":
            out.append(f'<span class="kw">{esc}</span>')
        elif kind == "num":
            out.append(f'<span class="num">{esc}</span>')
        elif kind == "id":
            if tok in KEYWORDS:
                out.append(f'<span class="kw">{esc}</span>')
            elif tok in TYPES or (tok[0].isupper() and any(c.islower() for c in tok)):
                out.append(f'<span class="ty">{esc}</span>')
            else:
                out.append(esc)
        pos = m.end()
    if pos < len(src):
        out.append(html.escape(src[pos:]))
    return "".join(out)


EXAMPLES_META = [
    ("ex-01", "01_hello_and_basics.stone", "01. Hello World, Types & Loops",
     "Variables (<code>let</code> / <code>let mut</code>), constants, primitive types, <code>\"${x}\"</code> string interpolation, <code>if</code> expressions, <code>for ..=</code>, <code>while</code>, and inline <code>test</code> blocks.",
     "stone run examples/01_hello_and_basics.stone && stone test examples/01_hello_and_basics.stone"),
    ("ex-02", "02_structs_enums_match.stone", "02. Structs, Enums, match & Operators",
     "Structs with <code>@derive(Copy, Clone, Eq, Show)</code>, dot-syntax constructors (<code>Vec2.new</code>), explicit <code>mut</code> at call sites, <code>Add</code>/<code>Sub</code> operator overloading, enums, exhaustive <code>match</code>, and tuples.",
     "stone run examples/02_structs_enums_match.stone && stone test examples/02_structs_enums_match.stone"),
    ("ex-03", "03_collections_vec_map.stone", "03. Vec, Map, Bytes & Option",
     "Dynamic <code>Vec&lt;T&gt;</code>, hash tables via <code>Map&lt;K, V&gt;</code>, byte buffers (<code>Bytes</code>), <code>Option&lt;T&gt;</code> with <code>let .Some(v) = ... else</code>, and <code>must_use</code> safety.",
     "stone run examples/03_collections_vec_map.stone && stone test examples/03_collections_vec_map.stone"),
    ("ex-04", "04_errors_and_results.stone", "04. Typed Errors (fails, try/catch, ??)",
     "Declarative <code>fails { E }</code> signatures, <code>fail</code>, structured <code>try</code>/<code>catch</code>, fallback <code>??</code>, and explicit <code>Result&lt;T, E&gt;</code> matching.",
     "stone run examples/04_errors_and_results.stone && stone test examples/04_errors_and_results.stone"),
    ("ex-05", "05_files_and_cli.stone", "05. Files, Env & In-Memory MemFs",
     "Reading and writing files (<code>Fs</code>), reading environment variables (<code>Env.var</code>), and testing file I/O with zero real disk writes using lexical <code>entrust { MemFs }</code>.",
     "stone run examples/05_files_and_cli.stone && stone test examples/05_files_and_cli.stone"),
    ("ex-06", "06_json_parsing.stone", "06. JSON Decoding & Encoding",
     "RFC 8259 JSON parsing and serialization with <code>Json.decode</code> / <code>Json.encode</code>, strict error handling, and exact 64-bit integer preservation.",
     "stone run examples/06_json_parsing.stone && stone test examples/06_json_parsing.stone"),
    ("ex-07", "07_http_routing.stone", "07. Pure HTTP/1.1 Parsing & Routing",
     "Zero-dependency <code>@sanctuary</code> HTTP request parsing, route dispatch, and wire response formatting (see <code>pkg/http/http.stone</code> for full client/server + PQ-TLS 1.3).",
     "stone run examples/07_http_routing.stone && stone test examples/07_http_routing.stone"),
    ("ex-08", "08_proofs_and_sanctuary.stone", "08. Static Proofs, ensures & Overflow",
     "<code>@sanctuary</code> compile-time purity, <code>Demonstratio</code> <code>requires</code> proof elision, runtime-enforced <code>ensures</code> postconditions, and debug checked overflow vs <code>.wrapping_*</code>.",
     "stone check --prove examples/08_proofs_and_sanctuary.stone && stone test examples/08_proofs_and_sanctuary.stone"),
    ("ex-09", "09_offices_and_mocking.stone", "09. Capability Offices & Zero-Mock Testing",
     "Define custom <code>office</code> interfaces, swap implementations lexically with <code>steward</code> and <code>entrust</code>, and combine with <code>MemFs</code> + <code>FixedClock</code> for deterministic tests.",
     "stone run examples/09_offices_and_mocking.stone && stone test examples/09_offices_and_mocking.stone"),
    ("ex-10", "10_algebraic_effects.stone", "10. Resumable Algebraic Effects",
     "Algebraic effect handlers (<code>effect</code> / <code>perform</code> / <code>handle ... with</code>) supporting 0-shot aborts, 1-shot dependency injection, and multi-shot backtracking.",
     "stone run examples/10_algebraic_effects.stone && stone test examples/10_algebraic_effects.stone"),
    ("ex-11", "11_model_checking_verify.stone", "11. Built-In BFS Model Checking (verify)",
     "Exhaustively verify finite-state safety invariants right inside the compiler using <code>verify</code> blocks — zero external model checker required.",
     "stone verify examples/11_model_checking_verify.stone"),
    ("ex-12", "12_concurrency_and_ffi.stone", "12. Parallelism & Unsafe C FFI",
     "Multi-threaded <code>Parallel.reduce_i64</code> (which inherits scoped stewards) alongside direct <code>extern \"C\"</code> FFI explicitly gated by the <code>Unsafe</code> capability office.",
     "stone run examples/12_concurrency_and_ffi.stone && stone test examples/12_concurrency_and_ffi.stone"),
]


def main() -> None:
    toc_items = [
        '<li><a href="#syntax">Syntax Quick Reference</a></li>',
        '<li><a href="#gotchas">Coming from Rust / Go / TS</a></li>',
        '<li><a href="#cli">CLI Commands</a></li>',
    ]
    mob_items = list(toc_items)
    sections_html: list[str] = []

    for sec_id, fname, title, desc, cmd in EXAMPLES_META:
        toc_items.append(f'<li><a href="#{sec_id}">{html.escape(title)}</a></li>')
        mob_items.append(f'<li><a href="#{sec_id}">{html.escape(title)}</a></li>')
        src = (EXAMPLES_DIR / fname).read_text(encoding="utf-8").rstrip() + "\n"
        highlighted = highlight_stone(src)
        gh_url = f"https://github.com/new-stone-age/stone/blob/main/examples/{fname}"
        sections_html.append(f"""
      <section id="{sec_id}">
        <h2>{html.escape(title)}</h2>
        <p>{desc}</p>
        <div class="code-box">
          <div class="code-head">
            <span><a href="{gh_url}" target="_blank" rel="noopener noreferrer">examples/{fname}</a></span>
            <button type="button" class="copy-btn">Copy</button>
          </div>
          <pre data-copy="{html.escape(src, quote=True)}">{highlighted}</pre>
        </div>
        <div class="code-box cmd-box">
          <div class="code-head">
            <span>Run &amp; verify locally</span>
            <button type="button" class="copy-btn">Copy</button>
          </div>
          <pre>{html.escape(cmd)}</pre>
        </div>
      </section>""")

    page = f"""<!DOCTYPE html>
<html lang="en" data-theme="obsidian">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Syntax &amp; Examples — Stone 0.2.0 | Welcome to the New Stone Age.</title>
  <meta name="description" content="Complete Stone 0.2.0 syntax quick reference and 12 verified, runnable Stone by Example programs covering types, structs, enums, collections, files, JSON, HTTP, proofs, offices, algebraic effects, model checking, parallelism, and C FFI.">
  <meta name="theme-color" content="#080809">
  <link rel="canonical" href="https://new-stone-age.github.io/stone/examples.html">
  <meta property="og:type" content="article">
  <meta property="og:url" content="https://new-stone-age.github.io/stone/examples.html">
  <meta property="og:site_name" content="Stone">
  <meta property="og:title" content="Stone 0.2.0 Syntax &amp; Examples">
  <meta property="og:description" content="Complete Stone 0.2.0 syntax reference plus 12 verified runnable programs — from Hello World and JSON to static proofs, multi-shot effects, BFS model checking, and C FFI.">
  <meta property="og:image" content="https://new-stone-age.github.io/stone/promo/media-kit/stone_og_card_1200x630.png?v=2">
  <meta property="og:image:width" content="1200">
  <meta property="og:image:height" content="630">
  <meta name="twitter:card" content="summary_large_image">
  <meta name="twitter:title" content="Stone 0.2.0 Syntax &amp; Examples">
  <meta name="twitter:description" content="Complete Stone 0.2.0 syntax reference plus 12 verified runnable programs.">
  <meta name="twitter:image" content="https://new-stone-age.github.io/stone/promo/media-kit/stone_og_card_1200x630.png?v=2">
  <link rel="icon" type="image/svg+xml" href="data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64'%3E%3Crect width='64' height='64' rx='8' fill='%23080809'/%3E%3Cpolygon points='17,11 47,11 42,53 22,53' fill='%23f4f4f6'/%3E%3Cpolygon points='25,29 32,20 39,29 32,38' fill='%23002fa7'/%3E%3C/svg%3E">
  <link rel="alternate" href="./llms.txt" type="text/plain" title="Stone LLM Reference">
  <link rel="alternate" href="./llms-full.txt" type="text/plain" title="Stone Complete LLM Handbook">
  <script>
    try {{
      if (localStorage.getItem("stone-theme-v2") === "chalk") document.documentElement.dataset.theme = "chalk";
    }} catch (e) {{}}
  </script>
  <style>
    :root,
    [data-theme="obsidian"] {{
      color-scheme: dark;
      --outline: color-mix(in srgb, #8f8f96 52%, #080809);
      --bg: #080809;
      --bg-1: #0e0e10;
      --bg-2: color-mix(in srgb, var(--bg-1) 55%, var(--rule));
      --rule: #242428;
      --rule-dim: var(--bg-2);
      --ink-strong: #f4f4f6;
      --ink: #d6d6dc;
      --ink-2: #8f8f96;
      --blue: #002fa7;
      --blue-mid: #1344d8;
      --blue-hi: #5b84ff;
      --blue-soft: rgba(0, 47, 167, 0.24);
      --stamp-ink: #f4f4f6;
      --kw: #5b84ff;
      --ty: #f4f4f6;
      --fn: #f4f4f6;
      --str: #c2d4ff;
      --cm: #8f8f96;
      --num: #f4f4f6;
      --mono: "JetBrains Mono", "IBM Plex Mono", "Fira Code", ui-monospace, "SF Mono", Menlo, Consolas, monospace;
      --sans: "Helvetica Neue", Helvetica, Arial, system-ui, sans-serif;
      --gutter: clamp(18px, 4vw, 48px);
      --page: 1180px;
    }}
    [data-theme="chalk"] {{
      color-scheme: light;
      --outline: color-mix(in srgb, #0a0a0c 32%, #f8f8f9);
      --bg: #f8f8f9;
      --bg-1: #efefef;
      --bg-2: color-mix(in srgb, var(--bg-1) 64%, var(--rule));
      --rule: #d4d4d8;
      --rule-dim: var(--bg-2);
      --ink-strong: #0a0a0c;
      --ink: color-mix(in srgb, var(--ink-strong) 91%, var(--bg));
      --ink-2: color-mix(in srgb, var(--ink-strong) 68%, var(--bg));
      --blue: #002fa7;
      --blue-mid: #1344d8;
      --blue-hi: #002fa7;
      --blue-soft: rgba(0, 47, 167, 0.11);
      --stamp-ink: #f4f4f6;
      --kw: #002fa7;
      --ty: #0a0a0c;
      --fn: #0a0a0c;
      --str: #002fa7;
      --cm: var(--ink-2);
      --num: #0a0a0c;
    }}
    *, *::before, *::after {{ box-sizing: border-box; }}
    html {{ scroll-behavior: smooth; font-size: 15px; -webkit-text-size-adjust: 100%; }}
    ::selection {{ background: var(--blue); color: var(--stamp-ink); }}
    button, a {{ -webkit-tap-highlight-color: transparent; touch-action: manipulation; }}
    body {{
      margin: 0; background: var(--bg); color: var(--ink); font-family: var(--sans);
      line-height: 1.65; -webkit-font-smoothing: antialiased; font-variant-numeric: tabular-nums;
      overflow-x: hidden; transition: background 0.18s ease, color 0.18s ease;
    }}
    .read-progress {{
      position: fixed; top: 0; left: 0; height: 2px; width: 0; background: var(--blue-mid);
      z-index: 120; pointer-events: none; transition: width 0.06s linear;
    }}
    .skip-link {{
      position: absolute; left: -9999px; top: 12px; background: var(--blue); color: var(--stamp-ink);
      padding: 6px 12px; font-weight: 700; z-index: 200; text-decoration: none;
    }}
    .skip-link:focus {{ left: 16px; }}
    a {{
      color: var(--ink-strong); text-decoration: underline; text-decoration-color: var(--rule);
      text-decoration-thickness: 1px; text-underline-offset: 4px;
      transition: color 0.14s ease, text-decoration-color 0.14s ease;
    }}
    a:hover {{ color: var(--blue-hi); text-decoration-color: var(--blue-hi); }}
    :focus-visible {{ outline: 2px solid var(--blue-hi); outline-offset: 3px; }}
    code, pre {{ font-family: var(--mono); }}
    .sheet {{ max-width: calc(var(--page) + 2 * var(--gutter)); margin: 0 auto; padding-inline: var(--gutter); width: 100%; }}
    .narrow {{ display: none; }}
    .moon, [data-theme="chalk"] .sun {{ display: none !important; }}
    [data-theme="chalk"] .moon {{ display: block !important; }}
    .corner, .preferences, .corner a, .corner button {{ display: flex; align-items: center; }}
    .corner {{ gap: clamp(16px, 2.2vw, 32px); min-height: 72px; font: 500 14px/1.3 var(--sans); position: relative; }}
    .corner::after {{ content: ""; position: absolute; inset: auto var(--gutter) 0; border-bottom: 1px solid var(--rule); }}
    .corner a, .corner button {{
      background: none; border: 0; color: var(--ink); cursor: pointer; gap: 6px; min-height: 40px;
      padding: 0; text-decoration: none; font: inherit; white-space: nowrap; justify-content: center;
      transition: color 0.16s;
    }}
    .corner a:hover, .corner button:hover {{ color: var(--blue-hi); }}
    .corner a[aria-current="page"] {{ color: var(--blue-hi); }}
    .corner .brand {{ margin-right: auto; font-size: 22px; font-weight: 700; letter-spacing: -0.05em; gap: 9px; color: var(--ink-strong); }}
    .preferences {{ position: relative; gap: 18px; padding-left: clamp(18px, 2.2vw, 32px); }}
    .preferences::before {{ content: ""; position: absolute; left: 0; height: 18px; border-left: 1px solid var(--rule); }}
    .preferences button {{ font-size: 13px; }}
    .layout {{
      max-width: calc(var(--page) + 2 * var(--gutter)); margin: 0 auto;
      padding: clamp(34px, 4.5vw, 56px) var(--gutter) 84px;
      display: grid; grid-template-columns: 270px minmax(0, 1fr);
      gap: 32px clamp(28px, 4.2vw, 60px); align-items: start;
    }}
    .toc {{
      position: sticky; top: 24px; max-height: calc(100vh - 48px); overflow-y: auto;
      font-size: 13px; border-right: 1px solid var(--rule); padding-right: 20px;
    }}
    .toc-title {{ font: 600 11px/1 var(--mono); letter-spacing: 0.08em; text-transform: uppercase; color: var(--blue-hi); margin-bottom: 14px; }}
    .toc ul {{ list-style: none; margin: 0; padding: 0; display: flex; flex-direction: column; gap: 2px; }}
    .toc li a {{
      display: block; color: var(--ink-2); text-decoration: none; padding: 4px 0 4px 12px;
      border-left: 2px solid transparent; line-height: 1.38; font-size: 12.8px;
      transition: color 0.14s ease, border-color 0.14s ease;
    }}
    .toc li a:hover {{ color: var(--ink-strong); border-left-color: var(--rule); }}
    .toc li a.active {{ color: var(--ink-strong); border-left-color: var(--blue-mid); font-weight: 600; }}
    .toc-meta {{ margin-top: 18px; padding-top: 12px; border-top: 1px solid var(--rule-dim); font: 12px/1.6 var(--mono); color: var(--ink-2); }}
    .toc-mobile {{ display: none; margin-bottom: 24px; border: 1px solid var(--rule); background: var(--bg-1); }}
    .toc-mobile summary {{
      list-style: none; padding: 11px 14px; font-size: 13.5px; font-weight: 600; color: var(--ink-strong);
      cursor: pointer; display: flex; align-items: center; justify-content: space-between;
    }}
    .toc-mobile summary::-webkit-details-marker {{ display: none; }}
    .toc-mobile summary::after {{ content: "+"; color: var(--blue-hi); font-family: var(--mono); font-weight: 700; }}
    .toc-mobile[open] summary::after {{ content: "−"; }}
    .toc-mobile ul {{
      list-style: none; margin: 0; padding: 10px 14px 14px; border-top: 1px solid var(--rule-dim);
      display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 7px 14px; font-size: 13px;
    }}
    .toc-mobile a {{ color: var(--ink-2); text-decoration: none; }}
    .toc-mobile a:hover {{ color: var(--blue-hi); }}
    .content {{ min-width: 0; max-width: 840px; }}
    .eyebrow {{ font: 600 12px/1.2 var(--mono); text-transform: uppercase; letter-spacing: 0.1em; color: var(--blue-hi); margin-bottom: 12px; }}
    h1 {{ margin: 0 0 14px; font-size: clamp(28px, 4vw, 42px); font-weight: 700; letter-spacing: -0.03em; color: var(--ink-strong); line-height: 1.1; }}
    .lead {{ color: var(--ink-2); margin: 0 0 22px; font-size: 16px; line-height: 1.6; }}
    .quick-pills {{ display: flex; flex-wrap: wrap; gap: 10px; margin: 0 0 34px; }}
    .pill-link {{
      display: inline-flex; align-items: center; gap: 6px; font: 500 13.5px/1.2 var(--sans);
      min-height: 40px; padding: 0 16px; border: 1px solid var(--outline); background: var(--bg-1);
      color: var(--ink-strong); text-decoration: none; transition: border-color 0.14s ease, background 0.14s ease;
    }}
    .pill-link:hover {{ border-color: var(--blue-hi); color: var(--ink-strong); }}
    .pill-link.primary {{ background: var(--blue); border-color: var(--blue); color: var(--stamp-ink); font-weight: 600; }}
    .pill-link.primary:hover {{ background: var(--blue-mid); border-color: var(--blue-mid); color: var(--stamp-ink); }}
    section {{ padding: 34px 0; border-top: 1px solid var(--rule); scroll-margin-top: 24px; }}
    h2 {{ margin: 0 0 12px; font-size: clamp(20px, 2.3vw, 24px); font-weight: 700; color: var(--ink-strong); letter-spacing: -0.025em; line-height: 1.2; }}
    h3 {{ margin: 22px 0 8px; font: 600 12px/1.3 var(--mono); color: var(--blue-hi); text-transform: uppercase; letter-spacing: 0.08em; }}
    p {{ margin: 0 0 14px; font-size: 15px; color: var(--ink); }}
    p code, li code, td code, h2 code {{
      background: var(--bg-1); border: 1px solid var(--rule); padding: 1px 6px;
      font-size: 0.88em; color: var(--ink-strong); word-break: break-word;
    }}
    .code-box {{ border: 1px solid var(--rule); background: var(--bg-1); margin: 14px 0 16px; overflow: hidden; }}
    .cmd-box {{ margin-top: 0; }}
    .code-head {{
      display: flex; align-items: center; justify-content: space-between; gap: 12px;
      padding: 8px 14px; border-bottom: 1px solid var(--rule); background: var(--bg);
      font: 12px/1.3 var(--mono); color: var(--ink-2);
    }}
    .code-head a {{ color: var(--ink-2); text-decoration: none; }}
    .code-head a:hover {{ color: var(--blue-hi); text-decoration: underline; }}
    .copy-btn {{
      appearance: none; background: none; border: 1px solid var(--outline); color: var(--ink);
      font: 500 12px/1 var(--sans); min-height: 28px; padding: 0 10px; cursor: pointer; flex-shrink: 0;
      transition: border-color 0.14s ease, color 0.14s ease, background 0.14s ease;
    }}
    .copy-btn:hover {{ border-color: var(--blue-hi); color: var(--ink-strong); }}
    .copy-btn.copied {{ border-color: var(--blue); background: var(--blue); color: var(--stamp-ink); }}
    .code-box pre {{ margin: 0; padding: 15px 16px; font-size: 12.8px; line-height: 1.62; overflow-x: auto; color: var(--ink); }}
    .kw {{ color: var(--kw); font-weight: 600; }}
    .ty {{ color: var(--ty); font-weight: 600; }}
    .str {{ color: var(--str); }}
    .cm {{ color: var(--cm); font-style: italic; }}
    .num {{ color: var(--num); }}
    .table-wrap {{ width: 100%; overflow-x: auto; -webkit-overflow-scrolling: touch; border: 1px solid var(--rule); margin: 16px 0; }}
    table {{ width: 100%; border-collapse: collapse; font-size: 13.5px; min-width: 540px; }}
    th, td {{ padding: 10px 13px; text-align: left; border-bottom: 1px solid var(--rule-dim); vertical-align: top; }}
    th {{
      background: var(--bg-1); color: var(--ink-2); font: 600 11px/1.2 var(--mono);
      text-transform: uppercase; letter-spacing: 0.08em; border-bottom-color: var(--rule);
    }}
    tr:last-child td {{ border-bottom: 0; }}
    footer {{
      border-top: 1px solid var(--rule); margin-top: 36px; padding-top: 24px; font-size: 13px;
      color: var(--ink-2); display: flex; flex-wrap: wrap; justify-content: space-between; gap: 12px;
    }}
    @media (max-width: 860px) {{ .layout {{ grid-template-columns: 1fr; padding-top: 24px; }} .toc {{ display: none; }} .toc-mobile {{ display: block; }} }}
    @media (max-width: 680px) {{
      .wide, .corner .wide {{ display: none; }} .narrow {{ display: inline; }}
      .corner {{ gap: 14px; min-height: 60px; font-size: 13px; }} .corner .brand {{ font-size: 19px; }}
      .preferences {{ padding-left: 12px; gap: 10px; }}
    }}
    @media (max-width: 520px) {{ .toc-mobile ul {{ grid-template-columns: 1fr; }} }}
    @media (prefers-reduced-motion: reduce) {{ *, *::before, *::after {{ scroll-behavior: auto !important; transition: none !important; }} }}
  </style>
</head>
<body>
  <div class="read-progress" id="readProgress" aria-hidden="true"></div>
  <a class="skip-link" href="#main">Skip to content</a>

  <nav class="corner sheet" aria-label="Site controls">
    <a class="brand" href="./index.html" aria-label="Stone home">
      <svg viewBox="0 0 22 32" width="22" height="32" aria-hidden="true">
        <path fill="currentColor" d="M1 2 17 0l-2 32-10-1z"></path>
        <path fill="var(--ink-2)" d="M17 0l4 3-3 27-3 2z"></path>
        <path fill="var(--blue)" d="m10 7 4 6-4 6-4-6z"></path>
        <path fill="var(--bg)" d="M9 22h2v6H9z"></path>
      </svg>
      <span>Stone</span>
    </a>
    <a href="./getting-started.html"><span class="wide">Getting started</span><span class="narrow">Guide</span></a>
    <a href="./examples.html" aria-current="page">Examples</a>
    <a href="./charter.html" class="wide">Charter</a>
    <a href="./llms.txt">llms.txt</a>
    <a href="https://github.com/new-stone-age/stone" target="_blank" rel="noopener noreferrer">GitHub
      <svg viewBox="0 0 16 16" width="14" height="14" fill="none" stroke="currentColor" stroke-width="1.5" aria-hidden="true"><path d="M3 13 13 3M4 3h9v9"></path></svg>
    </a>
    <div class="preferences">
      <button type="button" id="themeBtn" aria-label="Switch theme" title="Switch theme (T)">
        <svg viewBox="0 0 20 20" width="18" height="18" fill="none" stroke="currentColor" stroke-width="1.4" stroke-linecap="round" aria-hidden="true">
          <g class="sun"><circle cx="10" cy="10" r="4"></circle><path d="M10 1v2m0 14v2M1 10h2m14 0h2M3.6 3.6 5 5m10 10 1.4 1.4M3.6 16.4 5 15M15 5l1.4-1.4"></path></g>
          <path class="moon" d="M17.5 12A7.8 7.8 0 0 1 8 2.5a7.8 7.8 0 1 0 9.5 9.5Z"></path>
        </svg>
        <span id="themeLbl" class="wide">Light</span>
      </button>
    </div>
  </nav>

  <div class="layout">
    <aside class="toc" aria-label="Reference sections">
      <div class="toc-title">Syntax &amp; Examples</div>
      <ul id="tocList">
        {"".join(toc_items)}
      </ul>
      <div class="toc-meta">
        12/12 verified by CI<br>
        MIT OR Apache-2.0<br>
        Press <code>T</code> to switch theme
      </div>
    </aside>

    <main class="content" id="main">
      <details class="toc-mobile">
        <summary>Jump to reference or example</summary>
        <ul>
          {"".join(mob_items)}
        </ul>
      </details>

      <div class="eyebrow">Stone 0.2.0 &middot; Syntax &amp; Cookbook</div>
      <h1>Stone by Example</h1>
      <p class="lead">Complete syntax cheat sheet plus 12 self-contained, CI-verified programs in <a href="https://github.com/new-stone-age/stone/tree/main/examples" target="_blank" rel="noopener noreferrer"><code>examples/</code></a> &mdash; from basic variables and JSON to static proofs, multi-shot effects, BFS model checking, parallelism, and C FFI.</p>

      <div class="quick-pills">
        <a class="pill-link primary" href="./getting-started.html">Install &amp; Getting Started</a>
        <a class="pill-link" href="https://github.com/new-stone-age/stone/blob/main/docs/LANGUAGE_SPEC.md" target="_blank" rel="noopener noreferrer">Full Language Spec</a>
        <a class="pill-link" href="./SKILL.md">Agent SKILL.md</a>
        <a class="pill-link" href="./llms-full.txt">llms-full.txt</a>
      </div>

      <section id="syntax">
        <h2>Syntax Quick Reference</h2>
        <p>Stone uses newline-terminated statements (semicolons optional), dot-separated paths (<code>Vec.new()</code>, <code>Shape.Circle(r)</code>), and zero lifetime annotations.</p>
        <div class="table-wrap">
          <table>
            <thead>
              <tr><th>Category</th><th>Syntax in Stone 0.2.0</th><th>Notes</th></tr>
            </thead>
            <tbody>
              <tr><td><strong>Bindings</strong></td><td><code>let x: i64 = 10</code> / <code>let mut y = 0</code> / <code>pub const K: i64 = 42</code></td><td>Immutable by default; type annotations optional when inferred.</td></tr>
              <tr><td><strong>Primitives</strong></td><td><code>i8..i64</code>, <code>u8..u64</code>, <code>isize</code>, <code>usize</code>, <code>f32</code>, <code>f64</code>, <code>bool</code>, <code>char</code>, <code>str</code>, <code>ptr</code></td><td>Signed <code>i*</code> checks overflow at <code>-O0</code> (0% overhead in <code>--release</code>; <code>u*</code> and <code>.wrapping_*</code> wrap).</td></tr>
              <tr><td><strong>Collections</strong></td><td><code>Vec&lt;T&gt;</code>, <code>Map&lt;K, V&gt;</code>, <code>Set&lt;T&gt;</code>, <code>Bytes</code>, <code>Option&lt;T&gt;</code>, <code>Result&lt;T, E&gt;</code>, <code>(A, B)</code></td><td><code>Option</code> and <code>Result</code> are <code>must_use</code> (bind <code>let _ = ...</code> to discard).</td></tr>
              <tr><td><strong>Strings</strong></td><td><code>"Hello, ${{name}}!"</code> &middot; <code>\"\"\"multiline\"\"\"</code></td><td>Inline interpolation with <code>${{expr}}</code>; UTF-8 validated.</td></tr>
              <tr><td><strong>Functions &amp; Ownership</strong></td><td><code>pub fn f(x: view str, mut p: Point) -&gt; i64</code></td><td>Borrow with <code>view T</code> (no lifetimes); pass <code>mut p</code> at call sites.</td></tr>
              <tr><td><strong>Control Flow</strong></td><td><code>if / else</code>, <code>match x {{ ... }}</code>, <code>let .Some(v) = x else {{ ... }}</code>, <code>while</code>, <code>for i in 0..n</code>, <code>0..=n</code></td><td><code>if</code> and <code>match</code> are expressions; <code>match</code> is exhaustive.</td></tr>
              <tr><td><strong>Typed Errors</strong></td><td><code>-&gt; T fails {{ E }}</code>, <code>fail E {{ ... }}</code>, <code>try {{ ... }} catch {{ ... }}</code>, <code>expr ?? default</code></td><td>Checked statically alongside <code>Result&lt;T, E&gt;</code>.</td></tr>
              <tr><td><strong>Capabilities</strong></td><td><code>office</code>, <code>steward</code>, <code>needs {{ Fs, Clock }}</code>, <code>entrust {{ Host }}</code>, <code>entrust {{ Unsafe }}</code></td><td><code>Unsafe</code> gates <code>extern "C"</code> &amp; raw <code>Ptr.*</code>; forbidden in <code>@sanctuary</code>.</td></tr>
              <tr><td><strong>Effects</strong></td><td><code>effect E {{ fn op() -&gt; T }}</code>, <code>perform E.op()</code>, <code>handle {{ ... }} with {{ ... }}</code></td><td>Supports 0-shot abort, 1-shot injection, and multi-shot <code>resume(...)</code>.</td></tr>
              <tr><td><strong>Proofs &amp; Verify</strong></td><td><code>@sanctuary</code>, <code>requires {{ ... }}</code>, <code>ensures {{ r =&gt; ... }}</code>, <code>verify "name" {{ ... }}</code></td><td><code>Demonstratio</code> elides proven checks; <code>stone verify</code> runs BFS model checking.</td></tr>
            </tbody>
          </table>
        </div>
      </section>

      <section id="gotchas">
        <h2>Coming from Rust, Go, or TypeScript</h2>
        <div class="table-wrap">
          <table>
            <thead>
              <tr><th>Habit from Rust / Go / TS</th><th>Write this in Stone 0.2.0</th></tr>
            </thead>
            <tbody>
              <tr><td><code>Vec::new()</code>, <code>Shape::Circle(r)</code></td><td>Use <code>.</code> everywhere: <code>Vec.new()</code>, <code>Map.new()</code>, <code>Shape.Circle(r)</code></td></tr>
              <tr><td><code>fn f(x: &amp;mut Point)</code> called as <code>f(&amp;mut p)</code></td><td><code>fn f(mut x: Point)</code> called as <code>f(mut p)</code></td></tr>
              <tr><td><code>fn longer&lt;'a&gt;(x: &amp;'a str) -&gt; &amp;'a str</code></td><td><code>fn longer(x: view str) -&gt; view str</code> (zero lifetime annotations)</td></tr>
              <tr><td><code>println!("x = {{}}", x)</code></td><td><code>Stdio.println("x = ${{x}}")</code> inside <code>entrust {{ Host }}</code></td></tr>
              <tr><td>Ambient disk/clock/C calls</td><td>Declare <code>needs {{ Fs, Clock }}</code> or <code>needs {{ Unsafe }}</code> (or lexical <code>entrust</code>)</td></tr>
              <tr><td><code>#[test] fn foo()</code></td><td><code>test "description" {{ assert cond }}</code></td></tr>
              <tr><td><code>fn main()</code> returning <code>()</code></td><td><code>pub fn main() -&gt; u8 {{ ... 0u8 }}</code> (or <code>-&gt; i64</code>)</td></tr>
            </tbody>
          </table>
        </div>
      </section>

      <section id="cli">
        <h2>Essential CLI Commands</h2>
        <div class="code-box">
          <div class="code-head">
            <span>Core developer workflow</span>
            <button type="button" class="copy-btn">Copy</button>
          </div>
          <pre>stone run examples/01_hello_and_basics.stone        # compile &amp; run (-O0, overflow checks ON)
stone test examples/01_hello_and_basics.stone       # run all `test "..."` blocks
stone check --prove examples/08_proofs_and_sanctuary.stone  # type-check + Demonstratio report
stone verify examples/11_model_checking_verify.stone        # exhaustive BFS model checker
stone build --release app.stone -o app              # native -O3 executable
stone build --release --emit wasm kernel.stone -o kernel.wasm
stone test --asan file.stone                        # AddressSanitizer + LeakSanitizer (--tsan / --ubsan)
stone fmt file.stone &amp;&amp; stone lint file.stone       # format &amp; lint</pre>
        </div>
      </section>

      {"".join(sections_html)}

      <footer>
        <span>Stone 0.2.0 &middot; Dual-licensed under <a href="https://github.com/new-stone-age/stone/blob/main/LICENSE-MIT" target="_blank" rel="noopener noreferrer">MIT</a> OR <a href="https://github.com/new-stone-age/stone/blob/main/LICENSE-APACHE" target="_blank" rel="noopener noreferrer">Apache-2.0</a></span>
        <span><a href="./index.html">Home</a> &middot; <a href="./getting-started.html">Getting Started</a> &middot; <a href="./charter.html">Charter</a> &middot; <a href="https://github.com/new-stone-age/stone" target="_blank" rel="noopener noreferrer">GitHub</a></span>
      </footer>
    </main>
  </div>

  <script>
    (function () {{
      var root = document.documentElement;
      var btn = document.getElementById("themeBtn");
      var lbl = document.getElementById("themeLbl");
      var prog = document.getElementById("readProgress");
      function apply(theme) {{
        var norm = theme === "chalk" ? "chalk" : "obsidian";
        root.setAttribute("data-theme", norm);
        if (lbl) lbl.textContent = norm === "chalk" ? "Dark" : "Light";
        try {{ localStorage.setItem("stone-theme-v2", norm); }} catch (e) {{}}
      }}
      apply(root.getAttribute("data-theme") === "chalk" ? "chalk" : "obsidian");
      btn.addEventListener("click", function () {{
        apply(root.getAttribute("data-theme") === "chalk" ? "obsidian" : "chalk");
      }});
      document.addEventListener("keydown", function (ev) {{
        var tag = (ev.target && ev.target.tagName) ? ev.target.tagName.toLowerCase() : "";
        if (tag === "input" || tag === "textarea" || ev.metaKey || ev.ctrlKey || ev.altKey) return;
        if (ev.key === "t" || ev.key === "T") {{
          apply(root.getAttribute("data-theme") === "chalk" ? "obsidian" : "chalk");
        }}
      }});
      function updateProgress() {{
        var docH = document.documentElement.scrollHeight - window.innerHeight;
        var pct = docH > 0 ? Math.min(100, Math.max(0, (window.scrollY / docH) * 100)) : 0;
        if (prog) prog.style.width = pct.toFixed(2) + "%";
      }}
      window.addEventListener("scroll", updateProgress, {{ passive: true }});
      window.addEventListener("resize", updateProgress, {{ passive: true }});
      updateProgress();

      var tocLinks = Array.prototype.slice.call(document.querySelectorAll("#tocList a"));
      var sections = tocLinks.map(function (a) {{ return document.querySelector(a.getAttribute("href")); }}).filter(Boolean);
      if (sections.length) {{
        var setActive = function (id) {{
          tocLinks.forEach(function (a) {{ a.classList.toggle("active", a.getAttribute("href") === "#" + id); }});
        }};
        setActive(sections[0].id);
        if ("IntersectionObserver" in window) {{
          var obs = new IntersectionObserver(function (entries) {{
            entries.forEach(function (ent) {{ if (ent.isIntersecting) setActive(ent.target.id); }});
          }}, {{ rootMargin: "-15% 0px -70% 0px", threshold: 0 }});
          sections.forEach(function (sec) {{ obs.observe(sec); }});
        }}
      }}
      var mobDrawer = document.querySelector(".toc-mobile");
      if (mobDrawer) {{
        mobDrawer.querySelectorAll("a").forEach(function (a) {{
          a.addEventListener("click", function () {{ mobDrawer.removeAttribute("open"); }});
        }});
      }}
      document.querySelectorAll(".code-box").forEach(function (box) {{
        var cbtn = box.querySelector(".copy-btn");
        var pre = box.querySelector("pre");
        if (!cbtn || !pre) return;
        cbtn.addEventListener("click", function () {{
          var raw = pre.getAttribute("data-copy") || pre.textContent;
          function done() {{
            cbtn.textContent = "Copied"; cbtn.classList.add("copied");
            setTimeout(function () {{ cbtn.textContent = "Copy"; cbtn.classList.remove("copied"); }}, 1500);
          }}
          if (navigator.clipboard && navigator.clipboard.writeText) {{
            navigator.clipboard.writeText(raw).then(done).catch(function () {{}});
          }}
        }});
      }});
    }})();
  </script>
</body>
</html>
"""
    OUT_HTML.write_text(page, encoding="utf-8")
    print(f"Wrote {OUT_HTML.relative_to(ROOT)} ({len(page)} chars, {len(EXAMPLES_META)} examples)")


if __name__ == "__main__":
    main()
