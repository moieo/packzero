# packzero compile + code-size check with RISC-V embedded GCC toolchains.
# Defaults to xPack GNU RISC-V Embedded GCC; also runs MounRiver WCH GCCs when present.
# Usage: powershell -File run_riscv.ps1
$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
$inc = Join-Path $root "include"
$src = Join-Path $root "src\packzero.c"
$out = Join-Path $root "build\verify\riscv"
New-Item -ItemType Directory -Path $out -Force | Out-Null
$log = Join-Path $out "riscv.log"
$L = New-Object System.Collections.Generic.List[string]
$fail = 0

if ($env:RISCV_GCC) {
    $gcc = $env:RISCV_GCC
} else {
    $cmd = Get-Command "riscv-none-elf-gcc.exe" -ErrorAction SilentlyContinue
    if ($cmd) { $gcc = $cmd.Source }
    elseif (Test-Path -LiteralPath "D:\Developer\Embed\xpack-riscv-none-elf-gcc-15.2.0-1\bin\riscv-none-elf-gcc.exe") {
        $gcc = "D:\Developer\Embed\xpack-riscv-none-elf-gcc-15.2.0-1\bin\riscv-none-elf-gcc.exe"
    }
}
if (-not $gcc -or -not (Test-Path -LiteralPath $gcc)) {
    Set-Content -LiteralPath $log -Value "RISC_V_GCC_NOT_FOUND"
    Get-Content -LiteralPath $log
    exit 2
}
$bin = Split-Path -Parent $gcc
$prefix = (Split-Path -Leaf $gcc) -replace 'gcc(\.exe)?$', ''
$sizeTool = Join-Path $bin ($prefix + "size.exe")
$nmTool = Join-Path $bin ($prefix + "nm.exe")
$gpp = Join-Path $bin ($prefix + "g++.exe")
$L.Add("toolchain: " + (& $gcc --version | Select-Object -First 1))

function AddSize([string]$obj, [string]$label, [string]$tool) {
    $res = & $tool $obj 2>&1 | Out-String
    $line = ($res -split "`r?`n" | Where-Object { $_ -match "^\s*\d+\s+\d+\s+\d+" } | Select-Object -First 1)
    if ($line) {
        $n = ($line.Trim() -split "\s+")
        $script:L.Add(("{0}: text={1} data={2} bss={3} total={4}" -f $label, $n[0], $n[1], $n[2], $n[3]))
    } else {
        $script:L.Add(("{0}: SIZE_PARSE_FAILED" -f $label))
    }
}

function RunStep([string]$label, [string]$exe, [string[]]$argList, [string]$obj, [string]$sizeExe) {
    $script:L.Add("== $label")
    $res = & $exe @argList 2>&1 | Out-String
    $res = $res.Trim()
    if ($res -ne "") { $script:L.Add($res) }
    $script:L.Add("exit=$LASTEXITCODE")
    if ($LASTEXITCODE -ne 0) { $script:fail++ }
    elseif ($obj -and (Test-Path -LiteralPath $obj)) {
        AddSize $obj $label $sizeExe
    }
}

# --- xPack GCC: strict C89, warnings as errors ---
$base = @("-std=c89", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-fno-stack-protector", "-I$inc", "-c", $src)

RunStep "xpack rv32imac -Os (c89 pedantic werror)" $gcc ($base + @("-Os", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_os.o")) "$out\rv32imac_os.o" $sizeTool
RunStep "xpack rv32imac -O2 (c89 pedantic werror)" $gcc ($base + @("-O2", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_o2.o")) "$out\rv32imac_o2.o" $sizeTool
RunStep "xpack rv32imac -O3 (c89 pedantic werror)" $gcc ($base + @("-O3", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_o3.o")) "$out\rv32imac_o3.o" $sizeTool
RunStep "xpack rv32imac -Os nolibc (c89 pedantic werror)" $gcc ($base + @("-Os", "-DPACKZERO_USE_LIBC_MEMCPY=0", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_os_nolibc.o")) "$out\rv32imac_os_nolibc.o" $sizeTool
RunStep "xpack rv32imac -Os minimal cfg (c89 pedantic werror)" $gcc ($base + @("-Os", "-DPACKZERO_ENABLE_FLOAT=0", "-DPACKZERO_ENABLE_FLOAT64=0", "-DPACKZERO_ENABLE_INT64=0", "-DPACKZERO_ENABLE_EXT=0", "-DPACKZERO_ENABLE_TIMESTAMP=0", "-DPACKZERO_ENABLE_ERROR_STRING=0", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_os_min.o")) "$out\rv32imac_os_min.o" $sizeTool
RunStep "xpack rv32imc -Os (c89 pedantic werror)" $gcc ($base + @("-Os", "-march=rv32imc_zicsr", "-mabi=ilp32", "-o", "$out\rv32imc_os.o")) "$out\rv32imc_os.o" $sizeTool
RunStep "xpack rv32ec -Os (c89 pedantic werror)" $gcc ($base + @("-Os", "-march=rv32ec_zicsr", "-mabi=ilp32e", "-o", "$out\rv32ec_os.o")) "$out\rv32ec_os.o" $sizeTool
RunStep "xpack rv64gc -Os (c89 pedantic werror)" $gcc ($base + @("-Os", "-march=rv64gc_zicsr", "-mabi=lp64d", "-o", "$out\rv64gc_os.o")) "$out\rv64gc_os.o" $sizeTool

# --- undefined symbols: full build needs libgcc soft-float helpers + memcpy; no-libc needs no libc ---
$L.Add("== undefined symbols")
$fullU = (& $nmTool -u "$out\rv32imac_os.o" 2>&1 | Out-String).Trim()
$noU = (& $nmTool -u "$out\rv32imac_os_nolibc.o" 2>&1 | Out-String).Trim()
$L.Add("rv32imac full: " + (($fullU -split "`r?`n" | ForEach-Object { $_.Trim() }) -join ", "))
$L.Add("rv32imac nolibc: " + (($noU -split "`r?`n" | ForEach-Object { $_.Trim() }) -join ", "))
$L.Add("nolibc_has_memcpy_ref=" + [int]([bool]($noU -match "memcpy")))

# --- stack usage (rv32imac -Os) ---
RunStep "xpack rv32imac -Os stack usage" $gcc ($base + @("-Os", "-fstack-usage", "-march=rv32imac_zicsr", "-mabi=ilp32", "-o", "$out\rv32imac_stack.o")) $null $sizeTool
$su = Join-Path $out "rv32imac_stack.su"
if (Test-Path -LiteralPath $su) {
    $rows = Get-Content -LiteralPath $su | Where-Object { $_ -match "`t" } | ForEach-Object {
        $p = $_ -split "`t"
        [pscustomobject]@{ Func = ($p[0] -replace '^.*:', ''); Bytes = [int]$p[1] }
    } | Sort-Object Bytes -Descending
    $top = $rows | Select-Object -First 1
    $L.Add("stack_max=$($top.Bytes) function=$($top.Func)")
}

# --- C++ header check + library sources cross-compile for rv32imac ---
$cpp = Join-Path $root "scripts\windows\cpp_check.cpp"
RunStep "xpack C++ header (c++11)" $gpp @("-std=c++11", "-Wall", "-Wextra", "-Werror", "-Os", "-march=rv32imac_zicsr", "-mabi=ilp32", "-I$inc", "-c", $cpp, "-o", "$out\cpp_check.o") "$out\cpp_check.o" $sizeTool

RunStep "xpack test_packzero.c compile" $gcc @("-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-march=rv32imac_zicsr", "-mabi=ilp32", "-I$inc", "-c", "$root\tests\test_packzero.c", "-o", "$out\test_packzero.o") "$out\test_packzero.o" $sizeTool
RunStep "xpack brute_test.c compile" $gcc @("-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-march=rv32imac_zicsr", "-mabi=ilp32", "-I$inc", "-c", "$root\tests\brute_test.c", "-o", "$out\brute_test.o") "$out\brute_test.o" $sizeTool
RunStep "xpack examples/simple.c compile" $gcc @("-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-march=rv32imac_zicsr", "-mabi=ilp32", "-I$inc", "-c", "$root\examples\simple.c", "-o", "$out\simple.o") "$out\simple.o" $sizeTool
RunStep "xpack examples/telemetry_demo.c compile" $gcc @("-std=c99", "-O2", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-march=rv32imac_zicsr", "-mabi=ilp32", "-I$inc", "-c", "$root\examples\telemetry_demo.c", "-o", "$out\telemetry_demo.o") "$out\telemetry_demo.o" $sizeTool

# --- bare-metal link smoke test: no libc, no startup files, libgcc only ---
$smoke = Join-Path $out "link_smoke.c"
Set-Content -LiteralPath $smoke -Encoding ASCII -Value @'
#include "packzero.h"
int main(void) {
    unsigned char buf[32];
    packzero_writer w;
    packzero_reader r;
    packzero_u32 v = 0;
    packzero_writer_init(&w, buf, (packzero_size_t)sizeof buf);
    packzero_write_uint(&w, 123456u);
    packzero_reader_init(&r, buf, packzero_writer_size(&w));
    packzero_read_uint(&r, &v);
    return (v == 123456u) ? 0 : 1;
}
'@
$L.Add("== bare-metal link smoke (rv32imac, -nostdlib -nostartfiles -lgcc, nolibc build)")
$res = & $gcc "-std=c89" "-pedantic-errors" "-Wall" "-Wextra" "-Werror" "-Os" "-ffreestanding" "-nostdlib" "-nostartfiles" "-Wl,-e,main" "-DPACKZERO_USE_LIBC_MEMCPY=0" "-march=rv32imac_zicsr" "-mabi=ilp32" "-I$inc" $src $smoke "-lgcc" "-o" "$out\link_smoke.elf" 2>&1 | Out-String
$res = $res.Trim()
if ($res -ne "") { $L.Add($res) }
$L.Add("exit=$LASTEXITCODE")
if ($LASTEXITCODE -ne 0) { $fail++ }
else {
    $elfU = (& $nmTool -u "$out\link_smoke.elf" 2>&1 | Out-String).Trim()
    $L.Add("link_smoke_undefined=" + (($elfU -split "`r?`n" | Where-Object { $_.Trim() -ne "" } | Measure-Object).Count))
    AddSize "$out\link_smoke.elf" "link_smoke.elf" $sizeTool
}

# --- MounRiver WCH toolchains (optional) ---
$wchBase = "D:\Software\MounRiver\MounRiver_Studio3\resources\app\resources\win32\components\WCH\Toolchain"
$wchRuns = @(
    @{ Dir = Join-Path $wchBase "RISC-V Embedded GCC\bin"; Exe = "riscv-none-embed-gcc.exe"; Name = "WCH GCC 8.2.0" },
    @{ Dir = Join-Path $wchBase "RISC-V Embedded GCC15\bin"; Exe = "riscv32-wch-elf-gcc.exe"; Name = "WCH GCC 15.2.0" }
)
foreach ($w in $wchRuns) {
    $wexe = Join-Path $w.Dir $w.Exe
    if (-not (Test-Path -LiteralPath $wexe)) { continue }
    $wprefix = $w.Exe -replace 'gcc(\.exe)?$', ''
    $wsize = Join-Path $w.Dir ($wprefix + "size.exe")
    $wver = (& $wexe --version | Select-Object -First 1)
    $major = if ($wver -match '(\d+)\.\d+\.\d+') { [int]$Matches[1] } else { 15 }
    $zicsr = if ($major -ge 12) { "_zicsr" } else { "" }
    $L.Add("toolchain: $($w.Name): $wver")
    foreach ($t in @(@{ A = "rv32imac$zicsr"; B = "ilp32"; T = "rv32imac" }, @{ A = "rv32ec$zicsr"; B = "ilp32e"; T = "rv32ec" })) {
        $obj = Join-Path $out ("wch" + $major + "_" + $t.T + "_os.o")
        RunStep "$($w.Name) $($t.T) -Os (c89 pedantic werror)" $wexe ($base + @("-Os", "-march=$($t.A)", "-mabi=$($t.B)", "-o", $obj)) $obj $wsize
    }
}

$L.Add("RISCV_RESULT," + $(if ($fail -eq 0) { "PASS" } else { "FAIL" }) + ",steps_failed=$fail")
Set-Content -LiteralPath $log -Value $L -Encoding UTF8
Get-Content -LiteralPath $log