cmake_minimum_required(VERSION 3.20)

# =============================================================================
# Task3 工程：温湿度显示 + 按键 + 历史浏览 + E1 LED 闭环
# =============================================================================

project(task3 C ASM)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(${PROJECT_NAME}
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3_sensor.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3_display.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3_history.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3_keys.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/src/task3_led.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/GD32F470Z_BSP/src/i2c.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/GD32F470Z_BSP/src/gd32f470z_eval.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/GD32F470Z_BSP/src/s1.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../S8-DEMO/demo/Project/GD32F470Z_BSP/src/s8.c
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../E1-DEMO/demo/Project/GD32F470Z_BSP/src/e1.c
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
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/CMAKE_Project/startup_gd32f470_gcc.S
)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    USE_STDPERIPH_DRIVER
    GD32F450
)

target_include_directories(${PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/GD32F470Z_BSP/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../S8-DEMO/demo/Project/GD32F470Z_BSP/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../../E1-DEMO/demo/Project/GD32F470Z_BSP/inc
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/GD32F4xx_standard_peripheral/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/CMSIS/GD/GD32F4xx/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/../../../Library/Firmware/CMSIS
    ${CMAKE_CURRENT_SOURCE_DIR}/../Application/inc
)

target_compile_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
    -Wall
    -O2
    -ffunction-sections
    -fdata-sections
)

target_link_options(${PROJECT_NAME} PRIVATE
    -mcpu=cortex-m4
    -mthumb
    -mfloat-abi=hard
    -mfpu=fpv4-sp-d16
    -T${CMAKE_CURRENT_SOURCE_DIR}/../../../../task2/demo/Project/CMAKE_Project/gd32f470zk.ld
    -Wl,--gc-sections
    -Wl,-Map=${PROJECT_NAME}.map
)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O ihex ${PROJECT_NAME} ${PROJECT_NAME}.hex
    COMMAND ${CMAKE_OBJCOPY} -O binary ${PROJECT_NAME} ${PROJECT_NAME}.bin
    COMMENT "Creating .hex and .bin files"
)
