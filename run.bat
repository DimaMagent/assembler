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

echo [3/4] Assembling tests/vector_popcnt.yaml...
build\assembler.exe tests\vector_popcnt.yaml build\vector_popcnt.bin
if errorlevel 1 (
    pause
    exit /b %errorlevel%
)

echo [4/4] Running interpreter on build/vector_popcnt.bin (dump range 0:4)...
build\interpreter.exe build\vector_popcnt.bin build\dump.csv 0:4
if errorlevel 1 (
    pause
    exit /b %errorlevel%
)

echo.
echo --- Memory Dump (build/dump.csv) ---
type build\dump.csv
pause
endlocal