@echo off
setlocal
cd /d "%~dp0"
if not defined VSINSTALLDIR call "%ProgramFiles%\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
python tools\validate.py || exit /b 1
where.exe cmake || exit /b 1
if not exist build\prefix\lib\cmake\spdlog\spdlogConfig.cmake (
 cmake -S build/spdlog -B build/logvs -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release -DSPDLOG_BUILD_EXAMPLE=OFF -DCMAKE_INSTALL_PREFIX=build/prefix || exit /b 1
 cmake --build build/logvs --target install --config Release -j 5 || exit /b 1
)
cmake -S . -B build/outvs -G "Visual Studio 17 2022" -A x64 -DCMAKE_BUILD_TYPE=Release || exit /b 1
cmake --build build/outvs --config Release -j 6 || exit /b 1
build\outvs\Release\RoadTests.exe || exit /b 1
python tools\pack.py || exit /b 1
