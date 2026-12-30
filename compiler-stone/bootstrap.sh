#!/usr/bin/env bash
# Reproducible 8-Stage Pure Self-Hosted Zero-Rust, Zero-C LLVM 23 & Multi-Backend Bootstrap
# for the pure-Stone compiler (`compiler-stone/main.stone`) AND pure-Stone runtime (`runtime/rt.stone`).
#
# ZERO Rust, ZERO Cargo, ZERO `.c` files in compiler or runtime!
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SEED_GZ="$ROOT_DIR/bootstrap/stonec_seed.ll.gz"
OS_NAME="$(uname -s)"
ARCH_NAME="$(uname -m)"
if [[ "$OS_NAME" == "Darwin" ]]; then
    if [[ "$ARCH_NAME" == "arm64" || "$ARCH_NAME" == "aarch64" ]]; then
        TARGET_TRIPLE="aarch64-apple-darwin"
        RT_SEED_GZ="$ROOT_DIR/bootstrap/stone_rt_seed_macos_arm64.ll.gz"
    else
        TARGET_TRIPLE="x86_64-apple-darwin"
        RT_SEED_GZ="$ROOT_DIR/bootstrap/stone_rt_seed_macos_x64.ll.gz"
    fi
else
    if [[ "$ARCH_NAME" == "aarch64" || "$ARCH_NAME" == "arm64" ]]; then
        TARGET_TRIPLE="aarch64-unknown-linux-gnu"
        RT_SEED_GZ="$ROOT_DIR/bootstrap/stone_rt_seed_linux_arm64.ll.gz"
    else
        TARGET_TRIPLE="x86_64-unknown-linux-gnu"
        RT_SEED_GZ="$ROOT_DIR/bootstrap/stone_rt_seed.ll.gz"
    fi
fi
RT_SRC="$ROOT_DIR/runtime/rt.stone"
SRC="$ROOT_DIR/compiler-stone/main.stone"
EXAMPLE="$ROOT_DIR/compiler-stone/examples/hello_cathedral.stone"
WASM_EXAMPLE="$ROOT_DIR/compiler-stone/examples/wasm_math.stone"
NATIVE_EXAMPLE="$ROOT_DIR/compiler-stone/examples/native_hello.stone"
KICAD_MAIN="$ROOT_DIR/ports/stone-kicad/src/main.stone"
KICAD_FFI="$ROOT_DIR/ports/stone-kicad/src/ffi.stone"
CC="${CC:-clang}"
LLVM_AS="${LLVM_AS:-llvm-as}"
LLVM_LINK="${LLVM_LINK:-llvm-link}"
OPT="${OPT:-opt}"
LLC="${LLC:-llc}"
WASM_LD="${WASM_LD:-wasm-ld}"

TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/stone-bootstrap.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

link_llvm_exe() {
    local ll_file="$1" rt_ll="$2" out_bin="$3"
    local base="${out_bin}.tmp"
    "$LLVM_AS" "$ll_file" -o "${base}.bc"
    "$LLVM_AS" "$rt_ll" -o "${base}.rt.bc"
    "$LLVM_LINK" "${base}.bc" "${base}.rt.bc" -o "${base}.linked.bc"
    "$OPT" -O3 -mtriple="$TARGET_TRIPLE" "${base}.linked.bc" -o "${base}.opt.bc"
    "$LLC" -O3 -mtriple="$TARGET_TRIPLE" -filetype=obj -relocation-model=pic "${base}.opt.bc" -o "${base}.o"
    "$CC" -O3 "${base}.o" -lm -pthread -o "$out_bin"
    rm -f "${base}.bc" "${base}.rt.bc" "${base}.linked.bc" "${base}.opt.bc" "${base}.o"
}

echo "=== [1/8] Pure LLVM 23 Seeds -> Stage 1 (ZERO Rust, ZERO C!) ==="
gzip -dc "$SEED_GZ" > "$TMP_DIR/seed.ll"
gzip -dc "$RT_SEED_GZ" > "$TMP_DIR/rt_seed.ll"
link_llvm_exe "$TMP_DIR/seed.ll" "$TMP_DIR/rt_seed.ll" "$TMP_DIR/stone-stage1"
"$TMP_DIR/stone-stage1" version
"$TMP_DIR/stone-stage1"

echo ""
echo "=== [2/8] Stage 1 -> Stage 2 (Pure Self-Hosted Compiler + Runtime LLVM 23 IR) ==="
"$TMP_DIR/stone-stage1" check --no-cache "$SRC"
"$TMP_DIR/stone-stage1" emit-llvm --no-runtime --target "$TARGET_TRIPLE" "$RT_SRC" "$TMP_DIR/stage2_rt.ll"
"$TMP_DIR/stone-stage1" emit-llvm --target "$TARGET_TRIPLE" "$SRC" "$TMP_DIR/stage2.ll"
link_llvm_exe "$TMP_DIR/stage2.ll" "$TMP_DIR/stage2_rt.ll" "$TMP_DIR/stone-stage2"
"$TMP_DIR/stone-stage2" version
"$TMP_DIR/stone-stage2"

echo ""
echo "=== [3/8] Stage 2 -> Stage 3 DOUBLE 3-Way Bit-for-Bit LLVM 23 IR Fixed-Point Proof ==="
"$TMP_DIR/stone-stage2" check --no-cache "$SRC"
"$TMP_DIR/stone-stage2" emit-llvm --no-runtime --target "$TARGET_TRIPLE" "$RT_SRC" "$TMP_DIR/stage3_rt.ll"
"$TMP_DIR/stone-stage2" emit-llvm --target "$TARGET_TRIPLE" "$SRC" "$TMP_DIR/stage3.ll"
diff -u "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll"
if [[ "$TARGET_TRIPLE" == "x86_64-unknown-linux-gnu" ]]; then
    diff -u "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll"
fi
diff -u "$TMP_DIR/stage2_rt.ll" "$TMP_DIR/stage3_rt.ll"
diff -u "$TMP_DIR/rt_seed.ll" "$TMP_DIR/stage2_rt.ll"
if command -v sha256sum >/dev/null 2>&1; then
    sha256sum "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll" "$TMP_DIR/rt_seed.ll" "$TMP_DIR/stage2_rt.ll" "$TMP_DIR/stage3_rt.ll"
elif command -v shasum >/dev/null 2>&1; then
    shasum -a 256 "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll" "$TMP_DIR/rt_seed.ll" "$TMP_DIR/stage2_rt.ll" "$TMP_DIR/stage3_rt.ll"
fi
echo "DOUBLE 3-WAY PURE LLVM 23 FIXED-POINT VERIFIED (0 bytes diff)!"

echo ""
echo "=== [4/8] Stage 2 Pure-Stone Compiler & Core Regression Tests ==="
for t in "$ROOT_DIR"/compiler-stone/*.stone; do
    [[ "$(basename "$t")" == "package.stone" ]] && continue
    "$TMP_DIR/stone-stage2" test "$t"
done
for t in "$ROOT_DIR"/tests/stone/*.stone; do
    "$TMP_DIR/stone-stage2" test "$t"
done
STONE="$TMP_DIR/stone-stage2" bash "$ROOT_DIR/tests/stone/baremetal_verify.sh"
"$TMP_DIR/stone-stage2" verify "$ROOT_DIR/tests/stone/verify_models.stone"

echo ""
echo "=== [5/8] Stage 2 Compiles & Runs Multi-File App via Direct LLVM 23 ==="
"$TMP_DIR/stone-stage2" build --release "$EXAMPLE" -o "$TMP_DIR/hello_cathedral"
"$TMP_DIR/hello_cathedral"

echo ""
echo "=== [6/8] Stage 2 Direct LLVM 23 -> Verified WebAssembly (< 1 KB) ==="
"$TMP_DIR/stone-stage2" build --emit wasm "$WASM_EXAMPLE" -o "$TMP_DIR/wasm_math.wasm"
MAGIC_HEX="$(od -An -tx1 -N4 "$TMP_DIR/wasm_math.wasm" | tr -d ' \n')"
WASM_BYTES="$(wc -c < "$TMP_DIR/wasm_math.wasm" | tr -d ' ')"
[[ "$MAGIC_HEX" == "0061736d" ]] || { echo "error: invalid wasm magic $MAGIC_HEX" >&2; exit 1; }
(( WASM_BYTES < 1024 )) || { echo "error: expected < 1024 B wasm, got $WASM_BYTES B" >&2; exit 1; }
echo "WASM32 VERIFIED: valid \\0asm header (0x$MAGIC_HEX), $WASM_BYTES bytes (< 1 KB)!"

echo ""
echo "=== [7/8] Stage 2 Direct Zero-LLVM x86-64 & ARM64 Codegen (ELF64 / PE32+ / Mach-O) ==="
env -i "$TMP_DIR/stone-stage2" emit-elf "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.elf"
env -i "$TMP_DIR/stone-stage2" emit-pe "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.exe"
env -i "$TMP_DIR/stone-stage2" emit-macho "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello.macho"
env -i "$TMP_DIR/stone-stage2" emit-arm64-elf "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello_arm64.elf"
env -i "$TMP_DIR/stone-stage2" emit-arm64-macho "$NATIVE_EXAMPLE" "$TMP_DIR/native_hello_arm64.macho"
[[ "$(od -An -tx1 -N4 "$TMP_DIR/native_hello.elf" | tr -d ' \n')" == "7f454c46" ]]
[[ "$(od -An -tx1 -N2 "$TMP_DIR/native_hello.exe" | tr -d ' \n')" == "4d5a" ]]
[[ "$(od -An -tx1 -N4 "$TMP_DIR/native_hello.macho" | tr -d ' \n')" == "cffaedfe" ]]
[[ "$(od -An -tx1 -N4 "$TMP_DIR/native_hello_arm64.elf" | tr -d ' \n')" == "7f454c46" ]]
[[ "$(od -An -tx1 -N4 "$TMP_DIR/native_hello_arm64.macho" | tr -d ' \n')" == "cffaedfe" ]]
if [[ "$(uname -s)" == "Linux" && ( "$(uname -m)" == "x86_64" || "$(uname -m)" == "amd64" ) ]]; then
    chmod +x "$TMP_DIR/native_hello.elf"
    "$TMP_DIR/native_hello.elf"
fi
if command -v qemu-aarch64-static >/dev/null 2>&1; then
    chmod +x "$TMP_DIR/native_hello_arm64.elf"
    echo "=== Live AArch64 Execution via qemu-aarch64-static ==="
    qemu-aarch64-static "$TMP_DIR/native_hello_arm64.elf"
fi

echo ""
echo "=== [8/8] Stage 2 Self-Hosted Compilation of 10-Module stone-kicad (CLI + FFI .so + C Header) ==="
"$TMP_DIR/stone-stage2" check --no-cache "$KICAD_MAIN"
"$TMP_DIR/stone-stage2" verify "$KICAD_MAIN"
"$TMP_DIR/stone-stage2" build --release --no-cycle-gc "$KICAD_MAIN" -o "$TMP_DIR/stone-kicad-selfhosted"
"$TMP_DIR/stone-stage2" build --release --no-cycle-gc --emit shared --emit-header "$TMP_DIR/stone_kicad_sh.h" "$KICAD_FFI" -o "$TMP_DIR/libstone_kicad_selfhosted.so"
"$CC" -std=c11 -Wall -Wextra -Werror -Wstrict-prototypes -fsyntax-only "$TMP_DIR/stone_kicad_sh.h"
"$TMP_DIR/stone-kicad-selfhosted" --version
python3 - "$TMP_DIR/libstone_kicad_selfhosted.so" <<'PY'
import ctypes, sys
lib = ctypes.CDLL(sys.argv[1])
lib.stone_kicad_abi_version.restype = ctypes.c_int64
lib.stone_kicad_bench_drc_synthetic.argtypes = [ctypes.c_int64, ctypes.c_int64]
lib.stone_kicad_bench_drc_synthetic.restype = ctypes.c_int64
abi = lib.stone_kicad_abi_version()
v1 = lib.stone_kicad_bench_drc_synthetic(200, 1)
v4 = lib.stone_kicad_bench_drc_synthetic(200, 4)
assert abi == 100200 and v1 == 4 and v4 == 4
print(f"SELF-HOSTED FFI VERIFIED: libstone_kicad_selfhosted.so (abi={abi}, 1T={v1}, 4T={v4})")
PY

echo ""
echo "=== Pure Zero-Rust, Zero-C Bootstrap Complete (All 8 Stages Passed!) ==="
ls -lh "$TMP_DIR/stone-stage1" "$TMP_DIR/stone-stage2" "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll" "$TMP_DIR/stage2_rt.ll" "$TMP_DIR/stage3_rt.ll" "$TMP_DIR/stone-kicad-selfhosted" "$TMP_DIR/libstone_kicad_selfhosted.so" "$TMP_DIR/wasm_math.wasm" "$TMP_DIR/native_hello.elf"
