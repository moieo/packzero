# packzero compile + link check with Keil C51 and Keil C251.
# Usage: powershell -File run_keil_c51_c251.ps1
$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
$src = Join-Path $root "src\packzero.c"
$hdr = Join-Path $root "include\packzero.h"
$c51dir = Join-Path $root "build\verify\keil_c51"
$c251dir = Join-Path $root "build\verify\keil_c251"
$log = Join-Path $root "build\verify\keil_c51_c251.log"
New-Item -ItemType Directory -Path $c51dir -Force | Out-Null
New-Item -ItemType Directory -Path $c251dir -Force | Out-Null
$L = New-Object System.Collections.Generic.List[string]
if ($env:KEIL_ROOT) { $keil = $env:KEIL_ROOT } else { $keil = "D:\Software\Keil_v5" }
$smoke = Join-Path $root "scripts\windows\c51_smoke.c"

foreach ($d in @($c51dir, $c251dir)) {
    Copy-Item -LiteralPath $src -Destination (Join-Path $d "packzero.c") -Force
    Copy-Item -LiteralPath $hdr -Destination (Join-Path $d "packzero.h") -Force
}
Copy-Item -LiteralPath $smoke -Destination (Join-Path $c51dir "c51_smoke.c") -Force
Copy-Item -LiteralPath $smoke -Destination (Join-Path $c251dir "c251_smoke.c") -Force

function Show-Lst([string]$dir, [string]$label, [string]$pattern) {
    $res = Select-String -Path (Join-Path $dir "packzero.LST") -Pattern $pattern | ForEach-Object { $_.Line.Trim() }
    foreach ($r in $res) { $script:L.Add(("{0}: {1}" -f $label, $r)) }
}

# ---------------- Keil C51 ----------------
Push-Location $c51dir
$L.Add("== C51 SMALL model (default) compile packzero.c")
$o = & "$keil\C51\BIN\C51.exe" "packzero.c" 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
Show-Lst $c51dir "C51 SMALL module" "CODE SIZE|DATA SIZE|XDATA SIZE"

$L.Add("== C51 LARGE model compile packzero.c")
$o = & "$keil\C51\BIN\C51.exe" "packzero.c" LARGE 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
Show-Lst $c51dir "C51 LARGE module" "CODE SIZE|DATA SIZE|XDATA SIZE"

$L.Add("== C51 LARGE model compile + link smoke (BL51)")
$o = & "$keil\C51\BIN\C51.exe" "c51_smoke.c" LARGE 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
& "$keil\C51\BIN\BL51.exe" "packzero.obj,c51_smoke.obj" TO "c51_smoke_large" > "bl51_large.log" 2>&1
$link = Select-String -Path "bl51_large.log" -Pattern "Program Size|LINK/LOCATE RUN COMPLETE" | ForEach-Object { $_.Line.Trim() }
foreach ($r in $link) { $L.Add("C51 link: $r") }
Pop-Location

# ---------------- Keil C251 ----------------
Push-Location $c251dir
$L.Add("== C251 SMALL model (default) compile packzero.c")
$o = & "$keil\C251\BIN\C251.exe" "packzero.c" 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
Show-Lst $c251dir "C251 SMALL module" "code size|data size|xdata size|const size|ecode size"

$L.Add("== C251 LARGE model compile packzero.c")
$o = & "$keil\C251\BIN\C251.exe" "packzero.c" LARGE 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
Show-Lst $c251dir "C251 LARGE module" "code size|data size|xdata size|const size|ecode size"

$L.Add("== C251 LARGE model compile + link smoke (L251)")
$o = & "$keil\C251\BIN\C251.exe" "c251_smoke.c" LARGE 2>&1 | Out-String
$L.Add(($o.Trim() -split "`r?`n" | Select-Object -Last 2) -join " ")
& "$keil\C251\BIN\L251.exe" "packzero.obj,c251_smoke.obj" TO "c251_smoke_large" > "l251_large.log" 2>&1
$link = Select-String -Path "l251_large.log" -Pattern "Program Size|L251 RUN COMPLETE" | ForEach-Object { $_.Line.Trim() }
foreach ($r in $link) { $L.Add("C251 link: $r") }
Pop-Location

Set-Content -LiteralPath $log -Value $L -Encoding UTF8
Get-Content -LiteralPath $log