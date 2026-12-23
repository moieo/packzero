# packzero compile + code-size check with SDCC.
# Usage: powershell -File run_sdcc.ps1
$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
$inc = Join-Path $root "include"
$src = Join-Path $root "src\packzero.c"
$out = Join-Path $root "build\verify\sdcc"
New-Item -ItemType Directory -Path $out -Force | Out-Null
$log = Join-Path $out "sdcc.log"
$L = New-Object System.Collections.Generic.List[string]
$fail = 0

if ($env:SDCC_EXE) {
    $sdcc = $env:SDCC_EXE
} else {
    $cmd = Get-Command "sdcc.exe" -ErrorAction SilentlyContinue
    if ($cmd) { $sdcc = $cmd.Source }
    elseif (Test-Path -LiteralPath "D:\Developer\C\sdcc-4.6.0\bin\sdcc.exe") {
        $sdcc = "D:\Developer\C\sdcc-4.6.0\bin\sdcc.exe"
    }
}
if (-not $sdcc -or -not (Test-Path -LiteralPath $sdcc)) {
    Set-Content -LiteralPath $log -Value "SDCC_NOT_FOUND"
    Get-Content -LiteralPath $log
    exit 2
}
$bin = Split-Path -Parent $sdcc
$env:PATH = $bin + ";" + $env:PATH
$L.Add("toolchain: " + ((& $sdcc -v 2>&1 | Out-String).Trim() -split "`r?`n" | Select-Object -First 1))

function AddCodeSize([string]$rel, [string]$label) {
    $line = Get-Content -LiteralPath $rel | Where-Object { $_ -match '^A CSEG size ([0-9A-Fa-f]+)' } | Select-Object -First 1
    if ($line -match '^A CSEG size ([0-9A-Fa-f]+)') {
        $n = [Convert]::ToInt32($Matches[1], 16)
        $script:L.Add(("{0}: code={1} bytes" -f $label, $n))
    } else {
        $script:L.Add(("{0}: CSEG_PARSE_FAILED" -f $label))
    }
}

function RunStep([string]$label, [string[]]$argList, [string]$rel) {
    $script:L.Add("== $label")
    $res = (& $sdcc @argList 2>&1 | Out-String).Trim()
    if ($res -ne "") { $script:L.Add($res) }
    $script:L.Add("exit=$LASTEXITCODE")
    if ($LASTEXITCODE -ne 0) { $script:fail++ }
    elseif ($rel -and (Test-Path -LiteralPath $rel)) {
        AddCodeSize $rel $label
    }
}

# --- 8051 mcs51, strict C89, warnings as errors, LARGE model ---
$m51 = @("-mmcs51", "--std=c90", "--model-large", "--stack-auto", "--opt-code-size", "--Werror", "--disable-warning=110", "--disable-warning=126", "-I$inc")
RunStep "mcs51 LARGE full (c90 werror)" ($m51 + @("-c", $src, "-o", "$out\mcs51_full.rel")) "$out\mcs51_full.rel"
RunStep "mcs51 LARGE nolibc (c90 werror)" ($m51 + @("-DPACKZERO_USE_LIBC_MEMCPY=0", "-c", $src, "-o", "$out\mcs51_nolibc.rel")) "$out\mcs51_nolibc.rel"
RunStep "mcs51 LARGE minimal cfg (c90 werror)" ($m51 + @("-DPACKZERO_ENABLE_FLOAT=0", "-DPACKZERO_ENABLE_FLOAT64=0", "-DPACKZERO_ENABLE_INT64=0", "-DPACKZERO_ENABLE_EXT=0", "-DPACKZERO_ENABLE_TIMESTAMP=0", "-DPACKZERO_ENABLE_ERROR_STRING=0", "-c", $src, "-o", "$out\mcs51_minimal.rel")) "$out\mcs51_minimal.rel"

# --- no-libc object has no memcpy reference ---
$L.Add("== undefined symbols")
$nm = Join-Path $bin "sdnm.exe"
$fullU = (& $nm "$out\mcs51_full.rel" 2>&1 | Out-String).Trim()
$noU = (& $nm "$out\mcs51_nolibc.rel" 2>&1 | Out-String).Trim()
$L.Add("mcs51 nolibc memcpy_ref=" + [int]([bool]($noU -match '_memcpy')))
$L.Add("mcs51 full memcpy_ref=" + [int]([bool]($fullU -match '_memcpy')))

# --- compile smoke + link with BL51 equivalent via sdld (LARGE + stack-auto) ---
$smokeSrc = Join-Path $out "sdcc_smoke.c"
Copy-Item -LiteralPath (Join-Path $root "scripts\windows\c51_smoke.c") -Destination $smokeSrc -Force
RunStep "mcs51 smoke compile" ($m51 + @("-c", $smokeSrc, "-o", "$out\smoke.rel")) $null
$L.Add("== mcs51 LARGE link smoke")
$res = (& $sdcc @("-mmcs51", "--model-large", "--stack-auto", "--opt-code-size", "$out\mcs51_full.rel", "$out\smoke.rel", "-o", "$out\smoke.ihx") 2>&1 | Out-String).Trim()
if ($res -ne "") { $L.Add($res) }
$L.Add("exit=$LASTEXITCODE")
if ($LASTEXITCODE -ne 0) { $fail++ }
else {
    $mem = Get-Content -LiteralPath "$out\smoke.mem"
    $rom = ($mem | Where-Object { $_ -match 'ROM/EPROM/FLASH|CSEG' } | ForEach-Object { $_.Trim() }) -join " | "
    $L.Add("link_mem: " + $rom)
}

# --- other SDCC targets: compile-only compatibility ---
RunStep "z80 full (c90 werror)" @("-mz80", "--std=c90", "--opt-code-size", "--Werror", "--disable-warning=110", "--disable-warning=126", "-I$inc", "-c", $src, "-o", "$out\z80_full.rel") $null
RunStep "stm8 full (c90 werror)" @("-mstm8", "--std=c90", "--opt-code-size", "--Werror", "--disable-warning=110", "--disable-warning=126", "-I$inc", "-c", $src, "-o", "$out\stm8_full.rel") $null

# --- examples ---
RunStep "examples/simple.c compile (mcs51)" ($m51 + @("-c", "$root\examples\simple.c", "-o", "$out\simple.rel")) $null

$L.Add("SDCC_RESULT," + $(if ($fail -eq 0) { "PASS" } else { "FAIL" }) + ",steps_failed=$fail")
Set-Content -LiteralPath $log -Value $L -Encoding UTF8
Get-Content -LiteralPath $log