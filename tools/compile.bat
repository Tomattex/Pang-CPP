@echo off
rem Compiles one or more source files of the port without linking, to check
rem them for errors. Safe to run while other builds are going on: objects go
rem to a temporary folder, not to build\.
rem   tools\compile.bat src\game\intres.cpp [more files...]
setlocal
call "%~dp0vcenv.bat" || exit /b 1
cd /d "%~dp0.."
python "%~dp0compile_one.py" %*
