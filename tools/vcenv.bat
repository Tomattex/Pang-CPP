@echo off
rem Sets up the MSVC x64 environment and puts CMake/Ninja on the PATH.
rem Called by build.bat and tools\compile.bat.
set "VCVARS="

rem A build folder already configured keeps its Visual Studio: one version's
rem compiler with another's headers does not compile.
set "CACHED_CL="
set "CMAKE_CACHE=%~dp0..\build\CMakeCache.txt"
if exist "%CMAKE_CACHE%" for /f "tokens=1,* delims==" %%a in ('findstr /b /c:"CMAKE_CXX_COMPILER:" "%CMAKE_CACHE%"') do set "CACHED_CL=%%b"
if not defined CACHED_CL goto :latest
set "CACHED_CL=%CACHED_CL:/=\%"
for /f "tokens=1 delims=|" %%r in ("%CACHED_CL:\VC\Tools\=|%") do set "VCVARS=%%r\VC\Auxiliary\Build\vcvars64.bat"
if exist "%VCVARS%" goto :found
set "VCVARS="

:latest
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :scan
for /f "usebackq tokens=*" %%i in (`call "%%VSWHERE%%" -all -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
if defined VCVARS if exist "%VCVARS%" goto :found

:scan
set "VCVARS="
for %%v in (2022 2019 2017) do for %%e in (BuildTools Community Professional Enterprise) do call :try "%ProgramFiles%\Microsoft Visual Studio\%%v\%%e"
for %%v in (2022 2019 2017) do for %%e in (BuildTools Community Professional Enterprise) do call :try "%ProgramFiles(x86)%\Microsoft Visual Studio\%%v\%%e"
if defined VCVARS goto :found
echo No se encontro Visual Studio con herramientas de C++.
exit /b 1

:try
if defined VCVARS exit /b 0
if exist "%~1\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%~1\VC\Auxiliary\Build\vcvars64.bat"
exit /b 0

:found
call "%VCVARS%" >nul || exit /b 1

rem "pip install --user cmake ninja" leaves them in Python's user Scripts folder.
where cmake >nul 2>nul && where ninja >nul 2>nul && exit /b 0
for /f "usebackq tokens=*" %%i in (`python -c "import sysconfig; print(sysconfig.get_path('scripts', 'nt_user'))"`) do set "PATH=%%i;%PATH%"
where cmake >nul 2>nul && exit /b 0
echo No se encontro CMake. Instalalo con: pip install --user cmake ninja
exit /b 1
