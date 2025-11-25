@echo off
REM ============================================================
REM HLGbx build with docker script
REM ============================================================

setlocal
pushd "%~dp0"

REM Build
echo Building...
docker run --rm -v ".:/home/src" hlps2-builder make clean all

REM Return
set "ERR=%ERRORLEVEL%"
popd
exit /b %ERR%

endlocal