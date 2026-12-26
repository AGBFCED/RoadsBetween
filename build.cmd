@echo off
setlocal
cd /d "%~dp0"
if not defined VSINSTALLDIR call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
python tools\validate.py || exit /b 1
where.exe cmake || exit /b 1
if not exist build\inflate.lib (
 pushd build
 cl /nologo /O2 /MD /TC /c zlib\adler32.c zlib\crc32.c zlib\inffast.c zlib\inflate.c zlib\inftrees.c zlib\uncompr.c zlib\zutil.c || exit /b 1
 lib /nologo /OUT:inflate.lib adler32.obj crc32.obj inffast.obj inflate.obj inftrees.obj uncompr.obj zutil.obj || exit /b 1
 popd
)
if not exist build\prefix\lib\cmake\spdlog\spdlogConfig.cmake (
 cmake -S build/spdlog -B build/logvs -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release -DSPDLOG_BUILD_EXAMPLE=OFF -DCMAKE_INSTALL_PREFIX=build/prefix || exit /b 1
 cmake --build build/logvs --target install --config Release -j 5 || exit /b 1
)
cmake -S . -B build/outvs -G "Visual Studio 17 2022" -A x64 -DRB_AE=OFF || exit /b 1
set "targets=outvs"
set "ae_args="
if /i "%~1"=="release" (
 cmake -S . -B build/outae -G "Visual Studio 17 2022" -A x64 -DRB_AE=ON || exit /b 1
 set "targets=outvs outae"
 set "ae_args=--ae build/outae"
)
for %%D in (%targets%) do (
 cmake --build build/%%D --config Release -j 6 || exit /b 1
 build\%%D\Release\RoadTests.exe || exit /b 1
)
python tools\pack.py %ae_args% || exit /b 1
