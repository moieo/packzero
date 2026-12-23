# packzero local verification with a MinGW-w64 GCC toolchain.
# Usage: powershell -File run_mingw.ps1 -MinGWBin <mingw64\bin> -OutDir <dir>
param(
    [Parameter(Mandatory = $true)][string]$MinGWBin,
    [Parameter(Mandatory = $true)][string]$OutDir
)

$root = $PSScriptRoot
while (-not (Test-Path -LiteralPath (Join-Path $root "include\packzero.h"))) { $root = Split-Path -Parent $root }
$inc = Join-Path $root "include"
$gcc = Join-Path $MinGWBin "gcc.exe"
$gxx = Join-Path $MinGWBin "g++.exe"
$env:PATH = "$MinGWBin;$env:PATH"
New-Item -ItemType Directory -Path $OutDir -Force | Out-Null

$log = Join-Path $OutDir "mingw_tests.log"
$lines = New-Object System.Collections.Generic.List[string]
$fail = 0

function Step([string]$name) {
    $script:lines.Add("== $name")
}

# 1. Unit tests, -O2 -Werror.
Step "unit tests (-std=c99 -O2 -Wall -Wextra -Werror)"
& $gcc -std=c99 -O2 -DNDEBUG -Wall -Wextra -Werror -I"$inc" (Join-Path $root "src\packzero.c") (Join-Path $root "tests\test_packzero.c") -o (Join-Path $OutDir "test_packzero.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -ne 0) { $script:lines.Add("BUILD FAILED"); $fail++; }
else {
    $out = & (Join-Path $OutDir "test_packzero.exe") 2>&1
    $script:lines.Add(($out | Select-Object -Last 3) -join "`n")
    if ($LASTEXITCODE -ne 0) { $fail++ }
}

# 2. Strict C89 translation units.
Step "strict C89 (-std=c89 -pedantic-errors -Wdeclaration-after-statement)"
& $gcc -std=c89 -pedantic-errors -O2 -Wall -Wextra -Werror -Wdeclaration-after-statement -I"$inc" -c (Join-Path $root "src\packzero.c") -o (Join-Path $OutDir "strict_memcpy.o") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -ne 0) { $fail++ } else { $script:lines.Add("strict_c89_memcpy_ok") }
& $gcc -std=c89 -pedantic-errors -O2 -Wall -Wextra -Werror -Wdeclaration-after-statement -DPACKZERO_USE_LIBC_MEMCPY=0 -I"$inc" -c (Join-Path $root "src\packzero.c") -o (Join-Path $OutDir "strict_nolibc.o") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -ne 0) { $fail++ } else { $script:lines.Add("strict_c89_nolibc_ok") }

# 3. Feature matrix: full / minimal / 16-bit size / timestamp-only.
Step "config matrix"
& $gcc -std=c99 -O2 -DNDEBUG -Wall -Wextra -Werror -I"$inc" (Join-Path $root "src\packzero.c") (Join-Path $root "tests\test_config_matrix.c") -o (Join-Path $OutDir "matrix_full.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "matrix_full.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }
& $gcc -std=c99 -O2 -DNDEBUG -Wall -Wextra -Werror -I"$inc" -DPACKZERO_ENABLE_FLOAT=0 -DPACKZERO_ENABLE_FLOAT64=0 -DPACKZERO_ENABLE_INT64=0 -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=0 -DPACKZERO_ENABLE_ERROR_STRING=0 (Join-Path $root "src\packzero.c") (Join-Path $root "tests\test_config_matrix.c") -o (Join-Path $OutDir "matrix_min.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "matrix_min.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }
& $gcc -std=c99 -O2 -DNDEBUG -Wall -Wextra -Werror -I"$inc" -DPACKZERO_SIZE_TYPE=packzero_u16 -DEXPECT_SIZE16=1 (Join-Path $root "src\packzero.c") (Join-Path $root "tests\test_config_matrix.c") -o (Join-Path $OutDir "matrix_size16.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "matrix_size16.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }
& $gcc -std=c99 -O2 -DNDEBUG -Wall -Wextra -Werror -I"$inc" -DPACKZERO_ENABLE_EXT=0 -DPACKZERO_ENABLE_TIMESTAMP=1 (Join-Path $root "src\packzero.c") (Join-Path $root "tests\test_config_matrix.c") -o (Join-Path $OutDir "matrix_timestamp.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "matrix_timestamp.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }

# 4. C++ header inclusion check.
Step "C++ header check"
Set-Content -LiteralPath (Join-Path $OutDir "cpp_check.cpp") -Encoding ASCII -Value @'
#include "packzero.h"
int main(void) {
    packzero_writer w;
    unsigned char b[8];
    packzero_writer_init(&w, b, 8);
    packzero_write_nil(&w);
    return packzero_writer_error(&w);
}
'@
& $gxx -std=c++11 -Wall -Wextra -Werror -I"$inc" (Join-Path $OutDir "cpp_check.cpp") (Join-Path $OutDir "strict_memcpy.o") -o (Join-Path $OutDir "cpp_check.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { & (Join-Path $OutDir "cpp_check.exe"); $rc = $LASTEXITCODE; if ($rc -eq 0) { $script:lines.Add("cpp_header_ok") } else { $script:lines.Add("cpp_check exit=$rc"); $fail++ } } else { $fail++ }

# 5. Examples.
Step "examples"
& $gcc -std=c99 -O2 -Wall -Wextra -Werror -I"$inc" (Join-Path $root "src\packzero.c") (Join-Path $root "examples\simple.c") -o (Join-Path $OutDir "simple.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "simple.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }
& $gcc -std=c99 -O2 -Wall -Wextra -Werror -DPACKZERO_ENABLE_ERROR_STRING=1 -I"$inc" (Join-Path $root "src\packzero.c") (Join-Path $root "examples\telemetry_demo.c") -o (Join-Path $OutDir "telemetry_demo.exe") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) { $out = & (Join-Path $OutDir "telemetry_demo.exe") 2>&1; $script:lines.Add(($out | Select-Object -Last 2) -join "`n"); if ($LASTEXITCODE -ne 0) { $fail++ } } else { $fail++ }

# 6. Static + shared library from src/packzero.c.
Step "static/shared library"
& $gcc -std=c89 -pedantic -O2 -Wall -Wextra -Werror -I"$inc" -c (Join-Path $root "src\packzero.c") -o (Join-Path $OutDir "packzero_lib.o") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
if ($LASTEXITCODE -eq 0) {
    & (Join-Path $MinGWBin "ar.exe") rcs (Join-Path $OutDir "libpackzero.a") (Join-Path $OutDir "packzero_lib.o") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
    & $gcc -shared -o (Join-Path $OutDir "libpackzero.dll") (Join-Path $OutDir "packzero_lib.o") 2>&1 | ForEach-Object { $script:lines.Add("$_") }
    $script:lines.Add("libpackzero.a=" + (Test-Path (Join-Path $OutDir "libpackzero.a")) + " libpackzero.dll=" + (Test-Path (Join-Path $OutDir "libpackzero.dll")))
}

$script:lines.Add("FAILURES=$fail")
Set-Content -LiteralPath $log -Value $lines -Encoding UTF8
Get-Content -LiteralPath $log