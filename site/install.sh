#!/bin/sh
# One-line Stone 0.2.0 installer (Linux x86_64 & macOS ARM64).
# Downloads the prebuilt release archive with mandatory SHA-256 verification,
# or falls back to cloning and bootstrapping from pure LLVM 23 IR seeds.
#
# Usage:
#   curl -fsSL https://raw.githubusercontent.com/new-stone-age/stone/main/site/install.sh | sh
set -eu

REPO="new-stone-age/stone"
VERSION="${STONE_VERSION:-latest}"
BIN_DIR="${STONE_BIN_DIR:-$HOME/.local/bin}"

OS="$(uname -s)"
ARCH="$(uname -m)"

case "$OS:$ARCH" in
    Linux:x86_64|Linux:amd64)   ASSET="stone-linux-x86_64.tar.gz" ;;
    Darwin:arm64|Darwin:aarch64) ASSET="stone-macos-arm64.tar.gz" ;;
    *) ASSET="" ;;
esac

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/stone-install.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT INT TERM

if [ -n "$ASSET" ]; then
    if [ "$VERSION" = "latest" ]; then
        BASE_URL="https://github.com/$REPO/releases/latest/download"
    else
        BASE_URL="https://github.com/$REPO/releases/download/$VERSION"
    fi

    echo "Downloading Stone ($ASSET) from $BASE_URL ..."
    if curl -fsSL "$BASE_URL/$ASSET" -o "$TMP_DIR/$ASSET" 2>/dev/null; then
        if ! curl -fsSL "$BASE_URL/SHA256SUMS.txt" -o "$TMP_DIR/SHA256SUMS.txt"; then
            echo "error: failed to download SHA256SUMS.txt from $BASE_URL/SHA256SUMS.txt (refusing unverified install)" >&2
            exit 1
        fi
        EXPECTED="$(tr -d '\r' < "$TMP_DIR/SHA256SUMS.txt" | awk -v f="$ASSET" '$2 == f || $2 == "*" f {print $1; exit}')"
        if [ -z "$EXPECTED" ]; then
            echo "error: no SHA-256 entry found for $ASSET in SHA256SUMS.txt (refusing unverified install)" >&2
            exit 1
        fi
        if command -v sha256sum >/dev/null 2>&1; then
            ACTUAL="$(sha256sum "$TMP_DIR/$ASSET" | awk '{print $1}')"
        elif command -v shasum >/dev/null 2>&1; then
            ACTUAL="$(shasum -a 256 "$TMP_DIR/$ASSET" | awk '{print $1}')"
        else
            echo "error: neither sha256sum nor shasum is installed (refusing unverified install)" >&2
            exit 1
        fi
        if [ "$ACTUAL" != "$EXPECTED" ]; then
            echo "error: SHA-256 mismatch for $ASSET (expected $EXPECTED, got $ACTUAL)" >&2
            exit 1
        fi
        echo "Verified SHA-256: $ACTUAL"
        mkdir -p "$BIN_DIR"
        tar -xzf "$TMP_DIR/$ASSET" -C "$TMP_DIR"
        install -m 755 "$TMP_DIR/stone" "$BIN_DIR/stone"
        ln -sf "$BIN_DIR/stone" "$BIN_DIR/stonec"
        echo "Installed Stone to $BIN_DIR/stone"
        "$BIN_DIR/stone" version || true
        case ":$PATH:" in
            *":$BIN_DIR:"*) ;;
            *) echo "Add to your PATH: export PATH=\"$BIN_DIR:\$PATH\"" ;;
        esac
        exit 0
    fi
    echo "Prebuilt release asset not published yet; falling back to pure LLVM 23 source bootstrap..."
fi

DEST="${STONE_HOME:-$HOME/.stone-src}"
if [ -d "$DEST/.git" ]; then
    if [ "$VERSION" = "latest" ]; then
        git -C "$DEST" pull --ff-only
    else
        git -C "$DEST" fetch --tags --quiet
        git -C "$DEST" checkout --quiet "$VERSION"
    fi
else
    git clone "https://github.com/$REPO.git" "$DEST"
    if [ "$VERSION" != "latest" ]; then
        git -C "$DEST" checkout --quiet "$VERSION"
    fi
fi
sh "$DEST/bootstrap/build-standalone.sh"
sh "$DEST/bootstrap/install.sh"
echo "Stone bootstrapped and installed to $BIN_DIR/stone"
