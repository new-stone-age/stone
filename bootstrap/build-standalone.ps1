# Stone 100% Pure Self-Hosted Zero-Rust, Zero-C Bootstrap for Windows 11 (PowerShell + LLVM)
#
# Rebuilds the pure-Stone `stone.exe` compiler AND pure-Stone runtime (`runtime\rt.stone`)
# from the auditable LLVM 23 IR seeds (`bootstrap\stonec_seed.ll.gz` + `bootstrap\stone_rt_seed_windows.ll.gz`)
# with ZERO Rust and ZERO `.c` files in compiler or runtime, proving double bit-for-bit identity:
#   stage2.ll    == stage3.ll
#   stage2_rt.ll == stage3_rt.ll
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File bootstrap\build-standalone.ps1
#   powershell -ExecutionPolicy Bypass -File bootstrap\build-standalone.ps1 -OutPath C:\tools\stone.exe

[CmdletBinding()]
param(
    [string]$OutPath = ""
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RootDir   = (Resolve-Path (Join-Path $ScriptDir "..")).Path

$SeedGz        = Join-Path $RootDir "bootstrap\stonec_seed.ll.gz"
$RtSeedGz      = Join-Path $RootDir "bootstrap\stone_rt_seed_windows.ll.gz"
$TargetTriple  = "x86_64-pc-windows-msvc"
$RtSrc         = Join-Path $RootDir "runtime\rt.stone"
$Src           = Join-Path $RootDir "compiler-stone\main.stone"
$NativeExample = Join-Path $RootDir "compiler-stone\examples\native_hello.stone"
$OutBin        = if ([string]::IsNullOrWhiteSpace($OutPath)) { Join-Path $RootDir "bootstrap\bin\stone.exe" } else { $OutPath }

foreach ($t in @("clang.exe", "llvm-as.exe", "llvm-link.exe", "opt.exe", "llc.exe")) {
    if (-not (Get-Command $t -ErrorAction SilentlyContinue)) {
        throw "error: required LLVM tool '$t' not found on PATH"
    }
}

function Expand-GzipFile([string]$InGz, [string]$OutFile) {
    $inStream  = [System.IO.File]::OpenRead($InGz)
    $gzStream  = New-Object System.IO.Compression.GZipStream($inStream, [System.IO.Compression.CompressionMode]::Decompress)
    $outStream = [System.IO.File]::Create($OutFile)
    try { $gzStream.CopyTo($outStream) } finally { $outStream.Dispose(); $gzStream.Dispose(); $inStream.Dispose() }
}

function Invoke-LlvmLinkExe([string]$LlFile, [string]$RtLl, [string]$OutExe, [string]$TmpDir) {
    $stem = Join-Path $TmpDir ([System.IO.Path]::GetFileNameWithoutExtension($OutExe))
    & llvm-as.exe $LlFile -o "$stem.bc"; if ($LASTEXITCODE -ne 0) { throw "llvm-as compiler failed" }
    & llvm-as.exe $RtLl -o "$stem.rt.bc"; if ($LASTEXITCODE -ne 0) { throw "llvm-as runtime failed" }
    & llvm-link.exe "$stem.bc" "$stem.rt.bc" -o "$stem.linked.bc"; if ($LASTEXITCODE -ne 0) { throw "llvm-link failed" }
    & opt.exe -O3 "-mtriple=$TargetTriple" "$stem.linked.bc" -o "$stem.opt.bc"; if ($LASTEXITCODE -ne 0) { throw "opt failed" }
    & llc.exe -O3 "-mtriple=$TargetTriple" -filetype=obj "$stem.opt.bc" -o "$stem.obj"; if ($LASTEXITCODE -ne 0) { throw "llc failed" }
    & clang.exe -O3 "$stem.obj" "-Wl,/STACK:16777216" -lws2_32 -ladvapi32 -lcrypt32 -o $OutExe; if ($LASTEXITCODE -ne 0) { throw "clang link failed (exit=$LASTEXITCODE)" }
}

$TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("stone-standalone-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $TmpDir -Force | Out-Null

try {
    Write-Host "=== Stone 100% Pure Self-Hosted Zero-Rust, Zero-C Bootstrap (Windows 11) ==="
    $SeedLl   = Join-Path $TmpDir "seed.ll"
    $RtSeedLl = Join-Path $TmpDir "rt_seed.ll"
    Expand-GzipFile $SeedGz $SeedLl
    Expand-GzipFile $RtSeedGz $RtSeedLl

    $Stage1 = Join-Path $TmpDir "stone_stage1.exe"
    Invoke-LlvmLinkExe $SeedLl $RtSeedLl $Stage1 $TmpDir
    & $Stage1 version; if ($LASTEXITCODE -ne 0) { throw "stage1 version failed" }

    $Stage2RtLl = Join-Path $TmpDir "stage2_rt.ll"
    $Stage2Ll   = Join-Path $TmpDir "stage2.ll"
    & $Stage1 check --no-cache $Src; if ($LASTEXITCODE -ne 0) { throw ("stage1 check failed (exit={0} / 0x{1:X8})" -f $LASTEXITCODE, ([uint32]$LASTEXITCODE)) }
    & $Stage1 emit-llvm --no-runtime --target $TargetTriple $RtSrc $Stage2RtLl; if ($LASTEXITCODE -ne 0) { throw ("stage1 emit-llvm runtime failed (exit={0} / 0x{1:X8})" -f $LASTEXITCODE, ([uint32]$LASTEXITCODE)) }
    & $Stage1 emit-llvm --target $TargetTriple $Src $Stage2Ll; if ($LASTEXITCODE -ne 0) { throw ("stage1 emit-llvm failed (exit={0} / 0x{1:X8})" -f $LASTEXITCODE, ([uint32]$LASTEXITCODE)) }
    $OutDir = Split-Path -Parent $OutBin
    if (-not [string]::IsNullOrWhiteSpace($OutDir)) {
        New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    }
    Invoke-LlvmLinkExe $Stage2Ll $Stage2RtLl $OutBin $TmpDir
    if (([System.IO.Path]::GetFileName($OutBin)).ToLowerInvariant() -eq "stone.exe") {
        $StonecBin = if ([string]::IsNullOrWhiteSpace($OutDir)) { "stonec.exe" } else { Join-Path $OutDir "stonec.exe" }
        Copy-Item -LiteralPath $OutBin -Destination $StonecBin -Force
    }
    & $OutBin version; if ($LASTEXITCODE -ne 0) { throw "stage2 version failed" }

    $Stage3RtLl = Join-Path $TmpDir "stage3_rt.ll"
    $Stage3Ll   = Join-Path $TmpDir "stage3.ll"
    & $OutBin emit-llvm --no-runtime --target $TargetTriple $RtSrc $Stage3RtLl; if ($LASTEXITCODE -ne 0) { throw "stage2 emit-llvm runtime failed" }
    & $OutBin emit-llvm --target $TargetTriple $Src $Stage3Ll; if ($LASTEXITCODE -ne 0) { throw "stage2 emit-llvm failed" }

    $h2  = (Get-FileHash -Algorithm SHA256 $Stage2Ll).Hash
    $h3  = (Get-FileHash -Algorithm SHA256 $Stage3Ll).Hash
    $rh0 = (Get-FileHash -Algorithm SHA256 $RtSeedLl).Hash
    $rh2 = (Get-FileHash -Algorithm SHA256 $Stage2RtLl).Hash
    $rh3 = (Get-FileHash -Algorithm SHA256 $Stage3RtLl).Hash
    if ($h2 -ne $h3) { throw "Compiler LLVM IR fixed-point mismatch: stage2=$h2 stage3=$h3" }
    if ($rh2 -ne $rh3 -or $rh0 -ne $rh2) { throw "Runtime LLVM IR fixed-point mismatch: seed=$rh0 stage2=$rh2 stage3=$rh3" }
    Write-Host "DOUBLE 3-WAY PURE LLVM 23 FIXED-POINT VERIFIED (compiler=$h2, runtime=$rh2)"

    $NativeExe = Join-Path $TmpDir "native_hello.exe"
    & $OutBin emit-pe $NativeExample $NativeExe; if ($LASTEXITCODE -ne 0) { throw "emit-pe failed" }
    & $NativeExe; if ($LASTEXITCODE -ne 0) { throw "native_hello.exe failed" }
    Write-Host "Installed pure-Stone compiler: $OutBin"
} finally {
    Remove-Item -LiteralPath $TmpDir -Recurse -Force -ErrorAction SilentlyContinue
}
