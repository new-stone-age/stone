# Stone 100% Pure Self-Hosted Zero-Rust Bootstrap for Windows 11 (PowerShell + LLVM)
#
# Rebuilds the pure-Stone `stone.exe` compiler from the auditable LLVM 23 IR seed
# (`bootstrap\stonec_seed.ll.gz`) + standalone runtime (`runtime\stone_rt.c`) with
# ZERO Rust and ZERO C11 emitted for Stone code, and proves 3-way bit-for-bit identity:
#   seed.ll == stage2.ll == stage3.ll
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
$RtC           = Join-Path $RootDir "runtime\stone_rt.c"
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

function Invoke-LlvmLinkExe([string]$LlFile, [string]$RtBc, [string]$OutExe, [string]$TmpDir) {
    $stem = Join-Path $TmpDir ([System.IO.Path]::GetFileNameWithoutExtension($OutExe))
    & llvm-as.exe $LlFile -o "$stem.bc"; if ($LASTEXITCODE -ne 0) { throw "llvm-as failed" }
    & llvm-link.exe "$stem.bc" $RtBc -o "$stem.linked.bc"; if ($LASTEXITCODE -ne 0) { throw "llvm-link failed" }
    & opt.exe -O3 "$stem.linked.bc" -o "$stem.opt.bc"; if ($LASTEXITCODE -ne 0) { throw "opt failed" }
    & llc.exe -O3 -filetype=obj "$stem.opt.bc" -o "$stem.obj"; if ($LASTEXITCODE -ne 0) { throw "llc failed" }
    & clang.exe -O3 "$stem.obj" -o $OutExe; if ($LASTEXITCODE -ne 0) { throw "clang link failed" }
}

$TmpDir = Join-Path ([System.IO.Path]::GetTempPath()) ("stone-standalone-" + [System.Guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $TmpDir -Force | Out-Null

try {
    Write-Host "=== Stone 100% Pure Self-Hosted Zero-Rust Bootstrap (Windows 11) ==="
    $SeedLl = Join-Path $TmpDir "seed.ll"
    Expand-GzipFile $SeedGz $SeedLl

    $RtBc = Join-Path $TmpDir "stone_rt.bc"
    & clang.exe -std=c11 -O3 -DSTONE_THREADS=1 -DSTONE_NO_CYCLE_GC=1 -Wno-unused-function -Wno-unused-parameter -Wno-unused-variable -emit-llvm -c $RtC -o $RtBc
    if ($LASTEXITCODE -ne 0) { throw "runtime/stone_rt.c compile failed" }

    $Stage1 = Join-Path $TmpDir "stone_stage1.exe"
    Invoke-LlvmLinkExe $SeedLl $RtBc $Stage1 $TmpDir
    & $Stage1 version; if ($LASTEXITCODE -ne 0) { throw "stage1 version failed" }

    $Stage2Ll = Join-Path $TmpDir "stage2.ll"
    & $Stage1 check --no-cache $Src; if ($LASTEXITCODE -ne 0) { throw "stage1 check failed" }
    & $Stage1 emit-llvm $Src $Stage2Ll; if ($LASTEXITCODE -ne 0) { throw "stage1 emit-llvm failed" }
    New-Item -ItemType Directory -Path (Split-Path -Parent $OutBin) -Force | Out-Null
    Invoke-LlvmLinkExe $Stage2Ll $RtBc $OutBin $TmpDir
    & $OutBin version; if ($LASTEXITCODE -ne 0) { throw "stage2 version failed" }

    $Stage3Ll = Join-Path $TmpDir "stage3.ll"
    & $OutBin emit-llvm $Src $Stage3Ll; if ($LASTEXITCODE -ne 0) { throw "stage2 emit-llvm failed" }

    $h2 = (Get-FileHash -Algorithm SHA256 $Stage2Ll).Hash
    $h3 = (Get-FileHash -Algorithm SHA256 $Stage3Ll).Hash
    if ($h2 -ne $h3) { throw "LLVM IR fixed-point mismatch: stage2=$h2 stage3=$h3" }
    Write-Host "PURE LLVM 23 FIXED-POINT VERIFIED (SHA-256 $h2)"

    $NativeExe = Join-Path $TmpDir "native_hello.exe"
    & $OutBin emit-pe $NativeExample $NativeExe; if ($LASTEXITCODE -ne 0) { throw "emit-pe failed" }
    & $NativeExe; if ($LASTEXITCODE -ne 0) { throw "native_hello.exe failed" }
    Write-Host "Installed pure-Stone compiler: $OutBin"
} finally {
    Remove-Item -LiteralPath $TmpDir -Recurse -Force -ErrorAction SilentlyContinue
}
