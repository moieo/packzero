# packzero compile + code-size check with Keil MDK compilers: ARMCC 5.06u7 (AC5) and armclang 6.22 (AC6).
# Usage: powershell -File run_keil_arm.ps1
$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
$inc = Join-Path $root "include"
$src = Join-Path $root "src\packzero.c"
$out = Join-Path $root "build\verify\keil_arm"
New-Item -ItemType Directory -Path $out -Force | Out-Null
$log = Join-Path $out "keil_arm.log"
$L = New-Object System.Collections.Generic.List[string]

if ($env:KEIL_ROOT) { $keil = $env:KEIL_ROOT } else { $keil = "D:\Software\Keil_v5" }
$armcc = Join-Path $keil "ARM\ARM_Compiler_5.06u7\bin\armcc.exe"
$fromelf5 = Join-Path $keil "ARM\ARM_Compiler_5.06u7\bin\fromelf.exe"
$armclang = Join-Path $keil "ARM\ARMCLANG\bin\armclang.exe"
$fromelf6 = Join-Path $keil "ARM\ARMCLANG\bin\fromelf.exe"
$ac6inc = Join-Path $keil "ARM\ARMCLANG\include"

function SizeOf([string]$tool, [string]$obj, [string]$label) {
    $res = & $tool --text -z $obj 2>&1 | Out-String
    $line = ($res -split "`r?`n" | Where-Object { $_ -match "\.o\s*$" } | Select-Object -First 1)
    if ($line) {
        $nums = ($line.Trim() -split "\s+") | Where-Object { $_ -match "^\d+$" }
        $script:L.Add(("{0}: code={1} inc_data={2} ro={3} rw={4} zi={5}" -f $label, $nums[0], $nums[1], $nums[2], $nums[3], $nums[4]))
    } else {
        $script:L.Add(("{0}: SIZE_PARSE_FAILED" -f $label))
    }
}

function RunStep([string]$label, [string]$exe, [string[]]$argList, [string]$obj, [string]$fromelf) {
    $script:L.Add("== $label")
    $res = & $exe @argList 2>&1 | Out-String
    $res = $res.Trim()
    if ($res -ne "") { $script:L.Add($res) }
    $script:L.Add("exit=$LASTEXITCODE")
    if ($LASTEXITCODE -eq 0 -and (Test-Path -LiteralPath $obj)) {
        SizeOf $fromelf $obj $label
    }
}

# --- ARMCC 5.06u7 (AC5): --c90, strict ANSI, warnings as errors ---
$ac5base = @("--c90", "--strict", "--thumb", "--diag_error=warning", "-I$inc", "-c", $src)

RunStep "armcc CM0+ -O2 (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M0plus", "-O2", "-o", "$out\ac5_cm0p_o2.o")) "$out\ac5_cm0p_o2.o" $fromelf5
RunStep "armcc CM0+ -O3 (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M0plus", "-O3", "-o", "$out\ac5_cm0p_o3.o")) "$out\ac5_cm0p_o3.o" $fromelf5
RunStep "armcc CM0+ -O2 -Ospace (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M0plus", "-O2", "-Ospace", "-o", "$out\ac5_cm0p_o2space.o")) "$out\ac5_cm0p_o2space.o" $fromelf5
RunStep "armcc CM0+ -O2 nolibc (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M0plus", "-O2", "-DPACKZERO_USE_LIBC_MEMCPY=0", "-o", "$out\ac5_cm0p_o2_nolibc.o")) "$out\ac5_cm0p_o2_nolibc.o" $fromelf5
RunStep "armcc CM0+ -O2 minimal cfg (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M0plus", "-O2", "-DPACKZERO_ENABLE_FLOAT=0", "-DPACKZERO_ENABLE_FLOAT64=0", "-DPACKZERO_ENABLE_INT64=0", "-DPACKZERO_ENABLE_EXT=0", "-DPACKZERO_ENABLE_TIMESTAMP=0", "-DPACKZERO_ENABLE_ERROR_STRING=0", "-o", "$out\ac5_cm0p_o2_min.o")) "$out\ac5_cm0p_o2_min.o" $fromelf5
RunStep "armcc CM3 -O2 (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M3", "-O2", "-o", "$out\ac5_cm3_o2.o")) "$out\ac5_cm3_o2.o" $fromelf5
RunStep "armcc CM4 -O3 (strict, werror)" $armcc ($ac5base + @("--cpu=Cortex-M4", "-O3", "-o", "$out\ac5_cm4_o3.o")) "$out\ac5_cm4_o3.o" $fromelf5

# --- armclang 6.22 (AC6): -std=c90, pedantic-errors, -Wall -Wextra -Werror ---
$ac6base = @("--target=arm-arm-none-eabi", "-mthumb", "-std=c90", "-pedantic-errors", "-Wall", "-Wextra", "-Werror", "-ffreestanding", "-fno-stack-protector", "-I$inc", "-isystem", $ac6inc, "-c", $src)

RunStep "armclang CM0+ -O2 (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m0plus", "-O2", "-o", "$out\ac6_cm0p_o2.o")) "$out\ac6_cm0p_o2.o" $fromelf6
RunStep "armclang CM0+ -Oz (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m0plus", "-Oz", "-o", "$out\ac6_cm0p_oz.o")) "$out\ac6_cm0p_oz.o" $fromelf6
RunStep "armclang CM0+ -O2 nolibc (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m0plus", "-O2", "-DPACKZERO_USE_LIBC_MEMCPY=0", "-o", "$out\ac6_cm0p_o2_nolibc.o")) "$out\ac6_cm0p_o2_nolibc.o" $fromelf6
RunStep "armclang CM0+ -Oz minimal cfg (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m0plus", "-Oz", "-DPACKZERO_ENABLE_FLOAT=0", "-DPACKZERO_ENABLE_FLOAT64=0", "-DPACKZERO_ENABLE_INT64=0", "-DPACKZERO_ENABLE_EXT=0", "-DPACKZERO_ENABLE_TIMESTAMP=0", "-DPACKZERO_ENABLE_ERROR_STRING=0", "-o", "$out\ac6_cm0p_oz_min.o")) "$out\ac6_cm0p_oz_min.o" $fromelf6
RunStep "armclang CM3 -O2 (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m3", "-O2", "-o", "$out\ac6_cm3_o2.o")) "$out\ac6_cm3_o2.o" $fromelf6
RunStep "armclang CM4 -O3 (c90 pedantic werror)" $armclang ($ac6base + @("-mcpu=cortex-m4", "-O3", "-o", "$out\ac6_cm4_o3.o")) "$out\ac6_cm4_o3.o" $fromelf6

# --- C++ header inclusion with armclang ---
$cpp = Join-Path $out "cpp_check.cpp"
Set-Content -LiteralPath $cpp -Encoding ASCII -Value @'
#include "packzero.h"
int main(void) {
    packzero_writer w;
    unsigned char b[8];
    packzero_writer_init(&w, b, 8);
    packzero_write_nil(&w);
    return packzero_writer_error(&w);
}
'@
RunStep "armclang C++ header (c++14)" $armclang @("--target=arm-arm-none-eabi", "-mthumb", "-mcpu=cortex-m0plus", "-std=c++14", "-Wall", "-Wextra", "-Werror", "-I$inc", "-isystem", $ac6inc, "-c", $cpp, "-o", "$out\ac6_cpp_check.o") "$out\ac6_cpp_check.o" $fromelf6

Set-Content -LiteralPath $log -Value $L -Encoding UTF8
Get-Content -LiteralPath $log