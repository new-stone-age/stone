#!/usr/bin/env python3
"""Zero-dependency stdio MCP server for Stone 0.2.0.

Exposes interactive Stone compiler, runner, tester, formal verifier, formatter,
and documentation lookup tools over MCP JSON-RPC 2.0 (supporting both newline-
delimited JSON and Content-Length framed stdio transport).

Usage:
    python3 tools/stone-mcp.py
"""

from __future__ import annotations

import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
ROOT_RESOLVED = ROOT.resolve()
SERVER_INFO = {"name": "stone-mcp", "version": "0.2.0"}
PROTOCOL_VERSION = "2024-11-05"
SUPPORTED_PROTOCOL_VERSIONS = frozenset({"2024-11-05", "2025-03-26", "2025-06-18"})
MAX_MSG_BYTES = 16 * 1024 * 1024
MAX_HEADER_LINES = 128
MAX_HEADER_LINE_BYTES = 64 * 1024

_SANDBOX_ROOT_SUPPORT_CACHE: dict[str, bool] = {}
_LSP_START_HEADER_RE = re.compile(rb"^(?:content-length|content-type)[ \t]*:", re.IGNORECASE)
_HEADER_LINE_RE = re.compile(rb"^[A-Za-z0-9_-]+[ \t]*:")
_HEX_DIGITS = frozenset("0123456789abcdefABCDEF")
_EXEC_DISABLED_MSG = (
    "Native execution disabled by default; start stone-mcp.py with --allow-exec or STONE_MCP_ALLOW_EXEC=1"
)


def _env_truthy(name: str) -> bool:
    return os.environ.get(name, "").strip().lower() in ("1", "true", "yes")


ALLOW_EXEC: bool = _env_truthy("STONE_MCP_ALLOW_EXEC")


class RpcProtocolError(Exception):
    def __init__(self, code: int, message: str, mode: str, fatal: bool = False) -> None:
        super().__init__(message)
        self.code = code
        self.message = message
        self.mode = mode
        self.fatal = fatal


def _to_text(data: str | bytes | None) -> str:
    if data is None:
        return ""
    if isinstance(data, bytes):
        return data.decode("utf-8", errors="replace")
    return str(data)


def _missing_binary_hint() -> str:
    if os.name == "nt":
        return (
            "stone compiler binary not found. Run "
            "'powershell -ExecutionPolicy Bypass -File bootstrap\\build-standalone.ps1' "
            "(or set STONE_BIN) first."
        )
    return (
        "stone compiler binary not found. Run 'sh bootstrap/build-standalone.sh' "
        "(or 'bootstrap\\build-standalone.ps1' on Windows, or set STONE_BIN) first."
    )


def find_stone_bin() -> str | None:
    env_bin = os.environ.get("STONE_BIN")
    if env_bin and Path(env_bin).is_file():
        return env_bin
    local = ROOT / "bootstrap" / "bin" / ("stone.exe" if os.name == "nt" else "stone")
    if local.is_file():
        return str(local)
    return shutil.which("stone")


def _stone_supports_sandbox_root(stone: str) -> bool:
    cached = _SANDBOX_ROOT_SUPPORT_CACHE.get(stone)
    if cached is not None:
        return cached
    supported = False
    td: Path | None = None
    try:
        td = Path(tempfile.mkdtemp(prefix="stone_mcp_sbprobe_"))
        ok_dir = td / "ok"
        other_dir = td / "other"
        ok_dir.mkdir()
        other_dir.mkdir()
        probe_file = ok_dir / "probe.stone"
        probe_file.write_text("pub fn _sb_probe() -> i64 { 0 }\n", encoding="utf-8")
        proc = subprocess.run(
            [
                stone,
                "check",
                "--no-cache",
                "--sandbox-root",
                str(other_dir.resolve()),
                str(probe_file.resolve()),
            ],
            cwd=str(ROOT),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            timeout=15,
        )
        combined = (proc.stdout + "\n" + proc.stderr).lower()
        supported = proc.returncode != 0 and "sandbox error" in combined
    except Exception:
        supported = False
    finally:
        cleanup_temp(td)
    _SANDBOX_ROOT_SUPPORT_CACHE[stone] = supported
    return supported


def _kill_process_tree(proc: subprocess.Popen[str]) -> None:
    if os.name != "nt":
        try:
            os.killpg(proc.pid, signal.SIGKILL)
            return
        except ProcessLookupError:
            return
        except PermissionError:
            pass
        except OSError:
            pass
    try:
        proc.kill()
    except OSError:
        pass


def run_stone(args: list[str], timeout: int = 30) -> dict[str, Any]:
    stone = find_stone_bin()
    if not stone:
        return {
            "ok": False,
            "error": _missing_binary_hint(),
        }
    popen_kwargs: dict[str, Any] = {
        "cwd": str(ROOT),
        "stdout": subprocess.PIPE,
        "stderr": subprocess.PIPE,
        "text": True,
        "encoding": "utf-8",
        "errors": "replace",
    }
    if os.name != "nt":
        popen_kwargs["start_new_session"] = True
    else:
        popen_kwargs["creationflags"] = getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)

    try:
        proc = subprocess.Popen([stone, *args], **popen_kwargs)
    except OSError as exc:
        return {
            "ok": False,
            "exit_code": -1,
            "error": f"Failed to start stone compiler: {exc}",
            "stdout": "",
            "stderr": "",
        }

    try:
        stdout, stderr = proc.communicate(timeout=timeout)
        return {
            "ok": proc.returncode == 0,
            "exit_code": proc.returncode,
            "stdout": _to_text(stdout),
            "stderr": _to_text(stderr),
        }
    except subprocess.TimeoutExpired as exc:
        _kill_process_tree(proc)
        rem_out = ""
        rem_err = ""
        try:
            r_out, r_err = proc.communicate(timeout=5)
            rem_out = _to_text(r_out)
            rem_err = _to_text(r_err)
        except Exception:
            try:
                proc.kill()
                proc.wait(timeout=2)
            except Exception:
                pass
        out_txt = _to_text(exc.stdout) or rem_out
        err_txt = _to_text(exc.stderr) or rem_err
        return {
            "ok": False,
            "exit_code": -1,
            "error": f"Command timed out after {timeout}s",
            "stdout": out_txt,
            "stderr": err_txt,
        }


def _scan_char_literal(src: str, start: int) -> int:
    """If src[start] begins a valid Stone char literal, return index after closing quote else -1."""
    n = len(src)
    j = start + 1
    if j >= n:
        return -1
    if src[j] == "\\":
        if j + 1 >= n:
            return -1
        nx = src[j + 1]
        if nx == "x":
            if j + 3 < n and src[j + 2] in _HEX_DIGITS and src[j + 3] in _HEX_DIGITS:
                j += 4
            else:
                return -1
        elif nx == "u" and j + 2 < n and src[j + 2] == "{":
            k = j + 3
            digits = 0
            while k < n and src[k] != "}" and src[k] in _HEX_DIGITS and digits < 6:
                digits += 1
                k += 1
            if k < n and src[k] == "}" and digits > 0:
                j = k + 1
            else:
                return -1
        else:
            j += 2
    elif src[j] in ("'", "\n", "\r"):
        return -1
    else:
        j += 1
    if j < n and src[j] == "'":
        return j + 1
    return -1


def _strip_stone_range(
    src: str,
    start: int,
    end: int,
    out: list[str],
    *,
    stop_at_rbrace: bool = False,
    depth: int = 0,
) -> int:
    if depth > 64:
        out.append(src[start:end])
        return end
    i = start
    brace_depth = 1 if stop_at_rbrace else 0
    while i < end:
        c = src[i]
        if c == "/" and i + 1 < end and src[i + 1] == "/":
            i += 2
            while i < end and src[i] != "\n":
                i += 1
            continue
        if c == "/" and i + 1 < end and src[i + 1] == "*":
            i += 2
            bdepth = 1
            had_nl = False
            while i < end and bdepth > 0:
                if src[i] == "/" and i + 1 < end and src[i + 1] == "*":
                    bdepth += 1
                    i += 2
                elif src[i] == "*" and i + 1 < end and src[i + 1] == "/":
                    bdepth -= 1
                    i += 2
                else:
                    if src[i] == "\n":
                        out.append("\n")
                        had_nl = True
                    i += 1
            if not had_nl:
                out.append(" ")
            continue
        if c == "'":
            end_c = _scan_char_literal(src, i)
            if end_c > 0 and end_c <= end:
                out.append(src[i:end_c])
                i = end_c
                continue
            out.append(c)
            i += 1
            continue
        if c == '"':
            if src[i : i + 3] == '"""' and i + 3 <= end:
                out.append('"""')
                i += 3
                while i < end:
                    if src[i] == "\\" and i + 1 < end:
                        out.append(src[i : i + 2])
                        i += 2
                    elif src[i : i + 3] == '"""' and i + 3 <= end:
                        out.append('"""')
                        i += 3
                        break
                    else:
                        out.append(src[i])
                        i += 1
                continue
            out.append('"')
            i += 1
            while i < end:
                if src[i] == "\\" and i + 1 < end:
                    out.append(src[i : i + 2])
                    i += 2
                elif src[i] == "$" and i + 1 < end and src[i + 1] == "{":
                    out.append("${")
                    i = _strip_stone_range(src, i + 2, end, out, stop_at_rbrace=True, depth=depth + 1)
                elif src[i] == '"':
                    out.append('"')
                    i += 1
                    break
                else:
                    out.append(src[i])
                    i += 1
            continue
        if stop_at_rbrace:
            if c == "{":
                brace_depth += 1
                out.append(c)
                i += 1
                continue
            if c == "}":
                brace_depth -= 1
                out.append(c)
                i += 1
                if brace_depth == 0:
                    return i
                continue
        out.append(c)
        i += 1
    return i


def _strip_stone_comments(src: str) -> str:
    """Strip Stone line and nested block comments while preserving string and char literals."""
    out: list[str] = []
    _strip_stone_range(src, 0, len(src), out)
    return "".join(out)


def _decode_stone_string_literal(lit: str) -> str:
    """Decode a double-quoted or triple-quoted Stone string literal matching Stone's lexer."""
    if lit.startswith('"""') and lit.endswith('"""') and len(lit) >= 6:
        raw = lit[3:-3]
        if raw.startswith("\r\n"):
            raw = raw[2:]
        elif raw.startswith("\n"):
            raw = raw[1:]
    elif lit.startswith('"') and lit.endswith('"') and len(lit) >= 2:
        raw = lit[1:-1]
    else:
        raise ValueError("Not a valid Stone string literal")

    esc_map = {
        "n": "\n",
        "r": "\r",
        "t": "\t",
        '"': '"',
        "'": "'",
        "\\": "\\",
        "0": "\x00",
        "$": "$",
        "e": "\x1b",
    }
    out: list[str] = []
    n = len(raw)
    i = 0
    while i < n:
        c = raw[i]
        if c == "\\":
            if i + 1 >= n:
                raise ValueError("Trailing backslash in Stone string literal")
            nx = raw[i + 1]
            if nx == "x":
                if i + 3 < n and raw[i + 2] in _HEX_DIGITS and raw[i + 3] in _HEX_DIGITS:
                    out.append(chr(int(raw[i + 2 : i + 4], 16)))
                    i += 4
                    continue
                raise ValueError("Invalid \\xNN escape in Stone string literal")
            if nx == "u" and i + 2 < n and raw[i + 2] == "{":
                j = i + 3
                digits = 0
                while j < n and raw[j] != "}" and raw[j] in _HEX_DIGITS and digits < 6:
                    digits += 1
                    j += 1
                if j < n and raw[j] == "}" and digits > 0:
                    cp = int(raw[i + 3 : j], 16)
                    if cp > 0x10FFFF or (0xD800 <= cp <= 0xDFFF):
                        raise ValueError(f"Invalid Unicode scalar U+{cp:X} in Stone string literal")
                    out.append(chr(cp))
                    i = j + 1
                    continue
                raise ValueError("Invalid \\u{...} escape in Stone string literal")
            out.append(esc_map.get(nx, nx))
            i += 2
        else:
            out.append(c)
            i += 1
    return "".join(out)


def _find_interp_close(src: str, start: int, end: int, depth: int = 0) -> int:
    """Return index of matching '}' for a '${' whose body begins at start, or -1 if unclosed."""
    if depth > 64:
        return -1
    i = start
    bdepth = 1
    while i < end:
        c = src[i]
        if c == "'":
            ec = _scan_char_literal(src, i)
            i = ec if (ec > 0 and ec <= end) else i + 1
            continue
        if c == '"':
            if src[i : i + 3] == '"""' and i + 3 <= end:
                i += 3
                while i < end:
                    if src[i] == "\\" and i + 1 < end:
                        i += 2
                    elif src[i : i + 3] == '"""' and i + 3 <= end:
                        i += 3
                        break
                    else:
                        i += 1
                continue
            i += 1
            while i < end:
                if src[i] == "\\" and i + 1 < end:
                    i += 2
                elif src[i] == "$" and i + 1 < end and src[i + 1] == "{":
                    close_inner = _find_interp_close(src, i + 2, end, depth + 1)
                    if close_inner < 0:
                        return -1
                    i = close_inner + 1
                elif src[i] == '"':
                    i += 1
                    break
                else:
                    i += 1
            continue
        if c == "{":
            bdepth += 1
        elif c == "}":
            bdepth -= 1
            if bdepth == 0:
                return i
        i += 1
    return -1


def _tokenize_stone_clean(src: str, depth: int = 0) -> tuple[list[tuple[str, str]], list[str]]:
    """Tokenize comment-stripped Stone code and return (tokens, interp_subexpressions)."""
    tokens: list[tuple[str, str]] = []
    interps: list[str] = []
    n = len(src)
    i = 0
    while i < n:
        c = src[i]
        if c.isspace():
            i += 1
            continue
        if c == "'":
            ec = _scan_char_literal(src, i)
            if ec > 0:
                tokens.append(("CHAR", src[i:ec]))
                i = ec
            else:
                tokens.append(("SYM", c))
                i += 1
            continue
        if c == '"':
            if src[i : i + 3] == '"""':
                start = i
                i += 3
                closed = False
                while i < n:
                    if src[i] == "\\" and i + 1 < n:
                        i += 2
                    elif src[i : i + 3] == '"""':
                        i += 3
                        closed = True
                        break
                    else:
                        i += 1
                tokens.append(("STR" if closed else "BAD_STR", src[start:i]))
                continue
            start = i
            i += 1
            closed = False
            has_interp = False
            while i < n:
                if src[i] == "\\" and i + 1 < n:
                    i += 2
                elif src[i] == "$" and i + 1 < n and src[i + 1] == "{":
                    has_interp = True
                    close_pos = _find_interp_close(src, i + 2, n, depth + 1)
                    if close_pos < 0:
                        i = n
                        break
                    interps.append(src[i + 2 : close_pos])
                    i = close_pos + 1
                elif src[i] == '"':
                    i += 1
                    closed = True
                    break
                else:
                    i += 1
            if not closed:
                tokens.append(("BAD_STR", src[start:i]))
            else:
                tokens.append(("INTERP_STR" if has_interp else "STR", src[start:i]))
            continue
        if c.isalpha() or c == "_":
            start = i
            i += 1
            while i < n and (src[i].isalnum() or src[i] == "_"):
                i += 1
            tokens.append(("IDENT", src[start:i]))
            continue
        if c.isdigit():
            start = i
            i += 1
            while i < n and (src[i].isalnum() or src[i] == "_"):
                i += 1
            tokens.append(("NUM", src[start:i]))
            continue
        tokens.append(("SYM", c))
        i += 1
    return tokens, interps


def _validate_embed_stream(cleaned: str, source_dir: Path, allowed_resolved: Path, depth: int = 0) -> str | None:
    if depth > 64:
        return "Access denied: excessive interpolation nesting depth."
    tokens, interps = _tokenize_stone_clean(cleaned, depth)
    m = len(tokens)
    i = 0
    while i < m:
        kind, val = tokens[i]
        open_paren_idx = -1
        if (
            kind == "SYM"
            and val == "@"
            and i + 1 < m
            and tokens[i + 1][0] == "IDENT"
            and tokens[i + 1][1].startswith("embed_bytes")
        ):
            if i + 2 < m and tokens[i + 2] == ("SYM", "("):
                open_paren_idx = i + 2
            else:
                return "Access denied: malformed @embed_bytes invocation."
        elif (
            kind == "IDENT"
            and val == "Ptr"
            and i + 2 < m
            and tokens[i + 1] == ("SYM", ".")
            and tokens[i + 2][0] == "IDENT"
            and tokens[i + 2][1].startswith("embed_bytes")
        ):
            if i + 3 < m and tokens[i + 3] == ("SYM", "("):
                open_paren_idx = i + 3
            else:
                return "Access denied: malformed Ptr.embed_bytes invocation."

        if open_paren_idx >= 0:
            pdepth = 1
            j = open_paren_idx + 1
            while j < m and pdepth > 0:
                if tokens[j] == ("SYM", "("):
                    pdepth += 1
                elif tokens[j] == ("SYM", ")"):
                    pdepth -= 1
                j += 1
            if pdepth != 0:
                return "Access denied: unterminated embed_bytes invocation."
            arg_tokens = tokens[open_paren_idx + 1 : j - 1]
            if len(arg_tokens) != 1 or arg_tokens[0][0] != "STR":
                return "Access denied: embed_bytes requires a single plain string literal path."
            try:
                raw_path = _decode_stone_string_literal(arg_tokens[0][1])
            except ValueError as exc:
                return f"Access denied: unparseable embed_bytes path literal ({exc})."
            if "\x00" in raw_path:
                return "Access denied: embedded path contains NUL byte."
            try:
                p_raw = Path(raw_path)
                resolved = p_raw.resolve() if p_raw.is_absolute() else (source_dir / p_raw).resolve()
                resolved.relative_to(allowed_resolved)
            except (ValueError, OSError):
                return f"Access denied: embed_bytes path '{raw_path}' escapes allowed sandbox directory."
            i = j
            continue
        i += 1

    for sub in interps:
        sub_err = _validate_embed_stream(sub, source_dir, allowed_resolved, depth + 1)
        if sub_err:
            return sub_err
    return None


def _validate_embed_paths(src: str, source_dir: Path, allowed_root: Path) -> str | None:
    """Defense-in-depth check preventing @embed_bytes / Ptr.embed_bytes path escape."""
    cleaned = _strip_stone_comments(src)
    allowed_resolved = allowed_root.resolve()
    return _validate_embed_stream(cleaned, source_dir, allowed_resolved)


def resolve_source(
    path: Any,
    code: Any,
    *,
    validate_embeds: bool = True,
) -> tuple[str | None, Path | None, str | None]:
    """Returns (target_path, temp_dir_to_cleanup, error_message)."""
    if path is not None and code is not None:
        return None, None, "Provide either 'path' or 'code', not both."
    if path is not None:
        if not isinstance(path, str):
            return None, None, "Parameter 'path' must be a string."
        if not path or "\x00" in path:
            return None, None, "Invalid 'path': must be a non-empty string without NUL bytes."
        try:
            p_raw = Path(path)
            p = p_raw.resolve() if p_raw.is_absolute() else (ROOT_RESOLVED / p_raw).resolve()
        except OSError as exc:
            return None, None, f"Invalid path: {exc}"
        try:
            p.relative_to(ROOT_RESOLVED)
        except ValueError:
            return None, None, f"Access denied: path '{path}' resolves outside workspace root."
        if p.suffix != ".stone":
            return None, None, f"Invalid file extension: only '.stone' files are allowed (got '{p.name}')."
        if not p.is_file():
            return None, None, f"File not found: {path}"
        if validate_embeds:
            try:
                src_text = p.read_text(encoding="utf-8", errors="replace")
            except OSError as exc:
                return None, None, f"Failed to read source file: {exc}"
            embed_err = _validate_embed_paths(src_text, p.parent, ROOT_RESOLVED)
            if embed_err:
                return None, None, embed_err
        return str(p), None, None
    if code is not None:
        if not isinstance(code, str):
            return None, None, "Parameter 'code' must be a string."
        if "\x00" in code:
            return None, None, "Invalid 'code': NUL bytes are not allowed in Stone source."
        td: Path | None = None
        try:
            td = Path(tempfile.mkdtemp(prefix="stone_mcp_"))
            if validate_embeds:
                embed_err = _validate_embed_paths(code, td.resolve(), td.resolve())
                if embed_err:
                    cleanup_temp(td)
                    return None, None, embed_err
            f = td / "snippet.stone"
            f.write_text(code, encoding="utf-8")
            return str(f), td, None
        except Exception as exc:
            cleanup_temp(td)
            return None, None, f"Failed to stage inline source: {exc}"
    return None, None, "Provide either 'path' (existing .stone file) or 'code' (inline Stone source)."


def cleanup_temp(td: Path | None) -> None:
    if td is not None:
        shutil.rmtree(td, ignore_errors=True)


TOOLS: list[dict[str, Any]] = [
    {
        "name": "stone_version",
        "description": "Report the Stone compiler binary path and version.",
        "inputSchema": {"type": "object", "properties": {}},
    },
    {
        "name": "stone_check",
        "description": "Type-check a Stone source file or inline snippet, optionally printing Demonstratio static proof results.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Path to a .stone file (absolute or repo-relative)."},
                "code": {"type": "string", "description": "Inline Stone source code to check."},
                "prove": {"type": "boolean", "description": "Pass --prove for Demonstratio static proof diagnostics.", "default": True},
            },
        },
    },
    {
        "name": "stone_run",
        "description": "Compile and run a Stone program from a .stone file or inline snippet (requires --allow-exec or STONE_MCP_ALLOW_EXEC=1).",
        "annotations": {"destructiveHint": True, "openWorldHint": True},
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Path to a .stone file."},
                "code": {"type": "string", "description": "Inline Stone source code containing pub fn main()."},
                "args": {"type": "array", "items": {"type": "string"}, "description": "CLI arguments after `--`."},
            },
        },
    },
    {
        "name": "stone_test",
        "description": "Run Stone unit and property tests (`stone test`) with optional ASan/TSan/UBSan sanitizer (requires --allow-exec or STONE_MCP_ALLOW_EXEC=1).",
        "annotations": {"destructiveHint": True, "openWorldHint": True},
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Path to a .stone file."},
                "code": {"type": "string", "description": "Inline Stone source code with test blocks."},
                "sanitizer": {"type": "string", "enum": ["none", "asan", "tsan", "ubsan"], "default": "none"},
            },
        },
    },
    {
        "name": "stone_verify",
        "description": "Run Stone's built-in exhaustive BFS formal model checker (`stone verify`) on a file or inline `verify` block.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "path": {"type": "string", "description": "Path to a .stone file."},
                "code": {"type": "string", "description": "Inline Stone source code with verify blocks."},
            },
        },
    },
    {
        "name": "stone_fmt",
        "description": "Format Stone source code cleanly using `stone fmt`.",
        "inputSchema": {
            "type": "object",
            "properties": {
                "code": {"type": "string", "description": "Inline Stone source code to format."},
            },
            "required": ["code"],
        },
    },
    {
        "name": "stone_docs",
        "description": "Read official Stone LLM documentation (`skill`, `llms`, `llms-full`, `getting-started`, or search modules).",
        "inputSchema": {
            "type": "object",
            "properties": {
                "topic": {
                    "type": "string",
                    "enum": ["skill", "llms", "llms-full", "getting-started", "modules"],
                    "default": "skill",
                },
                "query": {"type": "string", "description": "Optional substring filter when topic='modules'."},
            },
        },
    },
]


def _require_sandbox_args(td: Path | None) -> tuple[list[str], str | None]:
    stone = find_stone_bin()
    if not stone:
        return [], _missing_binary_hint()
    if not _stone_supports_sandbox_root(stone):
        return [], (
            "Refusing to run: Stone compiler binary does not enforce --sandbox-root "
            "(fail-closed sandbox policy)."
        )
    root = td.resolve() if td is not None else ROOT_RESOLVED
    return ["--sandbox-root", str(root)], None


def _exec_allowed() -> bool:
    return ALLOW_EXEC or _env_truthy("STONE_MCP_ALLOW_EXEC")


def call_tool(name: str, args: dict[str, Any]) -> tuple[str, bool]:
    if name == "stone_version":
        res = run_stone(["version"])
        res["binary"] = find_stone_bin()
        return json.dumps(res, indent=2), not res.get("ok", False)

    if name == "stone_check":
        prove = args.get("prove", True)
        if not isinstance(prove, bool):
            return "Parameter 'prove' must be a boolean.", True
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err or not target:
            return err or "Failed to resolve source.", True
        try:
            sb_args, sb_err = _require_sandbox_args(td)
            if sb_err:
                return sb_err, True
            cmd = ["check", "--no-cache"]
            if prove:
                cmd.append("--prove")
            cmd.extend(sb_args)
            cmd.append(target)
            res = run_stone(cmd)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_run":
        if not _exec_allowed():
            return _EXEC_DISABLED_MSG, True
        extra_raw = args.get("args")
        extra: list[str] = []
        if extra_raw is not None:
            if not isinstance(extra_raw, list) or not all(isinstance(a, str) for a in extra_raw):
                return "Parameter 'args' must be a list of strings.", True
            if any("\x00" in a for a in extra_raw):
                return "Parameter 'args' entries must not contain NUL bytes.", True
            extra = extra_raw
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err or not target:
            return err or "Failed to resolve source.", True
        try:
            sb_args, sb_err = _require_sandbox_args(td)
            if sb_err:
                return sb_err, True
            cmd = ["run", *sb_args, target]
            if extra:
                cmd.append("--")
                cmd.extend(extra)
            res = run_stone(cmd, timeout=45)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_test":
        if not _exec_allowed():
            return _EXEC_DISABLED_MSG, True
        san = args.get("sanitizer", "none")
        if not isinstance(san, str) or san not in ("none", "asan", "tsan", "ubsan"):
            return "Parameter 'sanitizer' must be one of: none, asan, tsan, ubsan.", True
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err or not target:
            return err or "Failed to resolve source.", True
        try:
            sb_args, sb_err = _require_sandbox_args(td)
            if sb_err:
                return sb_err, True
            cmd = ["test", *sb_args]
            if san in ("asan", "tsan", "ubsan"):
                cmd.append(f"--{san}")
            cmd.append(target)
            res = run_stone(cmd, timeout=60)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_verify":
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err or not target:
            return err or "Failed to resolve source.", True
        try:
            sb_args, sb_err = _require_sandbox_args(td)
            if sb_err:
                return sb_err, True
            cmd = ["verify", *sb_args, target]
            res = run_stone(cmd, timeout=45)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_fmt":
        code = args.get("code")
        if code is None:
            return "Missing required parameter 'code'.", True
        if not isinstance(code, str):
            return "Parameter 'code' must be a string.", True
        target, td, err = resolve_source(None, code, validate_embeds=False)
        if err or not target:
            return err or "Failed to stage snippet.", True
        try:
            res = run_stone(["fmt", target])
            if res.get("ok"):
                res["formatted"] = Path(target).read_text(encoding="utf-8", errors="replace")
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_docs":
        topic = args.get("topic", "skill")
        if not isinstance(topic, str):
            return "Parameter 'topic' must be a string.", True
        doc_map = {
            "skill": ROOT / "SKILL.md",
            "llms": ROOT / "site" / "llms.txt",
            "llms-full": ROOT / "site" / "llms-full.txt",
            "getting-started": ROOT / "docs" / "GETTING_STARTED.md",
        }
        if topic == "modules":
            raw_q = args.get("query")
            if raw_q is not None and not isinstance(raw_q, str):
                return "Parameter 'query' must be a string.", True
            q = (raw_q or "").strip().lower()
            mods = []
            for base in ("canon", "pkg"):
                d = ROOT / base
                if not d.is_dir():
                    continue
                for child in sorted(d.iterdir()):
                    mod = f"{base}/{child.stem if child.is_file() else child.name}"
                    if not q or q in mod.lower():
                        mods.append(mod)
            return json.dumps({"count": len(mods), "modules": mods}, indent=2), False
        p = doc_map.get(topic)
        if not p or not p.is_file():
            return f"Documentation file not found for topic '{topic}'.", True
        return p.read_text(encoding="utf-8", errors="replace"), False

    return f"Unknown tool: {name}", True


def _jsonrpc_error(msg_id: Any, code: int, message: str) -> dict[str, Any]:
    return {
        "jsonrpc": "2.0",
        "id": msg_id,
        "error": {"code": code, "message": message},
    }


def _is_valid_rpc_id(val: Any) -> bool:
    if val is None:
        return True
    if isinstance(val, bool):
        return False
    return isinstance(val, (str, int))


def handle_message(msg: Any) -> dict[str, Any] | None:
    if not isinstance(msg, dict):
        return _jsonrpc_error(None, -32600, "Invalid Request: message must be a JSON object")

    has_id = "id" in msg
    msg_id = msg.get("id")
    if has_id and not _is_valid_rpc_id(msg_id):
        return _jsonrpc_error(None, -32600, "Invalid Request: 'id' must be a string, integer, or null")

    method = msg.get("method")
    if not isinstance(method, str) or not method:
        return _jsonrpc_error(msg_id if has_id else None, -32600, "Invalid Request: missing or invalid 'method'")

    raw_params = msg.get("params")
    if raw_params is None:
        params: dict[str, Any] = {}
    elif isinstance(raw_params, dict):
        params = raw_params
    else:
        if not has_id or msg_id is None:
            return None
        return _jsonrpc_error(msg_id, -32602, "Invalid params: 'params' must be an object")

    if method == "notifications/initialized" or not has_id or msg_id is None:
        return None

    if method == "initialize":
        req_ver = params.get("protocolVersion")
        if isinstance(req_ver, str) and req_ver in SUPPORTED_PROTOCOL_VERSIONS:
            negotiated_ver = req_ver
        else:
            negotiated_ver = PROTOCOL_VERSION
        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "result": {
                "protocolVersion": negotiated_ver,
                "capabilities": {"tools": {}},
                "serverInfo": SERVER_INFO,
            },
        }

    if method == "ping":
        return {"jsonrpc": "2.0", "id": msg_id, "result": {}}

    if method == "tools/list":
        return {"jsonrpc": "2.0", "id": msg_id, "result": {"tools": TOOLS}}

    if method == "tools/call":
        tool_name = params.get("name")
        if not isinstance(tool_name, str) or not tool_name:
            return _jsonrpc_error(msg_id, -32602, "Invalid params: 'name' must be a non-empty string")
        raw_args = params.get("arguments")
        if raw_args is None:
            tool_args: dict[str, Any] = {}
        elif isinstance(raw_args, dict):
            tool_args = raw_args
        else:
            return _jsonrpc_error(msg_id, -32602, "Invalid params: 'arguments' must be an object")
        text, is_err = call_tool(tool_name, tool_args)
        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "result": {
                "content": [{"type": "text", "text": text}],
                "isError": is_err,
            },
        }

    return _jsonrpc_error(msg_id, -32601, f"Method not found: {method}")


def _read_exact(stdin: Any, length: int) -> bytes | None:
    chunks: list[bytes] = []
    remaining = length
    while remaining > 0:
        chunk = stdin.read(remaining)
        if not chunk:
            return None
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def _drain_line(stdin: Any) -> None:
    while True:
        chunk = stdin.readline(MAX_HEADER_LINE_BYTES)
        if not chunk or chunk.endswith(b"\n"):
            return


def read_framed_or_line() -> tuple[Any, str]:
    """Read one JSON-RPC message; returns (msg, framing_mode) or (None, mode) on EOF."""
    stdin = sys.stdin.buffer
    while True:
        line = stdin.readline(MAX_HEADER_LINE_BYTES + 1)
        if not line:
            return None, "line"
        if len(line) > MAX_HEADER_LINE_BYTES:
            l_strip = line.lstrip(b" \t\r\n")
            if l_strip.startswith((b"{", b"[")):
                if not line.endswith(b"\n"):
                    chunks = [line]
                    total = len(line)
                    while total <= MAX_MSG_BYTES:
                        rem = (MAX_MSG_BYTES + 1) - total
                        part = stdin.readline(rem)
                        if not part:
                            break
                        chunks.append(part)
                        total += len(part)
                        if part.endswith(b"\n"):
                            break
                    if total > MAX_MSG_BYTES:
                        if not chunks[-1].endswith(b"\n"):
                            _drain_line(stdin)
                        raise RpcProtocolError(
                            -32600,
                            f"Invalid Request: message exceeds {MAX_MSG_BYTES} byte limit",
                            "line",
                        )
                    line = b"".join(chunks)
            else:
                if not line.endswith(b"\n"):
                    _drain_line(stdin)
                if _LSP_START_HEADER_RE.match(l_strip):
                    raise RpcProtocolError(
                        -32600,
                        "Invalid Request: Header line exceeds maximum length",
                        "lsp",
                        fatal=True,
                    )
                raise RpcProtocolError(
                    -32600,
                    f"Invalid Request: line exceeds {MAX_HEADER_LINE_BYTES} byte header limit",
                    "line",
                )

        stripped = line.strip()
        if not stripped:
            continue

        # Only enter Content-Length / LSP header framing on actual Content-Length: or Content-Type: headers
        if _LSP_START_HEADER_RE.match(stripped):
            content_length: int | None = None
            header_err: str | None = None
            header_count = 0
            while stripped:
                header_count += 1
                if header_count > MAX_HEADER_LINES:
                    header_err = "Too many headers"
                    break
                if len(line) > MAX_HEADER_LINE_BYTES:
                    header_err = "Header line exceeds maximum length"
                    break
                if not _HEADER_LINE_RE.match(stripped):
                    header_err = "Malformed header line"
                    break
                k_b, v_b = stripped.split(b":", 1)
                k = k_b.decode("ascii", "ignore").strip().lower()
                v = v_b.decode("ascii", "ignore").strip()
                if k == "content-length":
                    if not v.isascii() or not v.isdigit():
                        header_err = "Invalid Content-Length header"
                    elif len(v) > 10:
                        header_err = f"Content-Length exceeds {MAX_MSG_BYTES} byte limit"
                    else:
                        val = int(v)
                        if val > MAX_MSG_BYTES:
                            header_err = f"Content-Length exceeds {MAX_MSG_BYTES} byte limit"
                        elif content_length is not None and content_length != val:
                            header_err = "Conflicting duplicate Content-Length headers"
                        else:
                            content_length = val
                line = stdin.readline(MAX_HEADER_LINE_BYTES + 1)
                if not line:
                    return None, "lsp"
                if len(line) > MAX_HEADER_LINE_BYTES:
                    if not line.endswith(b"\n"):
                        _drain_line(stdin)
                    header_err = "Header line exceeds maximum length"
                    break
                stripped = line.strip()

            if header_err is not None:
                raise RpcProtocolError(-32600, f"Invalid Request: {header_err}", "lsp", fatal=True)
            if content_length is None:
                raise RpcProtocolError(-32600, "Invalid Request: missing Content-Length header", "lsp", fatal=True)
            if content_length == 0:
                raise RpcProtocolError(-32700, "Parse error: empty message body", "lsp")

            body = _read_exact(stdin, content_length)
            if body is None or len(body) != content_length:
                return None, "lsp"
            try:
                return json.loads(body.decode("utf-8")), "lsp"
            except (UnicodeDecodeError, json.JSONDecodeError) as exc:
                raise RpcProtocolError(-32700, f"Parse error: {exc}", "lsp")

        try:
            return json.loads(stripped.decode("utf-8")), "line"
        except (UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise RpcProtocolError(-32700, f"Parse error: {exc}", "line")


def write_response(resp: dict[str, Any], mode: str) -> None:
    payload = json.dumps(resp).encode("utf-8")
    out = sys.stdout.buffer
    if mode == "lsp":
        out.write(f"Content-Length: {len(payload)}\r\n\r\n".encode("ascii"))
        out.write(payload)
    else:
        out.write(payload + b"\n")
    out.flush()


def _parse_cli_args(argv: list[str]) -> bool:
    allow_exec = _env_truthy("STONE_MCP_ALLOW_EXEC")
    for arg in argv:
        if arg == "--allow-exec":
            allow_exec = True
        elif arg in ("-h", "--help"):
            sys.stderr.write(
                "Usage: python3 tools/stone-mcp.py [--allow-exec]\n"
                "  --allow-exec   Enable native execution tools (stone_run, stone_test).\n"
                "                 Alternatively set STONE_MCP_ALLOW_EXEC=1.\n"
            )
            sys.exit(0)
        else:
            sys.stderr.write(f"stone-mcp.py: unknown argument: {arg}\n")
            sys.exit(2)
    return allow_exec


def main() -> None:
    global ALLOW_EXEC
    ALLOW_EXEC = _parse_cli_args(sys.argv[1:])
    while True:
        try:
            msg, mode = read_framed_or_line()
        except RpcProtocolError as err:
            write_response(_jsonrpc_error(None, err.code, err.message), err.mode)
            if err.fatal:
                break
            continue
        if msg is None:
            break
        try:
            resp = handle_message(msg)
        except Exception as exc:
            resp = _jsonrpc_error(None, -32603, f"Internal error: {exc}")
        if resp is not None:
            write_response(resp, mode)


if __name__ == "__main__":
    main()
