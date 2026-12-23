@echo off
rem packzero local verification with MSVC.
rem Usage: run_msvc.bat <x64|x86> <outdir>
setlocal
set ARCH=%~1
set OUT=%~2
set ROOT=%~dp0..\..
if not defined VSDIR set VSDIR=D:\Software\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build
if /I "%ARCH%"=="x64" (call "%VSDIR%\vcvars64.bat" >nul) else (call "%VSDIR%\vcvars32.bat" >nul)
if not exist "%OUT%" mkdir "%OUT%"
cl 2>&1 | findstr /C:"Version"
set FAIL=0

echo == unit tests (/std:c11 /O2 /W4 /WX; tests use K&R declarators so C4131 is expected)
cl /nologo /std:c11 /O2 /W4 /WX /wd4131 /DNDEBUG /I"%ROOT%\include" "%ROOT%\src\packzero.c" "%ROOT%\tests\test_packzero.c" /Fe:"%OUT%\test_packzero.exe" /Fo:"%OUT%\\"
if errorlevel 1 (echo BUILD FAILED & set FAIL=1) else ("%OUT%\test_packzero.exe" & if errorlevel 1 set FAIL=1)

echo == unit tests (/std:c17 /O2 /W4 /WX)
cl /nologo /std:c17 /O2 /W4 /WX /wd4131 /DNDEBUG /I"%ROOT%\include" "%ROOT%\src\packzero.c" "%ROOT%\tests\test_packzero.c" /Fe:"%OUT%\test_packzero_c17.exe" /Fo:"%OUT%\\"
if errorlevel 1 (echo BUILD FAILED & set FAIL=1) else ("%OUT%\test_packzero_c17.exe" & if errorlevel 1 set FAIL=1)

echo == legacy MSVC C mode (no /std, /O2 /W4 /WX)
cl /nologo /O2 /W4 /WX /wd4131 /DNDEBUG /I"%ROOT%\include" "%ROOT%\src\packzero.c" "%ROOT%\tests\test_packzero.c" /Fe:"%OUT%\test_packzero_legacy.exe" /Fo:"%OUT%\\"
if errorlevel 1 (echo BUILD FAILED & set FAIL=1) else ("%OUT%\test_packzero_legacy.exe" & if errorlevel 1 set FAIL=1)

echo == strict ANSI (/Za /W4 /WX /c on packzero.c only)
cl /nologo /Za /W4 /WX /O2 /I"%ROOT%\include" /c "%ROOT%\src\packzero.c" /Fo:"%OUT%\packzero_za.obj"
if errorlevel 1 set FAIL=1

echo == config matrix
cl /nologo /std:c11 /O2 /W4 /DNDEBUG /I"%ROOT%\include" "%ROOT%\src\packzero.c" "%ROOT%\tests\test_config_matrix.c" /Fe:"%OUT%\matrix_full.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\matrix_full.exe" & if errorlevel 1 set FAIL=1)
cl /nologo /std:c11 /O2 /W4 /DNDEBUG /I"%ROOT%\include" /DPACKZERO_ENABLE_FLOAT=0 /DPACKZERO_ENABLE_FLOAT64=0 /DPACKZERO_ENABLE_INT64=0 /DPACKZERO_ENABLE_EXT=0 /DPACKZERO_ENABLE_TIMESTAMP=0 /DPACKZERO_ENABLE_ERROR_STRING=0 "%ROOT%\src\packzero.c" "%ROOT%\tests\test_config_matrix.c" /Fe:"%OUT%\matrix_min.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\matrix_min.exe" & if errorlevel 1 set FAIL=1)
cl /nologo /std:c11 /O2 /W4 /DNDEBUG /I"%ROOT%\include" /DPACKZERO_SIZE_TYPE=packzero_u16 /DEXPECT_SIZE16=1 "%ROOT%\src\packzero.c" "%ROOT%\tests\test_config_matrix.c" /Fe:"%OUT%\matrix_size16.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\matrix_size16.exe" & if errorlevel 1 set FAIL=1)

echo == examples
cl /nologo /std:c11 /O2 /W4 /I"%ROOT%\include" "%ROOT%\src\packzero.c" "%ROOT%\examples\simple.c" /Fe:"%OUT%\simple.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\simple.exe" & if errorlevel 1 set FAIL=1)
cl /nologo /std:c11 /O2 /W4 /I"%ROOT%\include" /DPACKZERO_ENABLE_ERROR_STRING=1 "%ROOT%\src\packzero.c" "%ROOT%\examples\telemetry_demo.c" /Fe:"%OUT%\telemetry_demo.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\telemetry_demo.exe" & if errorlevel 1 set FAIL=1)

echo == static library (lib) + DLL
cl /nologo /std:c11 /O2 /W4 /WX /I"%ROOT%\include" /c "%ROOT%\src\packzero.c" /Fo:"%OUT%\packzero_lib.obj" >nul
if errorlevel 1 (set FAIL=1) else (
  lib /nologo /OUT:"%OUT%\packzero.lib" "%OUT%\packzero_lib.obj" >nul
  link /nologo /DLL /OUT:"%OUT%\packzero.dll" /IMPLIB:"%OUT%\packzero_implib.lib" "%OUT%\packzero_lib.obj" >nul
  echo packzero.lib + packzero.dll built
)

echo == C++ header check
cl /nologo /std:c++14 /W4 /WX /EHsc /I"%ROOT%\include" "%~dp0cpp_check.cpp" "%OUT%\packzero_lib.obj" /Fe:"%OUT%\cpp_check.exe" /Fo:"%OUT%\\" >nul
if errorlevel 1 (set FAIL=1) else ("%OUT%\cpp_check.exe" & if errorlevel 1 set FAIL=1)

echo MSVC_FAILURES=%FAIL%
endlocal