#!/bin/sh
# Install Stone CLI (`stone` and `stonec`) into ~/.local/bin.
# Pass `--desktop` on Linux to also register a click-to-run .stone launcher
# (opens a terminal window and runs `stone run <file.stone>`).
set -eu

ROOT="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
BIN_SRC="$ROOT/bootstrap/bin/stone"
BIN_DIR="${STONE_BIN_DIR:-$HOME/.local/bin}"
DESKTOP=0

for arg in "$@"; do
    case "$arg" in
        --desktop) DESKTOP=1 ;;
        -h|--help)
            echo "Usage: sh bootstrap/install.sh [--desktop]"
            echo "  Installs 'stone' and 'stonec' into \$HOME/.local/bin (or \$STONE_BIN_DIR)."
            echo "  --desktop   On Linux, also registers a desktop MIME launcher so double-clicking"
            echo "              a .stone file runs it in a terminal window."
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            exit 1
            ;;
    esac
done

if [ ! -x "$BIN_SRC" ]; then
    echo "error: $BIN_SRC not found. Run 'sh bootstrap/build-standalone.sh' first." >&2
    exit 1
fi

mkdir -p "$BIN_DIR"
ln -sf "$BIN_SRC" "$BIN_DIR/stone"
ln -sf "$BIN_SRC" "$BIN_DIR/stonec"
echo "Installed: $BIN_DIR/stone -> $BIN_SRC"
echo "Installed: $BIN_DIR/stonec -> $BIN_SRC"

case ":$PATH:" in
    *":$BIN_DIR:"*) ;;
    *)
        echo ""
        echo "Note: add $BIN_DIR to your PATH:"
        echo "  export PATH=\"$BIN_DIR:\$PATH\""
        ;;
esac

if [ "$DESKTOP" -eq 1 ]; then
    MIME_DIR="$HOME/.local/share/mime/packages"
    APP_DIR="$HOME/.local/share/applications"
    RUNNER="$BIN_DIR/stone-run-desktop"

    mkdir -p "$MIME_DIR" "$APP_DIR"

    ESCAPED_BIN_DIR="$(printf '%s' "$BIN_DIR" | sed "s/'/'\\\\''/g")"
    cat > "$RUNNER" <<EOF
#!/bin/sh
file="\$1"
DEFAULT_BIN_DIR='$ESCAPED_BIN_DIR'
stone_bin="\${STONE_BIN_DIR:-\$DEFAULT_BIN_DIR}/stone"
script='"\$1" run "\$2"; rc=\$?; echo ""; echo "[Stone exited with code \$rc — press Enter to close]"; read -r _'
for term in ptyxis konsole gnome-terminal alacritty kitty foot wezterm xfce4-terminal xterm; do
    if command -v "\$term" >/dev/null 2>&1; then
        case "\$term" in
            ptyxis)         exec ptyxis -- sh -c "\$script" _ "\$stone_bin" "\$file" ;;
            konsole)        exec konsole -e sh -c "\$script" _ "\$stone_bin" "\$file" ;;
            gnome-terminal) exec gnome-terminal -- sh -c "\$script" _ "\$stone_bin" "\$file" ;;
            wezterm)        exec wezterm start -- sh -c "\$script" _ "\$stone_bin" "\$file" ;;
            xfce4-terminal) exec xfce4-terminal -x sh -c "\$script" _ "\$stone_bin" "\$file" ;;
            *)              exec "\$term" -e sh -c "\$script" _ "\$stone_bin" "\$file" ;;
        esac
    fi
done
exec sh -c "\$script" _ "\$stone_bin" "\$file"
EOF
    chmod +x "$RUNNER"

    cat > "$MIME_DIR/stone-lang.xml" <<'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="text/x-stone">
    <comment>Stone Source File</comment>
    <glob pattern="*.stone"/>
  </mime-type>
</mime-info>
EOF

    ESCAPED_RUNNER="$(printf '%s' "$RUNNER" | sed 's/\\/\\\\/g; s/"/\\"/g; s/[$]/\\$/g; s/`/\\`/g; s/%/%%/g')"
    cat > "$APP_DIR/stone-run.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=Run with Stone
Comment=Compile and run a Stone program in a terminal
Exec="$ESCAPED_RUNNER" %f
Icon=$ROOT/assets/icon.svg
Terminal=false
MimeType=text/x-stone;
Categories=Development;
EOF

    if command -v update-mime-database >/dev/null 2>&1; then
        update-mime-database "$HOME/.local/share/mime" 2>/dev/null || true
    fi
    if command -v update-desktop-database >/dev/null 2>&1; then
        update-desktop-database "$APP_DIR" 2>/dev/null || true
    fi
    if command -v xdg-mime >/dev/null 2>&1; then
        xdg-mime default stone-run.desktop text/x-stone 2>/dev/null || true
    fi
    echo "Registered desktop click-to-run handler for *.stone files (stone-run.desktop)."
fi
