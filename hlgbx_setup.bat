@echo off
REM ============================================================
REM HLGbx docker setup script
REM ============================================================
setlocal
pushd "%~dp0"

echo Building Docker image 'hlps2-builder'...
set "ps2gl_source=%~1"
if not defined ps2gl_source set "ps2gl_source=..\ps2gl"
if not exist "%ps2gl_source%\CMakeLists.txt" (
    echo Usage: %~nx0 path\to\ps2gl
    popd
    exit /b 1
)
docker buildx build --load --build-context "ps2gl=%ps2gl_source%" -t hlps2-builder .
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
