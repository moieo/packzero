@echo off
rem Build bench_compare.exe with MSVC x64. Usage: build_bench_msvc.bat <outdir>
setlocal
set OUT=%~1
set ROOT=%~dp0..\..
rem Comparison baselines are not bundled; default to <repo parent>\third_party.
if defined PACKZERO_BASELINES goto tp_override
set TP=%ROOT%\..\third_party
goto tp_ready
:tp_override
set TP=%PACKZERO_BASELINES%
:tp_ready
if exist "%TP%\mpack\src\mpack.h" goto tp_ok
echo BASELINES_MISSING: comparison baselines not found in %TP%
echo Place mpack 1.1, CMP 20, CWPack 1.4 and msgpack-c 8.0 there, or set PACKZERO_BASELINES.
exit /b 2
:tp_ok
if not defined VSDIR set VSDIR=D:\Software\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build
call "%VSDIR%\vcvars64.bat" >nul
if not exist "%OUT%\bench" mkdir "%OUT%\bench"
set BD=%OUT%\bench
set CFLAGS=/nologo /O2 /DNDEBUG /D_CRT_SECURE_NO_WARNINGS /wd4244 /wd4267 /wd4996 /wd4100 /wd4127 /wd4701 /wd4702 /wd4703 /wd4189 /wd4305 /wd4389 /wd4018 /wd4090 /wd4133 /wd4456 /wd4457 /wd4459 /wd4245 /wd4706
set INC=/I"%ROOT%\include" /I"%TP%\mpack\src" /I"%TP%\cmp" /I"%TP%\CWPack\src" /I"%TP%\msgpack-c\include"

cl /nologo %CFLAGS% /TC /c /I"%ROOT%\include" "%ROOT%\src\packzero.c" /Fo"%BD%\packzero.obj"
if errorlevel 1 goto fail
for %%f in (mpack-common mpack-platform mpack-reader mpack-writer mpack-expect mpack-node) do (
  cl /nologo %CFLAGS% /TC /c /I"%TP%\mpack\src" "%TP%\mpack\src\%%f.c" /Fo"%BD%\%%f.obj"
  if errorlevel 1 goto fail
)
cl /nologo %CFLAGS% /TC /c /I"%TP%\cmp" "%TP%\cmp\cmp.c" /Fo"%BD%\cmp.obj"
if errorlevel 1 goto fail
cl /nologo %CFLAGS% /TC /c /I"%TP%\CWPack\src" "%TP%\CWPack\src\cwpack.c" /Fo"%BD%\cwpack.obj"
if errorlevel 1 goto fail
for %%f in (objectc unpack version vrefbuffer zone) do (
  cl /nologo %CFLAGS% /TC /c /I"%TP%\msgpack-c\include" "%TP%\msgpack-c\src\%%f.c" /Fo"%BD%\mp_%%f.obj"
  if errorlevel 1 goto fail
)
cl /nologo %CFLAGS% /TC /FI"%~dp0msvc_bench_shim.h" %INC% /c "%ROOT%\bench\bench_compare.c" /Fo"%BD%\bench_compare.obj"
if errorlevel 1 goto fail
link /nologo /OUT:"%BD%\bench_compare.exe" "%BD%\*.obj"
if errorlevel 1 goto fail
echo MSVC_BENCH_BUILD_OK
exit /b 0
:fail
echo MSVC_BENCH_BUILD_FAILED
exit /b 1
endlocal