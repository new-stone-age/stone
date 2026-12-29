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
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path
from typing import Any

ROOT = Path(__file__).resolve().parents[1]
SERVER_INFO = {"name": "stone-mcp", "version": "0.2.0"}
PROTOCOL_VERSION = "2024-11-05"


def find_stone_bin() -> str | None:
    env_bin = os.environ.get("STONE_BIN")
    if env_bin and Path(env_bin).is_file():
        return env_bin
    local = ROOT / "bootstrap" / "bin" / ("stone.exe" if os.name == "nt" else "stone")
    if local.is_file():
        return str(local)
    return shutil.which("stone")


def run_stone(args: list[str], timeout: int = 30) -> dict[str, Any]:
    stone = find_stone_bin()
    if not stone:
        return {
            "ok": False,
            "error": (
                "stone compiler binary not found. Run 'sh bootstrap/build-standalone.sh' "
                "(or set STONE_BIN) first."
            ),
        }
    try:
        proc = subprocess.run(
            [stone, *args],
            cwd=str(ROOT),
            capture_output=True,
            text=True,
            timeout=timeout,
        )
        return {
            "ok": proc.returncode == 0,
            "exit_code": proc.returncode,
            "stdout": proc.stdout,
            "stderr": proc.stderr,
        }
    except subprocess.TimeoutExpired as exc:
        return {
            "ok": False,
            "exit_code": -1,
            "error": f"Command timed out after {timeout}s",
            "stdout": exc.stdout or "",
            "stderr": exc.stderr or "",
        }


def resolve_source(path: str | None, code: str | None) -> tuple[str | None, Path | None, str | None]:
    """Returns (target_path, temp_dir_to_cleanup, error_message)."""
    if path and code:
        return None, None, "Provide either 'path' or 'code', not both."
    if path:
        p = Path(path)
        if not p.is_absolute():
            p = (ROOT / p).resolve()
        if not p.is_file():
            return None, None, f"File not found: {p}"
        return str(p), None, None
    if code is not None:
        td = Path(tempfile.mkdtemp(prefix="stone_mcp_"))
        f = td / "snippet.stone"
        f.write_text(code, encoding="utf-8")
        return str(f), td, None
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
        "description": "Compile and run a Stone program from a .stone file or inline snippet.",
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
        "description": "Run Stone unit and property tests (`stone test`) with optional ASan/TSan/UBSan sanitizer.",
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


def call_tool(name: str, args: dict[str, Any]) -> tuple[str, bool]:
    if name == "stone_version":
        res = run_stone(["version"])
        res["binary"] = find_stone_bin()
        return json.dumps(res, indent=2), not res.get("ok", False)

    if name == "stone_check":
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err:
            return err, True
        try:
            cmd = ["check", "--no-cache"]
            if args.get("prove", True):
                cmd.append("--prove")
            cmd.append(target)
            res = run_stone(cmd)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_run":
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err:
            return err, True
        try:
            cmd = ["run", target]
            extra = args.get("args") or []
            if extra:
                cmd.append("--")
                cmd.extend(str(a) for a in extra)
            res = run_stone(cmd, timeout=45)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_test":
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err:
            return err, True
        try:
            cmd = ["test"]
            san = args.get("sanitizer", "none")
            if san in ("asan", "tsan", "ubsan"):
                cmd.append(f"--{san}")
            cmd.append(target)
            res = run_stone(cmd, timeout=60)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_verify":
        target, td, err = resolve_source(args.get("path"), args.get("code"))
        if err:
            return err, True
        try:
            res = run_stone(["verify", target], timeout=45)
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_fmt":
        code = args.get("code")
        if code is None:
            return "Missing required parameter 'code'.", True
        target, td, err = resolve_source(None, code)
        if err or not target:
            return err or "Failed to stage snippet.", True
        try:
            res = run_stone(["fmt", target])
            if res.get("ok"):
                res["formatted"] = Path(target).read_text(encoding="utf-8")
            return json.dumps(res, indent=2), not res.get("ok", False)
        finally:
            cleanup_temp(td)

    if name == "stone_docs":
        topic = args.get("topic", "skill")
        doc_map = {
            "skill": ROOT / "SKILL.md",
            "llms": ROOT / "site" / "llms.txt",
            "llms-full": ROOT / "site" / "llms-full.txt",
            "getting-started": ROOT / "docs" / "GETTING_STARTED.md",
        }
        if topic == "modules":
            q = (args.get("query") or "").strip().lower()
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
        return p.read_text(encoding="utf-8"), False

    return f"Unknown tool: {name}", True


def handle_message(msg: dict[str, Any]) -> dict[str, Any] | None:
    method = msg.get("method")
    msg_id = msg.get("id")
    params = msg.get("params") or {}

    if method == "notifications/initialized" or msg_id is None:
        return None

    if method == "initialize":
        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "result": {
                "protocolVersion": params.get("protocolVersion", PROTOCOL_VERSION),
                "capabilities": {"tools": {}},
                "serverInfo": SERVER_INFO,
            },
        }

    if method == "ping":
        return {"jsonrpc": "2.0", "id": msg_id, "result": {}}

    if method == "tools/list":
        return {"jsonrpc": "2.0", "id": msg_id, "result": {"tools": TOOLS}}

    if method == "tools/call":
        tool_name = params.get("name", "")
        tool_args = params.get("arguments") or {}
        text, is_err = call_tool(tool_name, tool_args)
        return {
            "jsonrpc": "2.0",
            "id": msg_id,
            "result": {
                "content": [{"type": "text", "text": text}],
                "isError": is_err,
            },
        }

    return {
        "jsonrpc": "2.0",
        "id": msg_id,
        "error": {"code": -32601, "message": f"Method not found: {method}"},
    }


def read_framed_or_line() -> tuple[dict[str, Any] | None, str]:
    """Read one JSON-RPC message; returns (msg, framing_mode)."""
    stdin = sys.stdin.buffer
    while True:
        line = stdin.readline()
        if not line:
            return None, "line"
        stripped = line.strip()
        if not stripped:
            continue
        if stripped.startswith(b"{"):
            return json.loads(stripped.decode("utf-8")), "line"
        # Content-Length header framing
        headers: dict[str, str] = {}
        while stripped:
            if b":" in stripped:
                k, v = stripped.split(b":", 1)
                headers[k.decode("ascii", "ignore").strip().lower()] = v.decode("ascii", "ignore").strip()
            line = stdin.readline()
            if not line:
                return None, "lsp"
            stripped = line.strip()
        length = int(headers.get("content-length", "0"))
        if length <= 0:
            continue
        body = stdin.read(length)
        if not body:
            return None, "lsp"
        return json.loads(body.decode("utf-8")), "lsp"


def write_response(resp: dict[str, Any], mode: str) -> None:
    payload = json.dumps(resp).encode("utf-8")
    out = sys.stdout.buffer
    if mode == "lsp":
        out.write(f"Content-Length: {len(payload)}\r\n\r\n".encode("ascii"))
        out.write(payload)
    else:
        out.write(payload + b"\n")
    out.flush()


def main() -> None:
    while True:
        msg, mode = read_framed_or_line()
        if msg is None:
            break
        resp = handle_message(msg)
        if resp is not None:
            write_response(resp, mode)


if __name__ == "__main__":
    main()
