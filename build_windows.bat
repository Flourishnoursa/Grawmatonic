@echo off
setlocal
cd /d "%~dp0"

echo ============================================
echo   Building Grawmatonic 1.0 (VST3, x64)
echo ============================================

where cmake >nul 2>nul
if errorlevel 1 (
    if exist "%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" (
        set "PATH=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
    ) else (
        echo CMake not found. Install Visual Studio 2022 with "Desktop development with C++".
        pause
        exit /b 1
    )
)

cmake -S . -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto fail

cmake --build build --config Release --parallel
if errorlevel 1 goto fail

echo.
echo BUILD OK
echo Plugin: %cd%\build\Grawmatonic_artefacts\Release\VST3\Grawmatonic.vst3
echo Copy it to: C:\Program Files\Common Files\VST3\
pause
exit /b 0

:fail
echo.
echo BUILD FAILED - send the first lines containing "error".
pause
exit /b 1
