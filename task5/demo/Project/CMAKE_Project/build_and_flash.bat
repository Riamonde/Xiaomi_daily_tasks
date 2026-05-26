@echo off
REM ================================================================
REM build_and_flash.bat  -  Build and flash TASK5
REM Adapter: CMSIS-DAP  |  Target: GD32F470ZK (stm32f4x driver)
REM Requires cmake, ninja, arm-none-eabi-gcc, openocd in system PATH.
REM ================================================================
setlocal
cd /d "%~dp0."

echo [BUILD] Configuring CMake...
cmake -B build_task5_flash -S . -G "Ninja" -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] CMake configuration failed!
    pause & exit /b 1
)

echo [BUILD] Compiling...
cmake --build build_task5_flash
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Build failed!
    pause & exit /b 1
)

echo [FLASH] Flashing build_task5_flash\TASK5.hex ...
openocd -f gd32f470zk.cfg -c "program build_task5_flash/TASK5.hex verify reset exit"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Flash failed! Is your debugger connected?
    pause & exit /b 1
)

echo [DONE] Build and flash succeeded!
pause

