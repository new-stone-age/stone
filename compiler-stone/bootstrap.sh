#!/usr/bin/env bash
# Reproducible 8-Stage Pure Self-Hosted Zero-Rust LLVM 23 & Multi-Backend Bootstrap
# for the pure-Stone compiler (`compiler-stone/main.stone` v0.2.0).
#
# ZERO Rust, ZERO Cargo, ZERO C11 emitted for Stone code!
# Proves:
#   - Seed LLVM 23 IR -> Stage 1 -> Stage 2 -> Stage 3 3-way bit-for-bit fixed point
#     (`seed.ll == stage2.ll == stage3.ll`, 0 bytes diff)
#   - Stage 2 pure-Stone compiler passes ALL compiler & core regression test suites
#   - Stage 2 compiles 10-module `ports/stone-kicad` (CLI + FFI `.so` + C header)
#   - Stage 2 direct LLVM 23 -> WebAssembly (< 1 KB `.wasm`)
#   - Stage 2 direct zero-LLVM x86-64 ELF64 / PE32+ / Mach-O machine-code emission
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SEED_GZ="$ROOT_DIR/bootstrap/stonec_seed.ll.gz"
RT_C="$ROOT_DIR/runtime/stone_rt.c"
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
    local ll_file="$1" rt_bc="$2" out_bin="$3"
    local base="${out_bin}.tmp"
    "$LLVM_AS" "$ll_file" -o "${base}.bc"
    "$LLVM_LINK" "${base}.bc" "$rt_bc" -o "${base}.linked.bc"
    "$OPT" -O3 "${base}.linked.bc" -o "${base}.opt.bc"
    "$LLC" -O3 -filetype=obj -relocation-model=pic "${base}.opt.bc" -o "${base}.o"
    "$CC" -O3 "${base}.o" -lm -pthread -o "$out_bin"
    rm -f "${base}.bc" "${base}.linked.bc" "${base}.opt.bc" "${base}.o"
}

echo "=== [1/8] Pure LLVM 23 Seed -> Stage 1 (ZERO Rust, ZERO Cargo!) ==="
gzip -dc "$SEED_GZ" > "$TMP_DIR/seed.ll"
"$CC" -std=c11 -O3 -fPIC -DSTONE_THREADS=1 -DSTONE_NO_CYCLE_GC=1 \
    -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -Wno-unused-but-set-variable \
    -emit-llvm -c "$RT_C" -o "$TMP_DIR/stone_rt.bc"
link_llvm_exe "$TMP_DIR/seed.ll" "$TMP_DIR/stone_rt.bc" "$TMP_DIR/stone-stage1"
"$TMP_DIR/stone-stage1" version
"$TMP_DIR/stone-stage1"

echo ""
echo "=== [2/8] Stage 1 -> Stage 2 (Pure Self-Hosted LLVM 23 IR) ==="
"$TMP_DIR/stone-stage1" check --no-cache "$SRC"
"$TMP_DIR/stone-stage1" emit-llvm "$SRC" "$TMP_DIR/stage2.ll"
link_llvm_exe "$TMP_DIR/stage2.ll" "$TMP_DIR/stone_rt.bc" "$TMP_DIR/stone-stage2"
"$TMP_DIR/stone-stage2" version
"$TMP_DIR/stone-stage2"

echo ""
echo "=== [3/8] Stage 2 -> Stage 3 3-Way Bit-for-Bit LLVM 23 IR Fixed-Point Proof ==="
"$TMP_DIR/stone-stage2" check --no-cache "$SRC"
"$TMP_DIR/stone-stage2" emit-llvm "$SRC" "$TMP_DIR/stage3.ll"
diff -u "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll"
diff -u "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll"
sha256sum "$TMP_DIR/seed.ll" "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll"
echo "3-WAY PURE LLVM 23 FIXED-POINT VERIFIED: seed.ll == stage2.ll == stage3.ll (0 bytes diff)!"

echo ""
echo "=== [4/8] Stage 2 Pure-Stone Compiler & Core Regression Tests ==="
for t in \
    "$ROOT_DIR/compiler-stone/fmt.stone" \
    "$ROOT_DIR/compiler-stone/lint.stone" \
    "$ROOT_DIR/compiler-stone/lsp.stone" \
    "$ROOT_DIR/compiler-stone/driver.stone" \
    "$ROOT_DIR/compiler-stone/arm64.stone" \
    "$ROOT_DIR/compiler-stone/main.stone" \
    "$ROOT_DIR/tests/stone/core_language.stone" \
    "$ROOT_DIR/tests/stone/algebraic_effects.stone" \
    "$ROOT_DIR/tests/stone/crypto_tls_zstd.stone" \
    "$ROOT_DIR/tests/stone/memory_and_perf.stone" \
    "$ROOT_DIR/tests/stone/verify_models.stone"; do
    "$TMP_DIR/stone-stage2" test "$t"
done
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
echo "=== Pure Zero-Rust Bootstrap Complete (All 8 Stages Passed!) ==="
ls -lh "$TMP_DIR/stone-stage1" "$TMP_DIR/stone-stage2" "$TMP_DIR/stage2.ll" "$TMP_DIR/stage3.ll" "$TMP_DIR/stone-kicad-selfhosted" "$TMP_DIR/libstone_kicad_selfhosted.so" "$TMP_DIR/wasm_math.wasm" "$TMP_DIR/native_hello.elf"
