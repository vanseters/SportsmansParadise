@echo off
rem Builds Sportsman's Paradise 2 from your own CD image and puts SportsmansParadise2.exe next to the
rem collection's program, where the title menu finds it. The game is compiled from the source code
rem on the CD, which may not be shared, so it is never part of the downloads.
rem
rem   build-sp2.bat C:\path\to\SportsmansParadise.iso [folder that holds SportsmansParadise.exe]
rem
rem Needs Visual Studio 2022 (or its Build Tools) with "C++ Clang tools for Windows", and CMake.
setlocal
set ISO=%~f1
set DEST=%~2
if "%~1"=="" (
  echo usage: build-sp2.bat C:\path\to\SportsmansParadise.iso [folder of SportsmansParadise.exe]
  exit /b 1
)
cmake -S "%~dp0sp2" -B "%~dp0build-sp2" -G "Visual Studio 17 2022" -A x64 -T ClangCL -DSP2_EMBED=ON "-DSP2_DISC=%ISO%" || exit /b 1
cmake --build "%~dp0build-sp2" --config Release --parallel || exit /b 1
if "%DEST%"=="" set DEST=%~dp0build\Release
if not exist "%DEST%" mkdir "%DEST%"
copy /y "%~dp0build-sp2\Release\SportsmansParadise2.exe" "%DEST%\" || exit /b 1
echo Sportsman's Paradise 2 added to %DEST%
