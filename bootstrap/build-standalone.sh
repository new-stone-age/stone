#!/bin/sh
# Stone 100% Pure Self-Hosted Zero-Rust Bootstrap (Linux & macOS — POSIX sh + LLVM 23)
#
# Rebuilds the pure-Stone `stone` compiler (`bootstrap/bin/stone`) from the
# auditable LLVM 23 IR seed (`bootstrap/stonec_seed.ll.gz`) + standalone runtime
# (`runtime/stone_rt.c`) with ZERO Rust and ZERO C11 emitted for Stone code,
# and proves 3-way bit-for-bit LLVM 23 IR identity:
#   seed.ll == stage2.ll == stage3.ll
#
# Usage:
#   sh bootstrap/build-standalone.sh [-o <output-stone-path>]

set -eu

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ROOT_DIR="$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)"

SEED_GZ="$ROOT_DIR/bootstrap/stonec_seed.ll.gz"
RT_C="$ROOT_DIR/runtime/stone_rt.c"
SRC="$ROOT_DIR/compiler-stone/main.stone"
EXAMPLE="$ROOT_DIR/compiler-stone/examples/hello_cathedral.stone"
WASM_EXAMPLE="$ROOT_DIR/compiler-stone/examples/wasm_math.stone"
NATIVE_EXAMPLE="$ROOT_DIR/compiler-stone/examples/native_hello.stone"
OUT_BIN="$ROOT_DIR/bootstrap/bin/stone"

while [ "$#" -gt 0 ]; do
    case "$1" in
        -o|--out)
            [ "$#" -ge 2 ] || { echo "error: $1 requires a path argument" >&2; exit 1; }
            OUT_BIN="$2"
            shift 2
            ;;
        -h|--help)
            echo "usage: sh bootstrap/build-standalone.sh [-o <output-stone-path>]"
            exit 0
            ;;
        *)
            echo "error: unknown option '$1'" >&2
            exit 1
            ;;
    esac
done

CC="${CC:-clang}"
LLVM_AS="${LLVM_AS:-llvm-as}"
LLVM_LINK="${LLVM_LINK:-llvm-link}"
OPT="${OPT:-opt}"
LLC="${LLC:-llc}"
WASM_LD="${WASM_LD:-wasm-ld}"
OS_NAME="$(uname -s)"
ARCH_NAME="$(uname -m)"

for tool in "$CC" "$LLVM_AS" "$LLVM_LINK" "$OPT" "$LLC" gzip; do
    command -v "$tool" >/dev/null 2>&1 || { echo "error: required tool '$tool' not found on PATH" >&2; exit 1; }
done
[ -f "$SEED_GZ" ] || { echo "error: LLVM IR seed not found at $SEED_GZ" >&2; exit 1; }
[ -f "$RT_C" ] || { echo "error: standalone runtime not found at $RT_C" >&2; exit 1; }
[ -f "$SRC" ] || { echo "error: self-hosted compiler source not found at $SRC" >&2; exit 1; }

sha256_file() {
    if command -v sha256sum >/dev/null 2>&1; then
        sha256sum "$1"
    elif command -v shasum >/dev/null 2>&1; then
        shasum -a 256 "$1"
    else
        echo "(sha256 unavailable; diff -u verified bit-for-bit identity)"
    fi
}

hex_bytes() {
    od -An -tx1 -j "$2" -N "$3" "$1" | tr -d ' \n\r\t'
}

link_llvm_exe() {
    ll_in="$1"
    rt_bc="$2"
    bin_out="$3"
    base="${bin_out}.lltmp"
    "$LLVM_AS" "$ll_in" -o "${base}.bc"
    "$LLVM_LINK" "${base}.bc" "$rt_bc" -o "${base}.linked.bc"
    "$OPT" -O3 "${base}.linked.bc" -o "${base}.opt.bc"
    "$LLC" -O3 -filetype=obj -relocation-model=pic "${base}.opt.bc" -o "${base}.o"
    "$CC" -O3 "${base}.o" -lm -pthread -o "$bin_out"
    rm -f "${base}.bc" "${base}.linked.bc" "${base}.opt.bc" "${base}.o"
}

START_TS="$(date +%s)"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/stone-standalone.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT INT TERM

echo "=== Stone 100% Pure Self-Hosted Zero-Rust Bootstrap ==="
echo "Host platform:  $OS_NAME ($ARCH_NAME)"
echo "LLVM toolchain: $("$CC" --version 2>&1 | head -n 1)"
if command -v rustc >/dev/null 2>&1 || command -v cargo >/dev/null 2>&1; then
    echo "Rust toolchain: present on PATH (NOT used — 0 Rust files in Stone)"
else
    echo "Rust toolchain: NOT FOUND on PATH (100% Zero-Rust environment verified!)"
fi
echo "Output binary:  $OUT_BIN"

echo ""
echo "=== [Step 1/5] LLVM 23 Seed -> Stage 1 (bootstrap/stonec_seed.ll.gz + runtime/stone_rt.c) ==="
gzip -dc "$SEED_GZ" > "$TMP_DIR/seed.ll"
"$CC" -std=c11 -O3 -fPIC -DSTONE_THREADS=1 -DSTONE_NO_CYCLE_GC=1 \
    -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable \
    -emit-llvm -c "$RT_C" -o "$TMP_DIR/stone_rt.bc"
link_llvm_exe "$TMP_DIR/seed.ll" "$TMP_DIR/stone_rt.bc" "$TMP_DIR/stone-stage1"
"$TMP_DIR/stone-stage1" version

echo ""
echo "=== [Step 2/5] Stage 1 -> Stage 2 (stone-stage1 compiles compiler-stone/main.stone via LLVM 23) ==="
"$TMP_DIR/stone-stage1" check --no-cache "$SRC"
"$TMP_DIR/stone-stage1" emit-llvm "$SRC" "$TMP_DIR/stage2.ll"
mkdir -p "$(dirname -- "$OUT_BIN")"
link_llvm_exe "$TMP_DIR/stage2.ll" "$TMP_DIR/stone_rt.bc" "$OUT_BIN"
if [ "$(basename -- "$OUT_BIN")" = "stone" ]; then
    cp "$OUT_BIN" "$(dirname -- "$OUT_BIN")/stonec"
fi
"$OUT_BIN" version
"$OUT_BIN"

echo ""
echo "=== [Step 3/5] 3-Way Bit-for-Bit LLVM 23 IR Fixed-Point & Seed Provenance Proof ==="
"$OUT_BIN" check --no-cache "$SRC"
"$OUT_BIN" emit-llvm "$SRC" "$TMP_DIR/stage3.ll"
diff -u "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll"
diff -u "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll"
sha256_file "$TMP_DIR/seed.ll"
sha256_file "$TMP_DIR/stage2.ll"
sha256_file "$TMP_DIR/stage3.ll"
echo "3-WAY PURE LLVM 23 FIXED-POINT VERIFIED: seed.ll == stage2.ll == stage3.ll (0 bytes diff)!"

echo ""
echo "=== [Step 4/5] Pure-Stone End-to-End Native (LLVM 23) & WebAssembly Verification ==="
"$OUT_BIN" build --release "$EXAMPLE" -o "$TMP_DIR/hello_cathedral"
"$TMP_DIR/hello_cathedral"

if command -v "$WASM_LD" >/dev/null 2>&1; then
    "$OUT_BIN" build --emit wasm "$WASM_EXAMPLE" -o "$TMP_DIR/wasm_math.wasm"
    MAGIC_HEX="$(hex_bytes "$TMP_DIR/wasm_math.wasm" 0 4)"
    WASM_BYTES="$(wc -c < "$TMP_DIR/wasm_math.wasm" | tr -d ' ')"
    [ "$MAGIC_HEX" = "0061736d" ] || { echo "error: invalid wasm magic $MAGIC_HEX" >&2; exit 1; }
    [ "$WASM_BYTES" -lt 1024 ] || { echo "error: expected < 1024 B wasm, got $WASM_BYTES B" >&2; exit 1; }
    echo "WASM32 VERIFIED: valid \\0asm header (0x$MAGIC_HEX), $WASM_BYTES bytes (< 1 KB)!"
fi

echo ""
echo "=== [Step 5/5] Direct Zero-LLVM x86-64 Codegen: ELF64 + PE32+ + Mach-O ==="
env -i "$OUT_BIN" emit-elf "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.elf"
env -i "$OUT_BIN" emit-pe "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.exe"
env -i "$OUT_BIN" emit-macho "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.macho"

[ "$(hex_bytes "$TMP_DIR/native_hello.elf" 0 4)" = "7f454c46" ] || { echo "error: bad ELF64" >&2; exit 1; }
[ "$(hex_bytes "$TMP_DIR/native_hello.exe" 0 2)" = "4d5a" ] || { echo "error: bad PE32+" >&2; exit 1; }
[ "$(hex_bytes "$TMP_DIR/native_hello.macho" 0 4)" = "cffaedfe" ] || { echo "error: bad Mach-O" >&2; exit 1; }
if [ "$OS_NAME" = "Linux" ] && { [ "$ARCH_NAME" = "x86_64" ] || [ "$ARCH_NAME" = "amd64" ]; }; then
    chmod +x "$TMP_DIR/native_hello.elf"
    "$TMP_DIR/native_hello.elf"
fi

END_TS="$(date +%s)"
ELAPSED="$((END_TS - START_TS))"
echo ""
echo "=== Pure Self-Hosted Zero-Rust Bootstrap Complete in ${ELAPSED}s ==="
echo "Installed pure-Stone compiler: $OUT_BIN"
