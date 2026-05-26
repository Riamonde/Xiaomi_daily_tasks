cmake_minimum_required(VERSION 3.20)

# =============================================================================
# 姝ゆ枃浠剁敱 gen_cmake.py 鑷姩鐢熸垚銆?# 鏈?CMAKE_Project 鐩綍鏄畬鍏ㄨ嚜鍖呭惈鐨勶紝鏃犻渶渚濊禆涓婄骇鐩綍鍗冲彲鐙珛鏋勫缓銆?#
# 涓€閿瀯寤猴紙鎺ㄨ崘锛夛細
#   Windows : 鍙屽嚮 build.bat
#   Linux   : bash build.sh
#
# 鎵嬪姩鏋勫缓锛?#   cmake -B build -DCMAKE_TOOLCHAIN_FILE=arm-none-eabi.cmake
#   cmake --build build -j8
#
# 鎵嬪姩鐑у綍锛堥渶 OpenOCD锛夛細
#   openocd -f gd32f470zk.cfg -c "program build/TASK5.hex verify reset exit"
#
# 璋冭瘯锛圙DB server锛屽彟寮€缁堢鍚庣敤 GDB 杩炴帴 :3333锛夛細
#   openocd -f gd32f470zk.cfg
# =============================================================================

project(TASK5 C ASM)

# 瀵煎嚭 compile_commands.json锛屼緵 clangd 鏅鸿兘鎻愮ず浣跨敤
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# -----------------------------------------------------------------------------
# 鍙墽琛岀洰鏍?# -----------------------------------------------------------------------------
add_executable(${PROJECT_NAME}
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task5.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../GD32F470Z_BSP/src/i2c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../GD32F470Z_BSP/src/gd32f470z_eval.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_adc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_can.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_crc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_ctc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_dac.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_dbg.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_dci.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_dma.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_enet.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_exmc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_exti.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_fmc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_fwdgt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_gpio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_i2c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_ipa.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_iref.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_misc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_pmu.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_rcu.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_rtc.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_sdio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_spi.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_syscfg.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_timer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_tli.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_trng.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_usart.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Source/gd32f4xx_wwdgt.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/CMSIS/GD/GD32F4xx/Source/system_gd32f4xx.c
    ${CMAKE_CURRENT_SOURCE_DIR}/startup_gd32f470_gcc.S
)

# -----------------------------------------------------------------------------
# 缂栬瘧瀹?# -----------------------------------------------------------------------------
target_compile_definitions(${PROJECT_NAME} PRIVATE
    USE_STDPERIPH_DRIVER
    GD32F450
    USE_USB_HS
    USE_USB_FS
    USE_ULPI_PHY
)

# -----------------------------------------------------------------------------
# 澶存枃浠惰矾寰?# -----------------------------------------------------------------------------
target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Project
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Utilities
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/CMSIS/GD/GD32F4xx/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/CMSIS
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../GD32F470Z_BSP/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/device/class/hid/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/device/core/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/driver/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/ustd/common
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/ustd/class/hid
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/host/core/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_usb_library/host/class/hid/Include
)

# -----------------------------------------------------------------------------
# 缂栬瘧閫夐」
# -----------------------------------------------------------------------------
target_compile_options(${PROJECT_NAME} PRIVATE
    -ffunction-sections
    -fdata-sections
    -Wall
    -Wno-unused-function
    -O2
    $<$<COMPILE_LANGUAGE:ASM>:-x assembler-with-cpp>
)

# -----------------------------------------------------------------------------
# 閾炬帴閫夐」锛堜娇鐢ㄦ湰鍦伴摼鎺ヨ剼鏈級
# -----------------------------------------------------------------------------
target_link_options(${PROJECT_NAME} PRIVATE
    -T${CMAKE_CURRENT_SOURCE_DIR}/gd32f470zk.ld
    -Wl,--gc-sections
    -Wl,--no-warn-rwx-segments
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.map,--cref
    -lc -lm -lnosys
)

# -----------------------------------------------------------------------------
# 鏋勫缓鍚庯細鏄剧ず澶у皬 + 鐢熸垚 .hex / .bin
# -----------------------------------------------------------------------------
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}>
    COMMENT "Firmware size:"
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:${PROJECT_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary -S $<TARGET_FILE:${PROJECT_NAME}> ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.bin
    COMMENT "Generated: ${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}.hex"
)


