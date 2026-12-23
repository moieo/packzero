# Build bench_compare.exe (packzero vs mpack vs msgpack-c vs CMP vs CWPack) with a MinGW-w64 GCC toolchain.
# Usage: powershell -File build_bench_mingw.ps1 -MinGWBin <mingw64\bin> -OutDir <dir>
param(
    [Parameter(Mandatory = $true)][string]$MinGWBin,
    [Parameter(Mandatory = $true)][string]$OutDir
)

$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
# Comparison baselines are not bundled with the repository; default to <repo parent>\third_party.
if ($env:PACKZERO_BASELINES) { $tp = $env:PACKZERO_BASELINES } else { $tp = Join-Path (Split-Path -Parent $root) "third_party" }
if (-not (Test-Path -LiteralPath (Join-Path $tp "mpack\src\mpack.h"))) {
    Write-Output "BASELINES_MISSING=1 ($tp)"
    Write-Output "Place mpack 1.1, CMP 20, CWPack 1.4 and msgpack-c 8.0 there, or set PACKZERO_BASELINES."
    exit 2
}
$gcc = Join-Path $MinGWBin "gcc.exe"
$env:PATH = "$MinGWBin;$env:PATH"
$bd = Join-Path $OutDir "bench"
New-Item -ItemType Directory -Path $bd -Force | Out-Null

$flags = @("-O2", "-DNDEBUG", "-fno-stack-protector")
$fail = 0

& $gcc @flags -I"$root\include" -c "$root\src\packzero.c" -o "$bd\packzero.o"; if ($LASTEXITCODE -ne 0) { $fail++ }
foreach ($f in @("mpack-common", "mpack-platform", "mpack-reader", "mpack-writer", "mpack-expect", "mpack-node")) {
    & $gcc @flags -I"$tp\mpack\src" -c "$tp\mpack\src\$f.c" -o "$bd\$f.o" 2>$null; if ($LASTEXITCODE -ne 0) { $fail++ }
}
& $gcc @flags -I"$tp\cmp" -c "$tp\cmp\cmp.c" -o "$bd\cmp.o"; if ($LASTEXITCODE -ne 0) { $fail++ }
& $gcc @flags -I"$tp\CWPack\src" -c "$tp\CWPack\src\cwpack.c" -o "$bd\cwpack.o"; if ($LASTEXITCODE -ne 0) { $fail++ }
foreach ($f in @("objectc", "unpack", "version", "vrefbuffer", "zone")) {
    & $gcc @flags -I"$tp\msgpack-c\include" -c "$tp\msgpack-c\src\$f.c" -o "$bd\mp_$f.o" 2>$null; if ($LASTEXITCODE -ne 0) { $fail++ }
}
& $gcc @flags -std=gnu99 -I"$root\include" -I"$tp\mpack\src" -I"$tp\cmp" -I"$tp\CWPack\src" -I"$tp\msgpack-c\include" -c "$root\bench\bench_compare.c" -o "$bd\bench_compare.o" 2>$null; if ($LASTEXITCODE -ne 0) { $fail++ }

$objs = Get-ChildItem "$bd\*.o" | Where-Object { $_.Name -ne "bench_compare.o" } | ForEach-Object { $_.FullName }
$wrap = @("-Wl,--wrap=malloc", "-Wl,--wrap=calloc", "-Wl,--wrap=realloc", "-Wl,--wrap=free")
& $gcc "$bd\bench_compare.o" @objs @wrap -o "$bd\bench_compare.exe"; if ($LASTEXITCODE -ne 0) { $fail++ }
Write-Output "BUILD_FAILURES=$fail"