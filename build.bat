@echo off
REM Windows (MinGW-w64 g++ 9+ on PATH, e.g. from MSYS2): double-click this file
cd /d "%~dp0"
chcp 65001 >nul
if not exist build mkdir build
echo Compiling...
g++ -std=c++17 -O2 -Wall -Iinclude src\main.cpp src\parking\Pricing.cpp src\parking\AllocationStrategy.cpp src\parking\ParkingLot.cpp src\traffic\TrafficIntersection.cpp src\sim\Simulation.cpp src\sim\Benchmark.cpp src\sim\LiveView.cpp src\ui\Console.cpp src\ui\OperatorConsole.cpp -o smart_parking.exe -pthread
if errorlevel 1 (
  echo.
  echo Build failed. Is g++ installed and on PATH?  Try: g++ --version
  pause
  exit /b 1
)
smart_parking.exe
pause
