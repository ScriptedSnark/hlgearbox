@echo off
REM ============================================================
REM HLGbx docker setup script
REM ============================================================
setlocal
pushd "%~dp0"

echo Building Docker image 'hlps2-builder'...
docker build -t hlps2-builder .
if errorlevel 1 (
    echo Docker build failed with exit code %errorlevel%.
    popd
    endlocal
    exit /b %errorlevel%
)

echo Docker image build done.
popd
endlocal
exit /b 0
