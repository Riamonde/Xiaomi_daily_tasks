@echo off
REM ================================================================
REM build_and_flash.bat  -  Build and flash TASK4
REM ================================================================
setlocal
cd /d "%~dp0."

echo [TIP] Please make sure this project is in an English path, e.g. D:\u1p\task4
echo [CLEAN] Removing old build directory...
if exist build rmdir /s /q build

echo [BUILD] Configuring CMake...
cmake -B build -S . -G "Ninja" -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake -DCMAKE_BUILD_TYPE=Release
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

echo [FLASH] Flashing build\TASK4.hex ...
openocd -f gd32f470zk.cfg -c "program build/TASK4.hex verify reset exit"
if %ERRORLEVEL% NEQ 0 (
    echo [ERROR] Flash failed! Is your debugger connected?
    pause & exit /b 1
)

echo [DONE] Build and flash succeeded!
pause
