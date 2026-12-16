@echo off
rem Rill launcher for Windows (Command Prompt and PowerShell).
rem Linux, macOS, WSL and Git Bash use the shell script called "rill" instead.
rem
rem   .\rill compile programs\demo.rill
rem
rem The first time (and whenever the compiler's source changes) it builds the
rem compiler into bin\rillc.exe, then passes all arguments through to it.
rem It needs only a C compiler (gcc, clang or cc).

setlocal

rem %~dp0 is this file's folder and ends in "\"; the "." and %%~fi remove that.
for %%i in ("%~dp0.") do set "RILL_HOME=%%~fi"
set "BIN=%RILL_HOME%\bin\rillc.exe"
set "BUILT_FROM=%RILL_HOME%\bin\built_from.txt"
set "NOW=%RILL_HOME%\bin\sources_now.txt"

call :find_c_compiler
if not defined CC goto no_c_compiler

rem Batch files cannot easily compare file dates, so we compare contents:
rem built_from.txt is a copy of all the source code the compiler was built from.
if not exist "%RILL_HOME%\bin" mkdir "%RILL_HOME%\bin"
type nul > "%NOW%"
for /r "%RILL_HOME%\compiler" %%f in (*.c *.h) do type "%%f" >> "%NOW%" 2>nul

if not exist "%BIN%" goto build
if not exist "%BUILT_FROM%" goto build
fc /b "%BUILT_FROM%" "%NOW%" >nul 2>&1
if errorlevel 1 goto build
goto run

:build
set "SOURCES="
for /r "%RILL_HOME%\compiler" %%f in (*.c) do call :add_source "%%f"
%CC% -std=c11 -I"%RILL_HOME%\compiler" -o "%BIN%" %SOURCES%
if errorlevel 1 exit /b 1
copy /y "%NOW%" "%BUILT_FROM%" >nul

:run
"%BIN%" %*
exit /b %errorlevel%

:add_source
set SOURCES=%SOURCES% %1
exit /b 0

rem Use CC if it is already set, otherwise the first compiler that works.
:find_c_compiler
if defined CC exit /b 0
for %%c in (gcc clang cc) do call :try_compiler %%c
exit /b 0

:try_compiler
if defined CC exit /b 0
%1 --version >nul 2>&1
if not errorlevel 1 set "CC=%1"
exit /b 0

:no_c_compiler
echo Rill needs a C compiler, and none was found. To install gcc, run: 1>&2
echo. 1>&2
echo     winget install BrechtSanders.WinLibs.POSIX.UCRT 1>&2
echo. 1>&2
echo then close this terminal (and VS Code), open it again, and retry. 1>&2
exit /b 1
