@echo off
setlocal

if not exist "build" mkdir "build"

echo [1/2] Compiling src/main.cpp...
g++ -std=c++17 -Wall -Wextra -pedantic src/main.cpp -o build/assembler.exe
if errorlevel 1 (
    echo [ERROR] Compilation failed with code %errorlevel%.
    pause
    exit /b %errorlevel%
)
echo [OK] Compiled build/assembler.exe

echo [2/2] Running assembler...
if "%~1"=="" (
    build\assembler.exe tests\spec_test.yaml build\output.bin --test
) else (
    build\assembler.exe %*
)

if errorlevel 1 (
    echo [ERROR] Assembler exited with code %errorlevel%.
)

if "%~1"=="" pause
endlocal