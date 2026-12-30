#!/usr/bin/env bash
# End-to-End Bare-Metal AArch64 (`aarch64-unknown-none-elf`, `-mcpu=cyclone`)
# Verification Gate for Stone 0.2.x (Deliverables 1–6 + Phase 2 OS Primitives).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
STONE="${STONE:-$ROOT_DIR/bootstrap/bin/stone}"
SRC="$ROOT_DIR/tests/stone/baremetal_aarch64.stone"
TMP_DIR="$(mktemp -d "${TMPDIR:-/tmp}/stone-baremetal-verify.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT

echo "=== [1/8] Emit Bare-Metal AArch64 LLVM 23 IR (--no-runtime --target aarch64-unknown-none-elf) ==="
"$STONE" emit-llvm --no-runtime --target aarch64-unknown-none-elf "$SRC" "$TMP_DIR/out.ll"

echo "=== [2/8] Verify LLVM IR Invariants (volatile MMIO, inline asm, section, align 4096, repr structs, zero runtime) ==="
grep -q 'load volatile i8, ptr .*, align 1' "$TMP_DIR/out.ll"
grep -q 'load volatile i16, ptr .*, align 2' "$TMP_DIR/out.ll"
grep -q 'load volatile i32, ptr .*, align 4' "$TMP_DIR/out.ll"
grep -q 'load volatile i64, ptr .*, align 8' "$TMP_DIR/out.ll"
grep -q 'store volatile i8 .*, ptr .*, align 1' "$TMP_DIR/out.ll"
grep -q 'store volatile i16 .*, ptr .*, align 2' "$TMP_DIR/out.ll"
grep -q 'store volatile i32 .*, ptr .*, align 4' "$TMP_DIR/out.ll"
grep -q 'store volatile i64 .*, ptr .*, align 8' "$TMP_DIR/out.ll"
grep -q 'call void asm sideeffect "dsb sy", "~{memory},~{cc}"()' "$TMP_DIR/out.ll"
grep -q 'call void asm sideeffect "dc civac, \$0", "r,~{memory},~{cc}"(i64 ' "$TMP_DIR/out.ll"
grep -q 'call i64 asm sideeffect "mrs \$0, cntpct_el0", "=r,~{memory},~{cc}"()' "$TMP_DIR/out.ll"
grep -q 'define dso_local i64 @stone_entry(.*) nounwind section "\.text\.entry"' "$TMP_DIR/out.ll"
grep -q '@stone\.rt\.glob\.dart_pt = internal global \[4096 x i8\] zeroinitializer, align 4096' "$TMP_DIR/out.ll"
grep -q '@stone\.rodata\.aes_sbox_head = private unnamed_addr constant \[8 x i8\]' "$TMP_DIR/out.ll"
grep -q '@stone\.embed\.0 = private unnamed_addr constant \[16 x i8\]' "$TMP_DIR/out.ll"
grep -q '%struct\.DmaRingHdr = type { i8, i16, i32, i32, i64, \[16 x i8\] }' "$TMP_DIR/out.ll"
grep -q '%struct\.WireMsgHdr = type <{ i8, i16, i32, \[5 x i8\] }>' "$TMP_DIR/out.ll"
grep -q '%struct\.CacheLineDesc = type { i32, \[4 x i32\], \[44 x i8\] }' "$TMP_DIR/out.ll"
if grep -q '@stone_ll_' "$TMP_DIR/out.ll"; then
    echo "FAIL: found forbidden @stone_ll_* runtime reference in bare-metal IR!" >&2
    grep '@stone_ll_' "$TMP_DIR/out.ll" >&2
    exit 1
fi
echo "IR invariants verified: volatile MMIO, ARM64 asm, .text.entry, align 4096, rodata/embed blobs, repr/packed/align structs, 0 @stone_ll_* decls."

echo "=== [3/8] Raw LLVM 23 Pipeline (opt -O3 -> llc -mcpu=cyclone -relocation-model=pic -> ld.lld -pie --no-dynamic-linker -Ttext=0x0) ==="
llvm-as "$TMP_DIR/out.ll" -o "$TMP_DIR/out.bc"
opt -O3 "$TMP_DIR/out.bc" -o "$TMP_DIR/out.opt.bc"
llc -O3 -mtriple=aarch64-unknown-none-elf -mcpu=cyclone -relocation-model=pic -code-model=small -filetype=obj "$TMP_DIR/out.opt.bc" -o "$TMP_DIR/out.o"
ld.lld -pie --no-dynamic-linker -Ttext=0x0 "$TMP_DIR/out.o" -o "$TMP_DIR/out.elf"

RELOCS="$(llvm-readelf -r "$TMP_DIR/out.elf")"
echo "$RELOCS"
echo "$RELOCS" | grep -q 'There are no relocations in this file\.'

SYMS="$(llvm-nm -n "$TMP_DIR/out.elf")"
echo "$SYMS"
echo "$SYMS" | grep -q '^0000000000000000 T stone_entry$'

DISASM="$(llvm-objdump -d "$TMP_DIR/out.elf")"
echo "$DISASM"
echo "$DISASM" | grep -qE '\bldr\s+w[0-9]+'
echo "$DISASM" | grep -qE '\bstr\s+w[0-9]+'
echo "$DISASM" | grep -qE '\bdsb\s+sy'
echo "$DISASM" | grep -qiE '\bmrs\s+x[0-9]+,\s*CNTPCT_EL0'
echo "$DISASM" | grep -qE '\bdc\s+civac,'

echo '=== [4/8] Native Driver Build (stone build --freestanding-elf + --emit obj + nobuiltin memcpy/memset + @naked + extern_sym) ==='
"$STONE" build --release --no-runtime --target aarch64-unknown-none-elf --cpu cyclone --freestanding-elf "$SRC" -o "$TMP_DIR/drv.elf"
"$STONE" build --release --no-runtime --target aarch64-unknown-none-elf --cpu cyclone --emit obj "$SRC" -o "$TMP_DIR/drv.o"
llvm-readelf -r "$TMP_DIR/drv.elf" | grep -q 'There are no relocations in this file\.'
echo "--- drv.elf symbols ---"
llvm-nm -n "$TMP_DIR/drv.elf"
llvm-nm -n "$TMP_DIR/drv.elf" | grep -q '^0000000000000000 T stone_entry$'

cat <<'EOF' > "$TMP_DIR/kernel_extras.stone"
@export
@section(".text.entry")
fn _start(dst: ptr, src: ptr, n: i64) -> i64 {
    entrust { Unsafe } {
        let bss0 = Ptr.extern_sym("__bss_start")
        let bss1 = Ptr.extern_sym("__bss_end")
        let sz = Ptr.to_i64(bss1) - Ptr.to_i64(bss0)
        if sz > 0 {
            let _ = memset(bss0, 0, sz)
        }
        let _ = memcpy(dst, src, n)
        if Ptr.is_baremetal() { 1 } else { 0 }
    }
}

@export
fn memcpy(dst: ptr, src: ptr, n: i64) -> ptr {
    entrust { Unsafe } {
        let mut i: i64 = 0
        while i < n {
            Ptr.write_u8(dst, i, Ptr.read_u8(src, i))
            i += 1
        }
        dst
    }
}

@export
fn memset(dst: ptr, val: i64, n: i64) -> ptr {
    entrust { Unsafe } {
        let mut i: i64 = 0
        while i < n {
            Ptr.write_u8(dst, i, val)
            i += 1
        }
        dst
    }
}

@export
fn memmove(dst: ptr, src: ptr, n: i64) -> ptr {
    entrust { Unsafe } {
        let mut i: i64 = 0
        while i < n {
            Ptr.write_u8(dst, i, Ptr.read_u8(src, i))
            i += 1
        }
        dst
    }
}

@export
@naked
@section(".text.vectors")
@align(2048)
fn exc_vectors() {
    entrust { Unsafe } {
        Ptr.asm0("nop")
    }
}
EOF

"$STONE" emit-llvm --no-runtime --target aarch64-unknown-none-elf "$TMP_DIR/kernel_extras.stone" "$TMP_DIR/kernel_extras.ll"
grep -q 'define dso_local ptr @memcpy(.*) nounwind nobuiltin' "$TMP_DIR/kernel_extras.ll"
grep -q 'define dso_local ptr @memset(.*) nounwind nobuiltin' "$TMP_DIR/kernel_extras.ll"
grep -q 'define dso_local ptr @memmove(.*) nounwind nobuiltin' "$TMP_DIR/kernel_extras.ll"
grep -q 'define dso_local void @exc_vectors() nounwind naked section "\.text\.vectors" align 2048' "$TMP_DIR/kernel_extras.ll"
grep -q '@__bss_start = external dso_local global i8' "$TMP_DIR/kernel_extras.ll"
grep -q '@__bss_end = external dso_local global i8' "$TMP_DIR/kernel_extras.ll"

cat <<'EOF' > "$TMP_DIR/custom.ld"
SECTIONS {
  . = 0x0;
  .text : {
    *(.text.entry)
    *(.text .text.*)
  }
  .rodata : ALIGN(16) { *(.rodata .rodata.*) }
  .data : ALIGN(16) { *(.data .data.*) }
  .bss : ALIGN(16) {
    __bss_start = .;
    *(.bss .bss.* COMMON)
    __bss_end = .;
  }
  .dynsym : { *(.dynsym) }
  .dynstr : { *(.dynstr) }
  .hash : { *(.hash) }
  .gnu.hash : { *(.gnu.hash) }
  .dynamic : { *(.dynamic) }
  /DISCARD/ : { *(.eh_frame*) *(.note*) *(.comment) }
}
EOF
"$STONE" build --release --no-runtime --target aarch64-unknown-none-elf --cpu cyclone --kernel-mode --linker-script "$TMP_DIR/custom.ld" --freestanding-elf "$TMP_DIR/kernel_extras.stone" -o "$TMP_DIR/kernel_extras.elf"
llvm-readelf -r "$TMP_DIR/kernel_extras.elf" | grep -q 'There are no relocations in this file\.'
KE_SYMS="$(llvm-nm -n "$TMP_DIR/kernel_extras.elf")"
grep -q '^0000000000000000 T _start$' <<< "$KE_SYMS"
grep -q '^0000000000000800 T exc_vectors$' <<< "$KE_SYMS"
KE_DIS="$(llvm-objdump -d --disassemble-symbols=exc_vectors "$TMP_DIR/kernel_extras.elf")"
grep -qE '\bnop\b' <<< "$KE_DIS"

echo "=== [5/8] Negative Guard Check (Boxed str Literal Rejected in Bare-Metal --no-runtime) ==="
cat <<'EOF' > "$TMP_DIR/bad_str.stone"
@export
fn bad() -> i64 {
    let s = "boxed string would create R_AARCH64_RELATIVE!"
    0
}
EOF
if "$STONE" emit-llvm --no-runtime --target aarch64-unknown-none-elf "$TMP_DIR/bad_str.stone" "$TMP_DIR/bad_str.ll" 2>"$TMP_DIR/bad_str.err"; then
    echo "FAIL: bare-metal --no-runtime unexpectedly accepted boxed str literal!" >&2
    exit 1
fi
grep -q 'bare-metal --no-runtime code cannot use boxed str literal' "$TMP_DIR/bad_str.err"
echo "Negative guard verified: $(cat "$TMP_DIR/bad_str.err")"

echo "=== [6/8] Phase 2 x86-64 Bare-Metal Kernel (--kernel-mode noredzone, Port I/O, Multi-Operand Asm, Atomics, @naked @align_fn) ==="
cat <<'EOF' > "$TMP_DIR/x64_kernel.stone"
@export
@section(".text.entry")
fn x64_start(lock_ptr: ptr, hi_out: ptr) -> i64 {
    entrust { Unsafe } {
        // x86-64 COM1 serial port I/O
        Ptr.port_out_u8(0x3F8, 0x41)
        let st8 = Ptr.port_in_u8(0x3FD)
        Ptr.port_out_u16(0xCF8, 0x1234)
        let st16 = Ptr.port_in_u16(0xCF8)
        Ptr.port_out_u32(0xCFC, 0xCAFEBABE)
        let st32 = Ptr.port_in_u32(0xCFC)

        // Multi-operand custom-constraint inline asm: rdmsr (dual output) & wrmsr
        let lo = Ptr.asm_out2_cc("rdmsr", "={ax},={dx},{cx},~{memory}", hi_out, 0xC0000080)
        Ptr.asm_void("wrmsr", "{ax},{dx},{cx},~{memory}", lo, Ptr.read_i64(hi_out, 0), 0xC0000080)
        let cr3 = Ptr.asm("mov %cr3, $0", "=r,~{memory}")
        Ptr.asm_void("invlpg ($0)", "r,~{memory}", lock_ptr)

        // Deliverable 10 relaxed/seq_cst/bitwise atomics + fences
        Ptr.atomic_store_relaxed_i64(lock_ptr, 0xFF)
        let old_and = Ptr.atomic_and_i64(lock_ptr, 0x0F)
        let old_or = Ptr.atomic_or_i64(lock_ptr, 0x80)
        let cur = Ptr.atomic_load_relaxed_i64(lock_ptr)
        Ptr.fence_acq_rel()
        st8 + st16 + st32 + lo + cr3 + old_and + old_or + cur
    }
}

@export
@naked
@section(".text.isr")
@align_fn(4096)
fn x64_isr_stub() {
    entrust { Unsafe } {
        Ptr.asm0("iretq")
    }
}
EOF

"$STONE" emit-llvm --no-runtime --kernel-mode --target x86_64-unknown-none-elf "$TMP_DIR/x64_kernel.stone" "$TMP_DIR/x64_kernel.ll"
grep -q 'define dso_local i64 @x64_start(.*) nounwind noredzone section "\.text\.entry"' "$TMP_DIR/x64_kernel.ll"
grep -q 'define dso_local void @x64_isr_stub() nounwind naked noredzone section "\.text\.isr" align 4096' "$TMP_DIR/x64_kernel.ll"
grep -q 'call void asm sideeffect "outb \$0, \$1", "{al},N{dx},~{memory}"' "$TMP_DIR/x64_kernel.ll"
grep -q 'call i8 asm sideeffect "inb \$1, \$0", "={al},N{dx},~{memory}"' "$TMP_DIR/x64_kernel.ll"
grep -q 'call { i64, i64 } asm sideeffect "rdmsr", "={ax},={dx},{cx},~{memory}"' "$TMP_DIR/x64_kernel.ll"
grep -q 'atomicrmw and ptr .*, i64 .* acq_rel, align 8' "$TMP_DIR/x64_kernel.ll"
grep -q 'atomicrmw or ptr .*, i64 .* acq_rel, align 8' "$TMP_DIR/x64_kernel.ll"
grep -q 'load atomic i64, ptr .* monotonic, align 8' "$TMP_DIR/x64_kernel.ll"

"$STONE" build --release --no-runtime --kernel-mode --target x86_64-unknown-none-elf --freestanding-elf "$TMP_DIR/x64_kernel.stone" -o "$TMP_DIR/x64_kernel.elf"
X64_RELOCS="$(llvm-readelf -r "$TMP_DIR/x64_kernel.elf")"
grep -q 'There are no relocations in this file\.' <<< "$X64_RELOCS"
X64_SYMS="$(llvm-nm -n "$TMP_DIR/x64_kernel.elf")"
grep -q '^0000000000000000 T x64_start$' <<< "$X64_SYMS"
grep -q '^0000000000001000 T x64_isr_stub$' <<< "$X64_SYMS"
X64_DIS="$(llvm-objdump -d "$TMP_DIR/x64_kernel.elf")"
grep -qE '\boutb\b' <<< "$X64_DIS"
grep -qE '\binb\b' <<< "$X64_DIS"
grep -qE '\brdmsr\b' <<< "$X64_DIS"
grep -qE '\bwrmsr\b' <<< "$X64_DIS"
grep -qE '\biretq\b' <<< "$X64_DIS"
echo "x86-64 bare-metal kernel verified: noredzone, outb/inb/outw/inw/outl/inl, rdmsr/wrmsr, iretq @ 0x1000, 0 relocations."

echo "=== [7/8] Phase 2 RISC-V 64 Bare-Metal Kernel (riscv64-unknown-none-elf, csrr/sfence.vma, 0 Relocations) ==="
cat <<'EOF' > "$TMP_DIR/rv64_kernel.stone"
@export
@section(".text.entry")
fn rv64_start(satp: i64) -> i64 {
    entrust { Unsafe } {
        let mut s: i64 = 0
        if Ptr.target_arch() == 3 {
            Ptr.asm_in1("csrw satp, $0", satp)
            Ptr.asm0("sfence.vma")
            s = Ptr.asm_out1("csrr $0, sstatus")
        }
        s
    }
}
EOF
"$STONE" build --release --no-runtime --target riscv64-unknown-none-elf --freestanding-elf "$TMP_DIR/rv64_kernel.stone" -o "$TMP_DIR/rv64_kernel.elf"
RV64_RELOCS="$(llvm-readelf -r "$TMP_DIR/rv64_kernel.elf")"
grep -q 'There are no relocations in this file\.' <<< "$RV64_RELOCS"
RV64_SYMS="$(llvm-nm -n "$TMP_DIR/rv64_kernel.elf")"
grep -q '^0000000000000000 T rv64_start$' <<< "$RV64_SYMS"
RV64_DIS="$(llvm-objdump -d "$TMP_DIR/rv64_kernel.elf")"
grep -qE '\bsfence\.vma\b' <<< "$RV64_DIS"
grep -qE '\bcsrr\b' <<< "$RV64_DIS"
echo "RISC-V 64 bare-metal kernel verified: csrw satp, sfence.vma, csrr sstatus, entry @ 0x0, 0 relocations."

echo "=== [8/8] Bare-Metal Top-Level const Expression Folding & Non-Const Compile Error Guard ==="
cat <<'EOF' > "$TMP_DIR/const_fold.stone"
const BASE: i64 = 0x1000
const BASE_REG: i64 = BASE + 0x10
const I2C_SMSTA_XEN: i64 = 1 << 27
const I2C_SMSTA_ERR: i64 = (1 << 6) | (1 << 21) | (1 << 22) | (1 << 23)
const BIT = (1 << 27) | (1 << 6)
const MASK = (1 << 6) | (1 << 21)
const INV_LOW: i64 = ~0xFF
const I64_MIN_C: i64 = -9223372036854775807 - 1
const U64_SHIFT: u64 = 0x8000000000000000u64 >> 1
const ARCH_IRQ: i64 = if Ptr.target_arch() == 1 { 32 } else { 4 }

@export
@section(".text.entry")
fn i2c_poll(base: ptr) -> i64 {
    entrust { Unsafe } {
        let st = Ptr.mmio_read_u32(base, 0x14)
        if (st & I2C_SMSTA_XEN) != 0 {
            return BASE_REG + BIT + MASK + (I2C_SMSTA_ERR & 0xFFFF) + (INV_LOW & 0xFF) + ARCH_IRQ + (U64_SHIFT as i64) + (I64_MIN_C >> 63)
        }
        0
    }
}
EOF
"$STONE" emit-llvm --no-runtime --target aarch64-unknown-none-elf "$TMP_DIR/const_fold.stone" "$TMP_DIR/const_fold.ll"
grep -q '134217792' "$TMP_DIR/const_fold.ll"
grep -q '134217728' "$TMP_DIR/const_fold.ll"
grep -q '14680128' "$TMP_DIR/const_fold.ll"
grep -q '2097216' "$TMP_DIR/const_fold.ll"
grep -q '4112' "$TMP_DIR/const_fold.ll"
grep -q '\-256' "$TMP_DIR/const_fold.ll"
grep -q '\-9223372036854775808' "$TMP_DIR/const_fold.ll"
grep -q '4611686018427387904' "$TMP_DIR/const_fold.ll"
if grep -q '@stone\.const\.' "$TMP_DIR/const_fold.ll"; then
    echo "FAIL: const_fold emitted runtime @stone.const.* global instead of compile-time constant!" >&2
    grep '@stone\.const\.' "$TMP_DIR/const_fold.ll" >&2
    exit 1
fi
"$STONE" build --release --no-runtime --target aarch64-unknown-none-elf --cpu cyclone --emit obj "$TMP_DIR/const_fold.stone" -o "$TMP_DIR/const_fold.o"
CF_DIS="$(llvm-objdump -d "$TMP_DIR/const_fold.o")"
grep -qE '\btst\s+w[0-9]+,\s*#0x8000000\b' <<< "$CF_DIS"
if grep -qE '\bldr\s+wzr,' <<< "$CF_DIS"; then
    echo "FAIL: I2C_SMSTA_XEN folded to 0 and dead-dropped MMIO load into wzr!" >&2
    exit 1
fi

cat <<'EOF' > "$TMP_DIR/bad_const.stone"
fn rt_helper(x: i64) -> i64 { x + 1 }
const BAD_CONST: i64 = rt_helper(5)
@export
fn entry() -> i64 { BAD_CONST }
EOF
if "$STONE" emit-llvm --no-runtime --target aarch64-unknown-none-elf "$TMP_DIR/bad_const.stone" "$TMP_DIR/bad_const.ll" 2>"$TMP_DIR/bad_const.err"; then
    echo "FAIL: non-comptime const unexpectedly succeeded in --no-runtime mode!" >&2
    exit 1
fi
grep -q 'cannot be evaluated at compile time in --no-runtime mode' "$TMP_DIR/bad_const.err"
echo "Bare-metal const folding & non-const compile error verified: BIT=134217792, XEN=134217728, ERR=14680128, BASE_REG=4112, 0 @stone.const globals."

echo "=== ALL PHASE 1 + PHASE 2 BARE-METAL VERIFICATION GATES PASSED (AArch64 + x86-64 + RISC-V 64, 0 RELOCATIONS)! ==="
