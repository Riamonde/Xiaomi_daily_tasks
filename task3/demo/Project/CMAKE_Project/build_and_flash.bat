@echo off
REM ================================================================
REM build_and_flash.bat  -  Build and flash task3
REM Adapter: CMSIS-DAP  |  Target: GD32F470ZK
REM ================================================================
setlocal
cd /d "%~dp0."

echo [BUILD] Configuring CMake...
cmake -G "MinGW Makefiles" -B build -S . -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake configuration failed!
    pause & exit /b 1
)

echo [BUILD] Compiling...
cmake --build build
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    pause & exit /b 1
)

echo [FLASH] Flashing build/task3.hex ...
openocd -f gd32f470zk.cfg -c "program build/task3.hex verify reset exit"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Flash failed! Is your debugger connected?
    pause & exit /b 1
)

echo [DONE] Build and flash succeeded!
pause