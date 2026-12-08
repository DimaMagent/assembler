@echo off
setlocal

if not exist "build" mkdir "build"

echo [1/4] Compiling assembler...
g++ -std=c++17 -Wall -Wextra -pedantic src/main.cpp -o build/assembler.exe
if errorlevel 1 (
    echo [ERROR] Assembler compilation failed.
    pause
    exit /b %errorlevel%
)

echo [2/4] Compiling interpreter...
g++ -std=c++17 -Wall -Wextra -pedantic src/interpreter.cpp -o build/interpreter.exe
if errorlevel 1 (
    echo [ERROR] Interpreter compilation failed.
    pause
    exit /b %errorlevel%
)

echo [3/4] Assembling tests/popcnt_test.yaml...
build\assembler.exe tests\popcnt_test.yaml build\popcnt_test.bin
if errorlevel 1 (
    pause
    exit /b %errorlevel%
)

echo [4/4] Running interpreter on build/popcnt_test.bin (dump range 0:13)...
build\interpreter.exe build\popcnt_test.bin build\popcnt_dump.csv 0:13
if errorlevel 1 (
    pause
    exit /b %errorlevel%
)

echo.
echo --- Memory Dump (build/popcnt_dump.csv) ---
type build\popcnt_dump.csv
pause
endlocal